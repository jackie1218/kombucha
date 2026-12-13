#note that the Zw... functions are alternate names for the
#Nt... functions.  (see www.sysinternals.com for details)
#if you change a Nt.. function DON'T FORGET to change the
#Zw one too.

@ stdcall A_SHAFinal(ptr ptr)
@ stdcall A_SHAInit(ptr)
@ stdcall A_SHAUpdate(ptr ptr long)
@ stdcall AlpcGetHeaderSize(long)
@ stdcall AlpcInitializeMessageAttribute(long ptr long ptr)
@ stdcall AlpcGetMessageAttribute(ptr long)
@ stdcall ApiSetQueryApiSetPresence(ptr ptr)
@ stdcall ApiSetQueryApiSetPresenceEx(ptr ptr ptr)
@ stdcall CsrAllocateCaptureBuffer(long long)
@ stub CsrAllocateCapturePointer
@ stdcall CsrAllocateMessagePointer(ptr long ptr)
@ stdcall CsrCaptureMessageBuffer(ptr ptr long ptr)
# @ stub CsrCaptureMessageMultiUnicodeStringsInPlace
@ stdcall CsrCaptureMessageString(ptr str long long ptr)
@ stdcall CsrCaptureTimeout(long ptr)
@ stdcall CsrClientCallServer(ptr ptr long long)
@ stdcall CsrClientConnectToServer(wstr long ptr ptr ptr)
@ stub CsrClientMaxMessage
@ stub CsrClientSendMessage
@ stub CsrClientThreadConnect
@ stdcall CsrFreeCaptureBuffer(ptr)
# @ stub CsrGetProcessId
@ stdcall CsrIdentifyAlertableThread()
@ stub CsrNewThread
@ stub CsrProbeForRead
@ stub CsrProbeForWrite
@ stdcall CsrSetPriorityClass(long ptr)
@ stub CsrpProcessCallbackRequest
@ stdcall DbgBreakPoint()
@ varargs DbgPrint(str)
@ varargs DbgPrintEx(long long str)
# @ stub DbgPrintReturnControlC
@ stdcall DbgPrompt(str ptr long)
@ stdcall DbgQueryDebugFilterState(long long)
@ stdcall DbgSetDebugFilterState(long long long)
@ stdcall DbgUiConnectToDbg()
@ stdcall DbgUiContinue(ptr long)
@ stdcall DbgUiConvertStateChangeStructure(ptr ptr)
@ stdcall DbgUiDebugActiveProcess(long)
@ stdcall DbgUiGetThreadDebugObject()
@ stdcall DbgUiIssueRemoteBreakin(long)
@ stdcall DbgUiRemoteBreakin(ptr)
@ stdcall DbgUiSetThreadDebugObject(long)
@ stdcall DbgUiStopDebugging(long)
@ stdcall DbgUiWaitStateChange(ptr ptr)
@ stdcall DbgUserBreakPoint()
@ stdcall EtwCheckCoverage(ptr)
@ stdcall EtwEventActivityIdControl(long ptr)
@ stdcall EtwEventEnabled(int64 ptr)
@ stdcall EtwEventProviderEnabled(int64 long int64)
@ stdcall EtwEventRegister(ptr ptr ptr ptr)
@ stdcall EtwEventSetInformation(int64 long ptr long)
@ stdcall EtwEventUnregister(int64)
@ stdcall EtwEventWrite(int64 ptr long ptr)
@ stdcall EtwEventWriteEndScenario(int64 ptr long ptr)
@ stdcall EtwEventWriteEx(int64 ptr int64 long ptr ptr long ptr)
@ stdcall EtwEventWriteFull(int64 ptr long ptr ptr long ptr)
@ stdcall EtwEventWriteNoRegistration(ptr ptr long ptr)
@ stdcall EtwEventWriteStartScenario(int64 ptr long ptr)
@ stdcall EtwEventWriteString(int64 long int64 wstr)
@ stdcall EtwEventWriteTransfer(int64 ptr ptr ptr long ptr)
@ stdcall EtwGetTraceEnableFlags(int64)
@ stdcall EtwGetTraceEnableLevel(int64)
@ stdcall -ret64 EtwGetTraceLoggerHandle(ptr)
@ stdcall EtwLogTraceEvent(int64 ptr)
@ stdcall EtwRegisterSecurityProvider()
@ stdcall EtwRegisterTraceGuidsA(ptr ptr ptr long ptr str str ptr)
@ stdcall EtwRegisterTraceGuidsW(ptr ptr ptr long ptr wstr wstr ptr)
@ varargs EtwTraceMessage(int64 long ptr long)
@ stdcall EtwTraceMessageVa(int64 long ptr long ptr)
@ stdcall EtwUnregisterTraceGuids(int64)
# @ stub KiFastSystemCall
# @ stub KiFastSystemCallRet
# @ stub KiIntSystemCall
@ stdcall -norelay KiRaiseUserExceptionDispatcher()
@ stdcall -norelay KiUserApcDispatcher(ptr long long long ptr)
@ stdcall -norelay KiUserCallbackDispatcher(long ptr long)
@ stdcall -norelay -arch=arm,arm64,arm64ec KiUserCallbackDispatcherReturn()
@ stdcall -norelay -arch=arm64ec KiUserEmulationDispatcher(ptr)
@ stdcall -norelay KiUserExceptionDispatcher(ptr ptr)
# @ stub LdrAccessOutOfProcessResource
@ stdcall LdrAccessResource(long ptr ptr ptr)
@ stdcall LdrAddDllDirectory(ptr ptr)
@ stdcall LdrAddRefDll(long ptr)
# @ stub LdrAlternateResourcesEnabled
@ stdcall LdrControlFlowGuardEnforced()
# @ stub LdrCreateOutOfProcessImage
# @ stub LdrDestroyOutOfProcessImage
@ stdcall LdrDisableThreadCalloutsForDll(long)
@ stdcall LdrEnumResources(ptr ptr long ptr ptr)
@ stdcall LdrEnumerateLoadedModules(ptr ptr ptr)
# @ stub LdrFindCreateProcessManifest
@ stdcall LdrFindEntryForAddress(ptr ptr)
@ stdcall LdrFindResourceDirectory_U(long ptr long ptr)
@ stdcall LdrFindResourceEx_U(long ptr ptr long ptr)
@ stdcall LdrFindResource_U(long ptr long ptr)
@ stdcall LdrFlushAlternateResourceModules()
@ stdcall LdrGetDllDirectory(ptr)
@ stdcall LdrGetDllFullName(long ptr)
@ stdcall LdrGetDllHandle(wstr long ptr ptr)
@ stdcall LdrGetDllHandleByMapping(ptr ptr)
@ stdcall LdrGetDllHandleByName(ptr ptr ptr)
@ stdcall LdrGetDllHandleEx(long ptr ptr ptr ptr)
# @ stub LdrGetDllHandleEx
@ stdcall LdrGetDllPath(wstr long ptr ptr)
@ stdcall LdrGetProcedureAddress(ptr ptr long ptr)
@ stdcall LdrGetProcedureAddressEx(ptr ptr long ptr long)
@ stdcall LdrGetProcedureAddressForCaller(ptr ptr long ptr long ptr)
# @ stub LdrHotPatchRoutine
@ stdcall LdrInitShimEngineDynamic(ptr ptr)
@ stdcall LdrInitializeThunk(ptr long long long)
@ stdcall LdrIsModuleSxsRedirected(ptr)
@ stdcall LdrLoadAlternateResourceModule(ptr ptr ptr long)
@ stdcall LdrLoadDll(wstr ptr ptr ptr)
@ stdcall LdrLockLoaderLock(long ptr ptr)
@ stdcall -arch=win64 LdrProcessInitializationComplete()
@ stdcall LdrProcessRelocationBlock(ptr long ptr long)
@ stdcall LdrQueryImageFileExecutionOptions(ptr wstr long ptr long ptr)
@ stdcall LdrQueryProcessModuleInformation(ptr long ptr)
@ stdcall LdrRegisterDllNotification(long ptr ptr ptr)
@ stdcall LdrRemoveDllDirectory(ptr)
@ stdcall LdrResolveDelayLoadedAPI(ptr ptr ptr ptr ptr long)
@ stdcall LdrSetAppCompatDllRedirectionCallback(long ptr ptr)
@ stdcall LdrSetDefaultDllDirectories(long)
@ stdcall LdrSetDllDirectory(ptr)
@ stdcall LdrSetDllManifestProber(ptr ptr ptr)
@ stdcall LdrShutdownProcess()
@ stdcall LdrShutdownThread()
@ extern LdrSystemDllInitBlock
@ stdcall LdrUnloadAlternateResourceModule(ptr)
@ stdcall LdrUnloadDll(ptr)
@ stdcall LdrUnlockLoaderLock(long long)
@ stdcall LdrUnregisterDllNotification(ptr)
@ stdcall LdrVerifyImageMatchesChecksum(ptr ptr ptr ptr)
@ stdcall LdrVerifyImageMatchesChecksumEx(ptr ptr)
@ stdcall MD4Final(ptr)
@ stdcall MD4Init(ptr)
@ stdcall MD4Update(ptr ptr long)
@ stdcall MD5Final(ptr)
@ stdcall MD5Init(ptr)
@ stdcall MD5Update(ptr ptr long)
@ extern NlsAnsiCodePage
@ extern NlsMbCodePageTag
@ extern NlsMbOemCodePageTag
@ stdcall -syscall=0x0002 NtAcceptConnectPort(ptr long ptr long ptr ptr)
@ stdcall -syscall=0x0000 NtAccessCheck(ptr long long ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0029 NtAccessCheckAndAuditAlarm(ptr long ptr ptr ptr long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0063 NtAccessCheckByType(ptr ptr ptr long ptr long ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0059 NtAccessCheckByTypeAndAuditAlarm(ptr long ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0064 NtAccessCheckByTypeResultList(ptr ptr ptr long ptr long ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0065 NtAccessCheckByTypeResultListAndAuditAlarm(ptr ptr ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0066 NtAccessCheckByTypeResultListAndAuditAlarmByHandle(ptr ptr ptr ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0067 NtAcquireCrossVmMutant(ptr ptr)
@ stdcall -syscall=0x0068 NtAcquireProcessActivityReference(ptr ptr long)
@ stdcall -syscall=0x0047 NtAddAtom(ptr long ptr)
@ stdcall -syscall=0x0069 NtAddAtomEx(ptr long ptr long)
@ stdcall -syscall=0x006a NtAddBootEntry(ptr ptr)
@ stdcall -syscall=0x006b NtAddDriverEntry(ptr ptr)
@ stdcall -syscall=0x006c NtAdjustGroupsToken(long long ptr long ptr ptr)
@ stdcall -syscall=0x0041 NtAdjustPrivilegesToken(long long ptr long ptr ptr)
@ stdcall -syscall=0x006d NtAdjustTokenClaimsAndDeviceGroups(ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr long ptr ptr ptr)
@ stdcall -syscall=0x006e NtAlertMultipleThreadByThreadId(ptr long ptr ptr)
@ stdcall -syscall=0x006f NtAlertResumeThread(long ptr)
@ stdcall -syscall=0x0070 NtAlertThread(long)
@ stdcall -syscall=0x0071 NtAlertThreadByThreadId(ptr)
@ stdcall -syscall=0x0072 NtAlertThreadByThreadIdEx(ptr ptr)
@ stdcall -syscall=0x0073 NtAllocateLocallyUniqueId(ptr)
@ stdcall -syscall=0x0074 NtAllocateReserveObject(ptr ptr long)
@ stdcall -syscall=0x0075 NtAllocateUserPhysicalPages(long ptr ptr)
@ stdcall -syscall=0x0076 NtAllocateUserPhysicalPagesEx(long ptr ptr ptr long)
@ stdcall -syscall=0x0077 NtAllocateUuids(ptr ptr ptr ptr)
@ stdcall -syscall=0x0018 NtAllocateVirtualMemory(long ptr long ptr long long)
@ stdcall -syscall=0x0078 NtAllocateVirtualMemoryEx(long ptr ptr long long ptr long)
@ stdcall -syscall=0x0079 NtAlpcAcceptConnectPort(ptr ptr long ptr ptr ptr ptr ptr long)
@ stdcall -syscall=0x007a NtAlpcCancelMessage(ptr long ptr)
@ stdcall -syscall=0x007b NtAlpcConnectPort(ptr ptr ptr ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x007c NtAlpcConnectPortEx(ptr ptr ptr ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x007d NtAlpcCreatePort(ptr ptr ptr)
@ stdcall -syscall=0x007e NtAlpcCreatePortSection(ptr long ptr long ptr ptr)
@ stdcall -syscall=0x007f NtAlpcCreateResourceReserve(ptr long long ptr)
@ stdcall -syscall=0x0080 NtAlpcCreateSectionView(ptr long ptr)
@ stdcall -syscall=0x0081 NtAlpcCreateSecurityContext(ptr long ptr)
@ stdcall -syscall=0x0082 NtAlpcDeletePortSection(ptr long ptr)
@ stdcall -syscall=0x0083 NtAlpcDeleteResourceReserve(ptr long ptr)
@ stdcall -syscall=0x0084 NtAlpcDeleteSectionView(ptr long ptr)
@ stdcall -syscall=0x0085 NtAlpcDeleteSecurityContext(ptr long ptr)
@ stdcall -syscall=0x0086 NtAlpcDisconnectPort(ptr long)
@ stdcall -syscall=0x0087 NtAlpcImpersonateClientContainerOfPort(ptr ptr long)
@ stdcall -syscall=0x0088 NtAlpcImpersonateClientOfPort(ptr ptr ptr)
@ stdcall -syscall=0x0089 NtAlpcOpenSenderProcess(ptr ptr ptr long long ptr)
@ stdcall -syscall=0x008a NtAlpcOpenSenderThread(ptr ptr ptr long long ptr)
@ stdcall -syscall=0x008b NtAlpcQueryInformation(ptr long ptr long ptr)
@ stdcall -syscall=0x008c NtAlpcQueryInformationMessage(ptr ptr long ptr long ptr)
@ stdcall -syscall=0x008d NtAlpcRevokeSecurityContext(ptr long ptr)
@ stdcall -syscall=0x008e NtAlpcSendWaitReceivePort(ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x008f NtAlpcSetInformation(ptr long ptr long)
@ stdcall -syscall=0x004c NtApphelpCacheControl(long ptr)
@ stdcall -syscall=0x0090 NtAreMappedFilesTheSame(ptr ptr)
@ stdcall -syscall=0x0091 NtAssignProcessToJobObject(long long)
@ stdcall -syscall=0x0092 NtAssociateWaitCompletionPacket(long long long ptr ptr long long ptr)
@ stdcall -syscall=0x0093 NtCallEnclave(ptr ptr long ptr)
@ stdcall -syscall=0x0005 NtCallbackReturn(ptr long long)
@ stdcall -syscall=0x005d NtCancelIoFile(long ptr)
@ stdcall -syscall=0x0094 NtCancelIoFileEx(long ptr ptr)
@ stdcall -syscall=0x0095 NtCancelSynchronousIoFile(long ptr ptr)
@ stdcall -syscall=0x0061 NtCancelTimer(long ptr)
@ stdcall -syscall=0x0096 NtCancelTimer2(long ptr)
@ stdcall -syscall=0x0097 NtCancelWaitCompletionPacket(long long)
@ stdcall -syscall=0x0098 NtChangeProcessState(ptr ptr long ptr long long)
@ stdcall -syscall=0x0099 NtChangeThreadState(ptr ptr long ptr long long)
@ stdcall -syscall=0x003e NtClearEvent(long)
@ stdcall -syscall=0x000f NtClose(long)
@ stdcall -syscall=0x003b NtCloseObjectAuditAlarm(ptr long long)
@ stdcall -syscall=0x009a NtCommitComplete(ptr ptr)
@ stdcall -syscall=0x009b NtCommitEnlistment(ptr ptr)
@ stdcall -syscall=0x009c NtCommitRegistryTransaction(ptr long)
@ stdcall -syscall=0x009d NtCommitTransaction(long long)
@ stdcall -syscall=0x009e NtCompactKeys(long ptr)
@ stdcall -syscall=0x009f NtCompareObjects(ptr ptr)
@ stdcall -syscall=0x00a0 NtCompareSigningLevels(long long)
@ stdcall -syscall=0x00a1 NtCompareTokens(ptr ptr ptr)
@ stdcall -syscall=0x00a2 NtCompleteConnectPort(ptr)
@ stdcall -syscall=0x00a3 NtCompressKey(ptr)
@ stdcall -syscall=0x00a4 NtConnectPort(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0043 NtContinue(ptr long)
@ stdcall -syscall=0x00a5 NtContinueEx(ptr ptr)
@ stdcall -syscall=0x00a6 NtConvertBetweenAuxiliaryCounterAndPerformanceCounter(long ptr ptr ptr)
@ stdcall -syscall=0x00a7 NtCopyFileChunk(ptr ptr ptr ptr long ptr ptr ptr ptr long)
@ stdcall -syscall=0x00a8 NtCreateCpuPartition(ptr long ptr long long)
@ stdcall -syscall=0x00a9 NtCreateCrossVmEvent(ptr long ptr long ptr ptr)
@ stdcall -syscall=0x00aa NtCreateCrossVmMutant(ptr long ptr long ptr ptr)
@ stdcall -syscall=0x00ab NtCreateDebugObject(ptr long ptr long)
@ stdcall -syscall=0x00ac NtCreateDirectoryObject(ptr long ptr)
@ stdcall -syscall=0x00ad NtCreateDirectoryObjectEx(ptr long ptr long long)
@ stdcall -syscall=0x00ae NtCreateEnclave(ptr ptr long long long long ptr long ptr)
@ stdcall -syscall=0x00af NtCreateEnlistment(ptr long ptr ptr ptr long long ptr)
@ stdcall -syscall=0x0048 NtCreateEvent(ptr long ptr long long)
@ stdcall -syscall=0x00b0 NtCreateEventPair(ptr long ptr)
@ stdcall -syscall=0x0055 NtCreateFile(ptr long ptr ptr ptr long long long long ptr long)
@ stdcall -syscall=0x00b1 NtCreateIRTimer(ptr ptr long)
@ stdcall -syscall=0x00b2 NtCreateIoCompletion(ptr long ptr long)
@ stdcall -syscall=0x00b3 NtCreateIoRing(ptr long ptr long ptr)
@ stdcall -syscall=0x00b4 NtCreateJobObject(ptr long ptr)
@ stdcall -syscall=0x00b5 NtCreateJobSet(long ptr long)
@ stdcall -syscall=0x001d NtCreateKey(ptr long ptr long ptr long ptr)
@ stdcall -syscall=0x00b6 NtCreateKeyTransacted(ptr long ptr long ptr long long ptr)
@ stdcall -syscall=0x00b7 NtCreateKeyedEvent(ptr long ptr long)
@ stdcall -syscall=0x00b8 NtCreateLowBoxToken(ptr long long ptr ptr long ptr long ptr)
@ stdcall -syscall=0x00b9 NtCreateMailslotFile(ptr long ptr ptr long long long ptr)
@ stdcall -syscall=0x00ba NtCreateMutant(ptr long ptr long)
@ stdcall -syscall=0x00bb NtCreateNamedPipeFile(ptr long ptr ptr long long long long long long long long long ptr)
@ stdcall -syscall=0x00bc NtCreatePagingFile(ptr ptr ptr ptr)
@ stdcall -syscall=0x00bd NtCreatePartition(ptr ptr long ptr)
@ stdcall -syscall=0x00be NtCreatePort(ptr ptr long long ptr)
@ stdcall -syscall=0x00bf NtCreatePrivateNamespace(ptr long ptr ptr)
@ stdcall -syscall=0x00c0 NtCreateProcess(ptr long ptr ptr long ptr ptr ptr)
@ stdcall -syscall=0x004d NtCreateProcessEx(ptr long ptr long long long long long long)
@ stdcall -syscall=0x00c1 NtCreateProcessStateChange(ptr long ptr ptr long)
@ stdcall -syscall=0x00c2 NtCreateProfile(ptr ptr ptr long long ptr long long long)
@ stdcall -syscall=0x00c3 NtCreateProfileEx(ptr ptr ptr long long ptr long long long ptr)
@ stdcall -syscall=0x00c4 NtCreateRegistryTransaction(ptr long ptr long)
@ stdcall -syscall=0x00c5 NtCreateResourceManager(ptr long ptr ptr ptr long ptr)
@ stdcall -syscall=0x004a NtCreateSection(ptr long ptr ptr long long long)
@ stdcall -syscall=0x00c6 NtCreateSectionEx(ptr long ptr ptr long long long ptr long)
@ stdcall -syscall=0x00c7 NtCreateSemaphore(ptr long ptr long long)
@ stdcall -syscall=0x00c8 NtCreateSymbolicLinkObject(ptr long ptr ptr)
@ stdcall -syscall=0x004e NtCreateThread(ptr long ptr long ptr ptr ptr long)
@ stdcall -syscall=0x00c9 NtCreateThreadEx(ptr long ptr long ptr ptr long long long long ptr)
@ stdcall -syscall=0x00ca NtCreateThreadStateChange(ptr long ptr ptr long)
@ stdcall -syscall=0x00cb NtCreateTimer(ptr long ptr long)
@ stdcall -syscall=0x00cc NtCreateTimer2(ptr ptr ptr long long)
@ stdcall -syscall=0x00cd NtCreateToken(ptr long ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x00ce NtCreateTokenEx(ptr long ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x00cf NtCreateTransaction(ptr long ptr ptr long long long long ptr ptr)
@ stdcall -syscall=0x00d0 NtCreateTransactionManager(ptr long ptr ptr long long)
@ stdcall -syscall=0x00d1 NtCreateUserProcess(ptr ptr long long ptr ptr long long ptr ptr ptr)
@ stdcall -syscall=0x00d2 NtCreateWaitCompletionPacket(ptr long ptr)
@ stdcall -syscall=0x00d3 NtCreateWaitablePort(ptr ptr long long long)
@ stdcall -syscall=0x00d4 NtCreateWnfStateName(ptr long long long ptr long ptr)
@ stdcall -syscall=0x00d5 NtCreateWorkerFactory(ptr long ptr ptr ptr ptr ptr long long long)
@ stdcall -arch=i386 NtCurrentTeb()
@ stdcall -syscall=0x00d6 NtDebugActiveProcess(long long)
@ stdcall -syscall=0x00d7 NtDebugContinue(long ptr long)
@ stdcall -syscall=0x0034 NtDelayExecution(long ptr)
@ stdcall -syscall=0x00d8 NtDeleteAtom(long)
@ stdcall -syscall=0x00d9 NtDeleteBootEntry(long)
@ stdcall -syscall=0x00da NtDeleteDriverEntry(long)
@ stdcall -syscall=0x00db NtDeleteFile(ptr)
@ stdcall -syscall=0x00dc NtDeleteKey(long)
@ stdcall -syscall=0x00dd NtDeleteObjectAuditAlarm(ptr ptr long)
@ stdcall -syscall=0x00de NtDeletePrivateNamespace(ptr)
@ stdcall -syscall=0x00df NtDeleteValueKey(long ptr)
@ stdcall -syscall=0x00e0 NtDeleteWnfStateData(ptr ptr)
@ stdcall -syscall=0x00e1 NtDeleteWnfStateName(ptr)
@ stdcall -syscall=0x0007 NtDeviceIoControlFile(long long ptr ptr ptr long ptr long ptr long)
@ stdcall -syscall=0x00e2 NtDirectGraphicsCall(long long ptr long ptr)
@ stdcall -syscall=0x00e3 NtDisableLastKnownGood()
@ stdcall -syscall=0x00e4 NtDisplayString(ptr)
@ stdcall -syscall=0x00e5 NtDrawText(ptr)
@ stdcall -syscall=0x003c NtDuplicateObject(long long long ptr long long long)
@ stdcall -syscall=0x0042 NtDuplicateToken(long long ptr long long ptr)
@ stdcall -syscall=0x00e6 NtEnableLastKnownGood()
@ stdcall -syscall=0x00e7 NtEnumerateBootEntries(ptr ptr)
@ stdcall -syscall=0x00e8 NtEnumerateDriverEntries(ptr ptr)
@ stdcall -syscall=0x0032 NtEnumerateKey(long long long ptr long ptr)
@ stdcall -syscall=0x00e9 NtEnumerateSystemEnvironmentValuesEx(long ptr ptr)
@ stdcall -syscall=0x00ea NtEnumerateTransactionObject(ptr long ptr long ptr)
@ stdcall -syscall=0x0013 NtEnumerateValueKey(long long long ptr long ptr)
@ stdcall -syscall=0x00eb NtExtendSection(long ptr)
@ stdcall -syscall=0x00ec NtFilterBootOption(long long long ptr long)
@ stdcall -syscall=0x00ed NtFilterToken(long long ptr ptr ptr ptr)
@ stdcall -syscall=0x00ee NtFilterTokenEx(ptr long ptr ptr ptr long ptr long ptr long ptr long ptr ptr)
@ stdcall -syscall=0x0014 NtFindAtom(ptr long ptr)
@ stdcall -syscall=0x004b NtFlushBuffersFile(long ptr)
@ stdcall -syscall=0x00ef NtFlushBuffersFileEx(long long ptr long ptr)
@ stdcall -syscall=0x00f0 NtFlushInstallUILanguage(long long)
@ stdcall -syscall=0x00f1 NtFlushInstructionCache(long ptr long)
@ stdcall -syscall=0x00f2 NtFlushKey(long)
@ stdcall -syscall=0x00f3 NtFlushProcessWriteBuffers()
@ stdcall -syscall=0x00f4 NtFlushVirtualMemory(long ptr ptr ptr)
@ stdcall -syscall=0x00f5 NtFlushWriteBuffer()
@ stdcall -syscall=0x00f6 NtFreeUserPhysicalPages(long ptr ptr)
@ stdcall -syscall=0x001e NtFreeVirtualMemory(long ptr ptr long)
@ stdcall -syscall=0x00f7 NtFreezeRegistry(long)
@ stdcall -syscall=0x00f8 NtFreezeTransactions(ptr ptr)
@ stdcall -syscall=0x0039 NtFsControlFile(long long ptr ptr ptr long ptr long ptr long)
@ stdcall -syscall=0x00f9 NtGetCachedSigningLevel(ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x00fa NtGetCompleteWnfStateSubscription(ptr ptr long long ptr long)
@ stdcall -norelay -syscall=0x00fb NtGetContextThread(long ptr)
@ stdcall -syscall=0x00fc NtGetCurrentProcessorNumber()
@ stdcall -syscall=0x00fd NtGetCurrentProcessorNumberEx(ptr)
@ stdcall -syscall=0x00fe NtGetDevicePowerState(ptr ptr)
@ stdcall -syscall=0x00ff NtGetMUIRegistryInfo(long ptr ptr)
@ stdcall -syscall=0x0100 NtGetNextProcess(ptr long long long ptr)
@ stdcall -syscall=0x0101 NtGetNextThread(ptr ptr long long long ptr)
@ stdcall -syscall=0x0102 NtGetNlsSectionPtr(long long long ptr ptr)
@ stdcall -syscall=0x0103 NtGetNotificationResourceManager(ptr ptr long ptr ptr long ptr)
# @ stub NtGetPlugPlayEvent
@ stdcall NtGetTickCount()
@ stdcall -syscall=0x0104 NtGetWriteWatch(long long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0105 NtImpersonateAnonymousToken(long)
@ stdcall -syscall=0x001f NtImpersonateClientOfPort(long ptr)
@ stdcall -syscall=0x0106 NtImpersonateThread(ptr ptr ptr)
@ stdcall -syscall=0x0107 NtInitializeEnclave(ptr ptr ptr long ptr)
@ stdcall -syscall=0x0108 NtInitializeNlsFiles(ptr ptr ptr)
@ stdcall -syscall=0x0109 NtInitializeRegistry(long)
@ stdcall -syscall=0x010a NtInitiatePowerAction (long long long long)
@ stdcall -syscall=0x004f NtIsProcessInJob(long long)
@ stdcall -syscall=0x010b NtIsSystemResumeAutomatic()
@ stdcall -syscall=0x010c NtIsUILanguageComitted()
@ stdcall -syscall=0x010d NtListenPort(ptr ptr)
@ stdcall -syscall=0x010e NtLoadDriver(ptr)
@ stdcall -syscall=0x010f NtLoadEnclaveData(ptr ptr ptr long long ptr long ptr ptr)
@ stdcall -syscall=0x0111 NtLoadKey2(ptr ptr long)
@ stdcall -syscall=0x0110 NtLoadKey(ptr ptr)
@ stdcall -syscall=0x0112 NtLoadKey3(ptr ptr long ptr long long ptr ptr)
@ stdcall -syscall=0x0113 NtLoadKeyEx(ptr ptr long long long long ptr ptr)
@ stdcall -syscall=0x0114 NtLockFile(long long ptr ptr ptr ptr ptr long long long)
@ stdcall -syscall=0x0115 NtLockProductActivationKeys(ptr ptr)
@ stdcall -syscall=0x0116 NtLockRegistryKey(ptr)
@ stdcall -syscall=0x0117 NtLockVirtualMemory(long ptr ptr long)
@ stdcall -syscall=0x0118 NtMakePermanentObject(long)
@ stdcall -syscall=0x0119 NtMakeTemporaryObject(long)
@ stdcall -syscall=0x011a NtManageHotPatch(long ptr long ptr)
@ stdcall -syscall=0x011b NtManagePartition(ptr ptr long ptr long)
@ stdcall -syscall=0x011c NtManageWobTicket(long ptr long ptr)
@ stdcall -syscall=0x011d NtMapCMFModule(long long ptr ptr ptr ptr)
@ stdcall -syscall=0x011e NtMapUserPhysicalPages(ptr long ptr)
@ stdcall -syscall=0x0003 NtMapUserPhysicalPagesScatter(ptr long ptr)
@ stdcall -syscall=0x0028 NtMapViewOfSection(long long ptr long long ptr ptr long long long)
@ stdcall -syscall=0x011f NtMapViewOfSectionEx(long long ptr ptr ptr long long ptr long)
@ stdcall -syscall=0x0120 NtModifyBootEntry(ptr)
@ stdcall -syscall=0x0121 NtModifyDriverEntry(ptr)
@ stdcall -syscall=0x0122 NtNotifyChangeDirectoryFile(long long ptr ptr ptr ptr long long long)
@ stdcall -syscall=0x0123 NtNotifyChangeDirectoryFileEx(ptr ptr ptr ptr ptr ptr long long long long)
@ stdcall -syscall=0x0124 NtNotifyChangeKey(long long ptr ptr ptr long long ptr long long)
@ stdcall -syscall=0x0125 NtNotifyChangeMultipleKeys(long long ptr long ptr ptr ptr long long ptr long long)
@ stdcall -syscall=0x0126 NtNotifyChangeSession(ptr long ptr long long ptr long long)
@ stdcall -syscall=0x0127 NtOpenCpuPartition(ptr long ptr)
@ stdcall -syscall=0x0058 NtOpenDirectoryObject(ptr long ptr)
@ stdcall -syscall=0x0128 NtOpenEnlistment(ptr long ptr ptr ptr)
@ stdcall -syscall=0x0040 NtOpenEvent(ptr long ptr)
@ stdcall -syscall=0x0129 NtOpenEventPair(ptr long ptr)
@ stdcall -syscall=0x0033 NtOpenFile(ptr long ptr ptr long long)
@ stdcall -syscall=0x012a NtOpenIoCompletion(ptr long ptr)
@ stdcall -syscall=0x012b NtOpenJobObject(ptr long ptr)
@ stdcall -syscall=0x0012 NtOpenKey(ptr long ptr)
@ stdcall -syscall=0x012c NtOpenKeyEx(ptr long ptr long)
@ stdcall -syscall=0x012d NtOpenKeyTransacted(ptr long ptr long)
@ stdcall -syscall=0x012e NtOpenKeyTransactedEx(ptr long ptr long long)
@ stdcall -syscall=0x012f NtOpenKeyedEvent(ptr long ptr)
@ stdcall -syscall=0x0130 NtOpenMutant(ptr long ptr)
@ stdcall -syscall=0x0131 NtOpenObjectAuditAlarm(ptr ptr ptr ptr ptr ptr long long ptr long long ptr)
@ stdcall -syscall=0x0132 NtOpenPartition(ptr long ptr)
@ stdcall -syscall=0x0133 NtOpenPrivateNamespace(ptr long ptr ptr)
@ stdcall -syscall=0x0026 NtOpenProcess(ptr long ptr ptr)
@ stdcall -syscall=0x0134 NtOpenProcessToken(long long ptr)
@ stdcall -syscall=0x0030 NtOpenProcessTokenEx(long long long ptr)
@ stdcall -syscall=0x0135 NtOpenRegistryTransaction(ptr long ptr)
@ stdcall -syscall=0x0136 NtOpenResourceManager(ptr long ptr ptr ptr)
@ stdcall -syscall=0x0037 NtOpenSection(ptr long ptr)
@ stdcall -syscall=0x0137 NtOpenSemaphore(ptr long ptr)
@ stdcall -syscall=0x0138 NtOpenSession(ptr long ptr)
@ stdcall -syscall=0x0139 NtOpenSymbolicLinkObject (ptr long ptr)
@ stdcall -syscall=0x013a NtOpenThread(ptr long ptr ptr)
@ stdcall -syscall=0x0024 NtOpenThreadToken(long long long ptr)
@ stdcall -syscall=0x002f NtOpenThreadTokenEx(long long long long ptr)
@ stdcall -syscall=0x013b NtOpenTimer(ptr long ptr)
@ stdcall -syscall=0x013c NtOpenTransaction(ptr long ptr ptr ptr)
@ stdcall -syscall=0x013d NtOpenTransactionManager(ptr long ptr ptr ptr long)
@ stdcall -syscall=0x013e NtPlugPlayControl(long ptr long)
@ stdcall -syscall=0x005f NtPowerInformation(long ptr long ptr long)
@ stdcall -syscall=0x013f NtPrePrepareComplete(ptr ptr)
@ stdcall -syscall=0x0140 NtPrePrepareEnlistment(ptr ptr)
@ stdcall -syscall=0x0141 NtPrepareComplete(ptr ptr)
@ stdcall -syscall=0x0142 NtPrepareEnlistment(ptr ptr)
@ stdcall -syscall=0x0143 NtPrivilegeCheck(ptr ptr ptr)
@ stdcall -syscall=0x0144 NtPrivilegeObjectAuditAlarm(ptr ptr ptr long ptr long)
@ stdcall -syscall=0x0145 NtPrivilegedServiceAuditAlarm(ptr ptr ptr ptr long)
@ stdcall -syscall=0x0146 NtPropagationComplete(ptr long long ptr)
@ stdcall -syscall=0x0147 NtPropagationFailed(ptr long long)
@ stdcall -syscall=0x0050 NtProtectVirtualMemory(long ptr ptr long ptr)
@ stdcall -syscall=0x0148 NtPssCaptureVaSpaceBulk(ptr ptr ptr long ptr)
@ stdcall -syscall=0x0149 NtPulseEvent(long ptr)
@ stdcall -syscall=0x003d NtQueryAttributesFile(ptr ptr)
@ stdcall -syscall=0x014a NtQueryAuxiliaryCounterFrequency(ptr)
@ stdcall -syscall=0x014b NtQueryBootEntryOrder(ptr ptr)
@ stdcall -syscall=0x014c NtQueryBootOptions(ptr ptr)
@ stdcall -syscall=0x014d NtQueryDebugFilterState(long long)
@ stdcall -syscall=0x0015 NtQueryDefaultLocale(long ptr)
@ stdcall -syscall=0x0044 NtQueryDefaultUILanguage(ptr)
@ stdcall -syscall=0x0035 NtQueryDirectoryFile(long long ptr ptr ptr ptr long long long ptr long)
@ stdcall -syscall=0x014e NtQueryDirectoryFileEx(long long ptr ptr ptr ptr long long long ptr)
@ stdcall -syscall=0x014f NtQueryDirectoryObject(long ptr long long long ptr ptr)
@ stdcall -syscall=0x0150 NtQueryDriverEntryOrder(ptr ptr)
@ stdcall -syscall=0x0151 NtQueryEaFile(long ptr ptr long long ptr long ptr long)
@ stdcall -syscall=0x0056 NtQueryEvent(long long ptr long ptr)
@ stdcall -syscall=0x0152 NtQueryFullAttributesFile(ptr ptr)
@ stdcall -syscall=0x0153 NtQueryInformationAtom(long long ptr long ptr)
@ stdcall -syscall=0x0154 NtQueryInformationByName(ptr ptr ptr long long)
@ stdcall -syscall=0x0155 NtQueryInformationCpuPartition(ptr long ptr long ptr)
@ stdcall -syscall=0x0156 NtQueryInformationEnlistment(ptr long ptr long ptr)
@ stdcall -syscall=0x0011 NtQueryInformationFile(long ptr ptr long long)
@ stdcall -syscall=0x0157 NtQueryInformationJobObject(long long ptr long ptr)
@ stdcall -syscall=0x0158 NtQueryInformationPort(ptr long ptr long ptr)
@ stdcall -syscall=0x0019 NtQueryInformationProcess(long long ptr long ptr)
@ stdcall -syscall=0x0159 NtQueryInformationResourceManager(ptr long ptr long ptr)
@ stdcall -syscall=0x0025 NtQueryInformationThread(long long ptr long ptr)
@ stdcall -syscall=0x0021 NtQueryInformationToken(long long ptr long ptr)
@ stdcall -syscall=0x015a NtQueryInformationTransaction(ptr long ptr long ptr)
@ stdcall -syscall=0x015b NtQueryInformationTransactionManager(ptr long ptr long ptr)
@ stdcall -syscall=0x015c NtQueryInformationWorkerFactory(ptr long ptr long ptr)
@ stdcall -syscall=0x015d NtQueryInstallUILanguage(ptr)
@ stdcall -syscall=0x015e NtQueryIntervalProfile(long ptr)
@ stdcall -syscall=0x015f NtQueryIoCompletion(long long ptr long ptr)
@ stdcall -syscall=0x0160 NtQueryIoRingCapabilities(long ptr)
@ stdcall -syscall=0x0016 NtQueryKey(long long ptr long ptr)
@ stdcall -syscall=0x0161 NtQueryLicenseValue(ptr ptr ptr long ptr)
@ stdcall -syscall=0x0162 NtQueryMultipleValueKey(long ptr long ptr ptr ptr)
@ stdcall -syscall=0x0163 NtQueryMutant(long long ptr long ptr)
@ stdcall -syscall=0x0010 NtQueryObject(long long ptr long ptr)
@ stdcall -syscall=0x0164 NtQueryOpenSubKeys(ptr ptr)
@ stdcall -syscall=0x0165 NtQueryOpenSubKeysEx(ptr long ptr ptr)
@ stdcall -syscall=0x0031 NtQueryPerformanceCounter(ptr ptr)
@ stdcall -syscall=0x0166 NtQueryPortInformationProcess()
@ stdcall -syscall=0x0167 NtQueryQuotaInformationFile(ptr ptr ptr long long ptr long ptr long)
@ stdcall -syscall=0x0051 NtQuerySection(long long ptr long ptr)
@ stdcall -syscall=0x0168 NtQuerySecurityAttributesToken(ptr ptr long ptr long ptr)
@ stdcall -syscall=0x0169 NtQuerySecurityObject(long long ptr long ptr)
@ stdcall -syscall=0x016a NtQuerySecurityPolicy(ptr ptr ptr long ptr ptr)
@ stdcall -syscall=0x016b NtQuerySemaphore (long long ptr long ptr)
@ stdcall -syscall=0x016c NtQuerySymbolicLinkObject(long ptr ptr)
@ stdcall -syscall=0x016d NtQuerySystemEnvironmentValue(ptr ptr long ptr)
@ stdcall -syscall=0x016e NtQuerySystemEnvironmentValueEx(ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0036 NtQuerySystemInformation(long ptr long ptr)
@ stdcall -syscall=0x016f NtQuerySystemInformationEx(long ptr long ptr long ptr)
@ stdcall -syscall=0x005a NtQuerySystemTime(ptr)
@ stdcall -syscall=0x0038 NtQueryTimer(ptr long ptr long ptr)
@ stdcall -syscall=0x0170 NtQueryTimerResolution(ptr ptr ptr)
@ stdcall -syscall=0x0017 NtQueryValueKey(long ptr long ptr long ptr)
@ stdcall -syscall=0x0023 NtQueryVirtualMemory(long ptr long ptr long ptr)
@ stdcall -syscall=0x0049 NtQueryVolumeInformationFile(long ptr ptr long long)
@ stdcall -syscall=0x0171 NtQueryWnfStateData(ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0172 NtQueryWnfStateNameInformation(ptr long ptr ptr long)
@ stdcall -syscall=0x0045 NtQueueApcThread(long ptr long long long)
@ stdcall -syscall=0x0173 NtQueueApcThreadEx(long long ptr long long long)
@ stdcall -syscall=0x0174 NtQueueApcThreadEx2(long long long ptr long long long)
@ stdcall -syscall=0x0175 NtRaiseException(ptr ptr long)
@ stdcall -syscall=0x0176 NtRaiseHardError(long long long ptr long ptr)
@ stdcall -syscall=0x0006 NtReadFile(long long ptr ptr ptr ptr long ptr ptr)
@ stdcall -syscall=0x002e NtReadFileScatter(long long ptr ptr ptr ptr long ptr ptr)
@ stdcall -syscall=0x0177 NtReadOnlyEnlistment(ptr ptr)
@ stdcall -syscall=0x0054 NtReadRequestData(long ptr long ptr long ptr)
@ stdcall -syscall=0x003f NtReadVirtualMemory(long ptr ptr long ptr)
@ stdcall -syscall=0x0178 NtReadVirtualMemoryEx(long ptr ptr long ptr long)
@ stdcall -syscall=0x0179 NtRecoverEnlistment(ptr ptr)
@ stdcall -syscall=0x017a NtRecoverResourceManager(ptr)
@ stdcall -syscall=0x017b NtRecoverTransactionManager(ptr)
@ stdcall -syscall=0x017c NtRegisterProtocolAddressInformation(ptr ptr long ptr long)
@ stdcall -syscall=0x017d NtRegisterThreadTerminatePort(ptr)
@ stdcall -syscall=0x017e NtReleaseKeyedEvent(long ptr long ptr)
@ stdcall -syscall=0x0020 NtReleaseMutant(long ptr)
@ stdcall -syscall=0x000a NtReleaseSemaphore(long long ptr)
@ stdcall -syscall=0x017f NtReleaseWorkerFactoryWorker(ptr)
@ stdcall -syscall=0x0009 NtRemoveIoCompletion(ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0180 NtRemoveIoCompletionEx(ptr ptr long ptr ptr long)
@ stdcall -syscall=0x0181 NtRemoveProcessDebug(long long)
@ stdcall -syscall=0x0182 NtRenameKey(long ptr)
@ stdcall -syscall=0x0183 NtRenameTransactionManager(ptr ptr)
@ stdcall -syscall=0x0184 NtReplaceKey(ptr long ptr)
@ stdcall -syscall=0x0185 NtReplacePartitionUnit(ptr ptr long)
@ stdcall -syscall=0x000c NtReplyPort(long ptr)
@ stdcall -syscall=0x000b NtReplyWaitReceivePort(ptr ptr ptr ptr)
@ stdcall -syscall=0x002b NtReplyWaitReceivePortEx(long ptr ptr ptr ptr)
@ stdcall -syscall=0x0186 NtReplyWaitReplyPort(ptr ptr)
@ stdcall -syscall=0x0187 NtRequestPort(ptr ptr)
@ stdcall -syscall=0x0022 NtRequestWaitReplyPort(ptr ptr ptr)
@ stdcall -syscall=0x0188 NtResetEvent(long ptr)
@ stdcall -syscall=0x0189 NtResetWriteWatch(long ptr long)
@ stdcall -syscall=0x018a NtRestoreKey(long long long)
@ stdcall -syscall=0x018b NtResumeProcess(long)
@ stdcall -syscall=0x0052 NtResumeThread(long ptr)
@ stdcall -syscall=0x018c NtRevertContainerImpersonation()
@ stdcall -syscall=0x018d NtRollbackComplete(ptr ptr)
@ stdcall -syscall=0x018e NtRollbackEnlistment(ptr ptr)
@ stdcall -syscall=0x018f NtRollbackRegistryTransaction(ptr long)
@ stdcall -syscall=0x0190 NtRollbackTransaction(long long)
@ stdcall -syscall=0x0191 NtRollforwardTransactionManager(ptr ptr)
@ stdcall -syscall=0x0192 NtSaveKey(long long)
@ stdcall -syscall=0x0193 NtSaveKeyEx(ptr ptr long)
@ stdcall -syscall=0x0194 NtSaveMergedKeys(ptr ptr ptr)
@ stdcall -syscall=0x0195 NtSecureConnectPort(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall -syscall=0x0196 NtSerializeBoot()
@ stdcall -syscall=0x0197 NtSetBootEntryOrder(ptr long)
@ stdcall -syscall=0x0198 NtSetBootOptions(ptr long)
@ stdcall -syscall=0x0199 NtSetCachedSigningLevel(long long ptr long ptr)
@ stdcall -syscall=0x019a NtSetCachedSigningLevel2(long long ptr long ptr ptr)
@ stdcall -syscall=0x019b NtSetContextThread(long ptr)
@ stdcall -syscall=0x019c NtSetDebugFilterState(long long long)
@ stdcall -syscall=0x019d NtSetDefaultHardErrorPort(ptr)
@ stdcall -syscall=0x019e NtSetDefaultLocale(long long)
@ stdcall -syscall=0x019f NtSetDefaultUILanguage(long)
@ stdcall -syscall=0x01a0 NtSetDriverEntryOrder(ptr long)
@ stdcall -syscall=0x01a1 NtSetEaFile(long ptr ptr long)
@ stdcall -syscall=0x000e NtSetEvent(long ptr)
@ stdcall -syscall=0x002d NtSetEventBoostPriority(long)
@ stdcall -syscall=0x01a2 NtSetEventEx(ptr ptr long)
@ stdcall -syscall=0x01a3 NtSetHighEventPair(ptr)
@ stdcall -syscall=0x01a4 NtSetHighWaitLowEventPair(ptr)
@ stdcall -syscall=0x01a5 NtSetIRTimer(ptr ptr)
@ stdcall -syscall=0x01a6 NtSetInformationCpuPartition(ptr long ptr long ptr long long)
@ stdcall -syscall=0x01a7 NtSetInformationDebugObject(long long ptr long ptr)
@ stdcall -syscall=0x01a8 NtSetInformationEnlistment(ptr long ptr long)
@ stdcall -syscall=0x0027 NtSetInformationFile(long ptr ptr long long)
@ stdcall -syscall=0x01a9 NtSetInformationIoRing(ptr long long ptr)
@ stdcall -syscall=0x01aa NtSetInformationJobObject(long long ptr long)
@ stdcall -syscall=0x01ab NtSetInformationKey(long long ptr long)
@ stdcall -syscall=0x005c NtSetInformationObject(long long ptr long)
@ stdcall -syscall=0x001c NtSetInformationProcess(long long ptr long)
@ stdcall -syscall=0x01ac NtSetInformationResourceManager(ptr long ptr long)
@ stdcall -syscall=0x01ad NtSetInformationSymbolicLink(ptr long ptr long)
@ stdcall -syscall=0x000d NtSetInformationThread(long long ptr long)
@ stdcall -syscall=0x01ae NtSetInformationToken(long long ptr long)
@ stdcall -syscall=0x01af NtSetInformationTransaction(ptr long ptr long)
@ stdcall -syscall=0x01b0 NtSetInformationTransactionManager(ptr long ptr long)
@ stdcall -syscall=0x01b1 NtSetInformationVirtualMemory(long long ptr ptr ptr long)
@ stdcall -syscall=0x01b2 NtSetInformationWorkerFactory(ptr long ptr long)
@ stdcall -syscall=0x01b3 NtSetIntervalProfile(long long)
@ stdcall -syscall=0x01b4 NtSetIoCompletion(ptr long long long long)
@ stdcall -syscall=0x01b5 NtSetIoCompletionEx(ptr ptr long long long long)
@ stdcall -syscall=0x01b6 NtSetLdtEntries(long long long long long long)
@ stdcall -syscall=0x01b7 NtSetLowEventPair(ptr)
@ stdcall -syscall=0x01b8 NtSetLowWaitHighEventPair(ptr)
@ stdcall -syscall=0x01b9 NtSetQuotaInformationFile(ptr ptr ptr long)
@ stdcall -syscall=0x01ba NtSetSecurityObject(long long ptr)
@ stdcall -syscall=0x01bb NtSetSystemEnvironmentValue(ptr ptr)
@ stdcall -syscall=0x01bc NtSetSystemEnvironmentValueEx(ptr ptr ptr long long)
@ stdcall -syscall=0x01bd NtSetSystemInformation(long ptr long)
@ stdcall -syscall=0x01be NtSetSystemPowerState(long long long)
@ stdcall -syscall=0x01bf NtSetSystemTime(ptr ptr)
@ stdcall -syscall=0x01c0 NtSetThreadExecutionState(long ptr)
@ stdcall -syscall=0x0062 NtSetTimer(long ptr ptr ptr long long ptr)
@ stdcall -syscall=0x01c1 NtSetTimer2(long ptr ptr ptr)
@ stdcall -syscall=0x01c2 NtSetTimerEx(long long ptr long)
@ stdcall -syscall=0x01c3 NtSetTimerResolution(long long ptr)
@ stdcall -syscall=0x01c4 NtSetUuidSeed(ptr)
@ stdcall -syscall=0x0060 NtSetValueKey(long ptr long long ptr long)
@ stdcall -syscall=0x01c5 NtSetVolumeInformationFile(long ptr ptr long long)
@ stdcall -syscall=0x01c6 NtSetWnfProcessNotificationEvent(ptr)
@ stdcall -syscall=0x01c7 NtShutdownSystem(long)
@ stdcall -syscall=0x01c8 NtShutdownWorkerFactory(ptr ptr)
@ stdcall -syscall=0x01c9 NtSignalAndWaitForSingleObject(long long long ptr)
@ stdcall -syscall=0x01ca NtSinglePhaseReject(ptr ptr)
@ stdcall -syscall=0x01cb NtStartProfile(ptr)
@ stdcall -syscall=0x01cc NtStopProfile(ptr)
@ stdcall -syscall=0x01cd NtSubmitIoRing(ptr long long ptr)
@ stdcall -syscall=0x01ce NtSubscribeWnfStateChange(ptr ptr long ptr)
@ stdcall -syscall=0x01cf NtSuspendProcess(long)
@ stdcall -syscall=0x01d0 NtSuspendThread(long ptr)
@ stdcall -syscall=0x01d1 NtSystemDebugControl(long ptr long ptr long ptr)
@ stdcall -syscall=0x01d2 NtTerminateEnclave(ptr long)
@ stdcall -syscall=0x01d3 NtTerminateJobObject(long long)
@ stdcall -syscall=0x002c NtTerminateProcess(long long)
@ stdcall -syscall=0x0053 NtTerminateThread(long long)
@ stdcall -syscall=0x01d4 NtTestAlert()
@ stdcall -syscall=0x01d5 NtThawRegistry()
@ stdcall -syscall=0x01d6 NtThawTransactions()
@ stdcall -syscall=0x01d7 NtTraceControl(long ptr long ptr long long)
@ stdcall -syscall=0x005e NtTraceEvent(long long long ptr)
@ stdcall -syscall=0x01d8 NtTranslateFilePath(ptr long ptr ptr)
@ stdcall -syscall=0x01d9 NtUmsThreadYield(ptr)
@ stdcall -syscall=0x01da NtUnloadDriver(ptr)
@ stdcall -syscall=0x01db NtUnloadKey(ptr)
@ stdcall -syscall=0x01dc NtUnloadKey2(ptr long)
@ stdcall -syscall=0x01dd NtUnloadKeyEx(ptr ptr)
@ stdcall -syscall=0x01de NtUnlockFile(long ptr ptr ptr long)
@ stdcall -syscall=0x01df NtUnlockVirtualMemory(long ptr ptr long)
@ stdcall -syscall=0x002a NtUnmapViewOfSection(long ptr)
@ stdcall -syscall=0x01e0 NtUnmapViewOfSectionEx(long ptr long)
@ stdcall -syscall=0x01e1 NtUnsubscribeWnfStateChange(ptr)
@ stdcall -syscall=0x01e2 NtUpdateWnfStateData(ptr ptr long ptr ptr long long)
@ stdcall -syscall=0x01e3 NtVdmControl(long ptr)
@ stdcall -syscall=0x01e4 NtWaitForAlertByThreadId(ptr ptr)
@ stdcall -syscall=0x01e5 NtWaitForDebugEvent(long long ptr ptr)
@ stdcall -syscall=0x01e6 NtWaitForKeyedEvent(long ptr long ptr)
@ stdcall -syscall=0x005b NtWaitForMultipleObjects(long ptr long long ptr)
@ stdcall -syscall=0x001a NtWaitForMultipleObjects32(long ptr long long ptr)
@ stdcall -syscall=0x0004 NtWaitForSingleObject(long long ptr)
@ stdcall -syscall=0x01e7 NtWaitForWorkViaWorkerFactory(ptr ptr long ptr ptr)
@ stdcall -syscall=0x01e8 NtWaitHighEventPair(ptr)
@ stdcall -syscall=0x01e9 NtWaitLowEventPair(ptr)
@ stdcall -syscall=0x0001 NtWorkerFactoryWorkerReady(ptr)
@ stdcall -syscall -arch=win32 NtWow64AllocateVirtualMemory64(long ptr long long ptr long long)
@ stdcall -syscall -arch=win32 NtWow64GetNativeSystemInformation(long ptr long ptr)
@ stdcall -syscall -arch=win32 NtWow64IsProcessorFeaturePresent(long)
@ stdcall -syscall -arch=win32 NtWow64QueryInformationProcess64(long long ptr long ptr)
@ stdcall -syscall -arch=win32 NtWow64ReadVirtualMemory64(long long long ptr long long ptr)
@ stdcall -syscall -arch=win32 NtWow64WriteVirtualMemory64(long long long ptr long long ptr)
@ stdcall -syscall=0x0008 NtWriteFile(long long ptr ptr ptr ptr long ptr ptr)
@ stdcall -syscall=0x001b NtWriteFileGather(long long ptr ptr ptr ptr long ptr ptr)
@ stdcall -syscall=0x0057 NtWriteRequestData(long ptr long ptr long ptr)
@ stdcall -syscall=0x003a NtWriteVirtualMemory(long ptr ptr long ptr)
@ stdcall -syscall=0x0046 NtYieldExecution()
@ stdcall NtdllDefWindowProc_A(long long long long)
@ stdcall NtdllDefWindowProc_W(long long long long)
@ stdcall NtdllDialogWndProc_A(long long long long)
@ stdcall NtdllDialogWndProc_W(long long long long)
@ stdcall PfxFindPrefix(ptr ptr)
@ stdcall PfxInitialize(ptr)
@ stdcall PfxInsertPrefix(ptr ptr ptr)
@ stdcall PfxRemovePrefix(ptr ptr)
@ stdcall -arch=arm64ec ProcessPendingCrossProcessEmulatorWork()
# @ stub PropertyLengthAsVariant
@ stdcall RtlAbortRXact(ptr)
@ stdcall RtlAbsoluteToSelfRelativeSD(ptr ptr ptr)
@ stdcall RtlAcquirePebLock()
@ stdcall RtlAcquireReleaseSRWLockExclusive(ptr)
@ stdcall RtlAcquireResourceExclusive(ptr long)
@ stdcall RtlAcquireResourceShared(ptr long)
@ stdcall RtlAcquireSRWLockExclusive(ptr)
@ stdcall RtlAcquireSRWLockShared(ptr)
@ stdcall RtlActivateActivationContext(long ptr ptr)
@ stdcall RtlActivateActivationContextEx(long ptr ptr ptr)
@ stdcall -fastcall RtlActivateActivationContextUnsafeFast(ptr ptr)
@ stdcall RtlAddAccessAllowedAce(ptr long long ptr)
@ stdcall RtlAddAccessAllowedAceEx(ptr long long long ptr)
@ stdcall RtlAddAccessAllowedObjectAce(ptr long long long ptr ptr ptr)
@ stdcall RtlAddAccessDeniedAce(ptr long long ptr)
@ stdcall RtlAddAccessDeniedAceEx(ptr long long long ptr)
@ stdcall RtlAddAccessDeniedObjectAce(ptr long long long ptr ptr ptr)
@ stdcall RtlAddAce(ptr long long ptr long)
@ stdcall RtlAddActionToRXact(ptr long ptr long ptr long)
@ stdcall RtlAddAtomToAtomTable(ptr wstr ptr)
@ stdcall RtlAddAttributeActionToRXact(ptr long ptr long ptr long ptr long)
@ stdcall RtlAddAuditAccessAce(ptr long long ptr long long)
@ stdcall RtlAddAuditAccessAceEx(ptr long long long ptr long long)
@ stdcall RtlAddAuditAccessObjectAce(ptr long long long ptr ptr ptr long long)
# @ stub RtlAddCompoundAce
@ cdecl -arch=!i386 RtlAddFunctionTable(ptr long long)
@ stdcall -arch=!i386 RtlAddGrowableFunctionTable(ptr ptr long long long long)
@ stdcall RtlAddMandatoryAce(ptr long long long long ptr)
@ stdcall RtlAddProcessTrustLabelAce(ptr long long ptr long long)
# @ stub RtlAddRange
@ stdcall RtlAddRefActivationContext(ptr)
# @ stub RtlAddRefMemoryStream
@ stdcall RtlAddVectoredContinueHandler(long ptr)
@ stdcall RtlAddVectoredExceptionHandler(long ptr)
@ stdcall RtlAddressInSectionTable(ptr long long)
@ stdcall RtlAdjustPrivilege(long long long ptr)
@ stdcall RtlAllocateAndInitializeSid (ptr long long long long long long long long long ptr)
@ stdcall RtlAllocateHandle(ptr ptr)
@ stdcall RtlAllocateHeap(long long long)
@ stdcall RtlAnsiCharToUnicodeChar(ptr)
@ stdcall RtlAnsiStringToUnicodeSize(ptr)
@ stdcall RtlAnsiStringToUnicodeString(ptr ptr long)
@ stdcall RtlAppendAsciizToString(ptr str)
# @ stub RtlAppendPathElement
@ stdcall RtlAppendStringToString(ptr ptr)
@ stdcall RtlAppendUnicodeStringToString(ptr ptr)
@ stdcall RtlAppendUnicodeToString(ptr wstr)
# @ stub RtlApplicationVerifierStop
@ stdcall RtlApplyRXact(ptr)
@ stdcall RtlApplyRXactNoFlush(ptr)
@ stdcall RtlAreAllAccessesGranted(long long)
@ stdcall RtlAreAnyAccessesGranted(long long)
@ stdcall RtlAreBitsClear(ptr long long)
@ stdcall RtlAreBitsSet(ptr long long)
@ stdcall RtlAreLongPathsEnabled()
# @ stub RtlAssert2
@ stdcall RtlAssert(ptr ptr long str)
@ stdcall RtlBarrier(ptr long)
# @ stub RtlCancelTimer
@ stdcall -norelay RtlCaptureContext(ptr)
@ stdcall RtlCaptureStackBackTrace(long long ptr ptr)
# @ stub RtlCaptureStackContext
@ stdcall RtlCharToInteger(ptr long ptr)
# @ stub RtlCheckForOrphanedCriticalSections
# @ stub RtlCheckProcessParameters
@ stdcall RtlCheckRegistryKey(long ptr)
@ stdcall RtlCheckTokenCapability(ptr ptr ptr)
@ stdcall RtlCheckTokenMembership(ptr ptr ptr)
@ stdcall RtlCheckTokenMembershipEx(ptr ptr long ptr)
@ stdcall RtlClearAllBits(ptr)
@ stdcall RtlClearBits(ptr long long)
# @ stub RtlCloneMemoryStream
@ stub RtlClosePropertySet
# @ stub RtlCommitMemoryStream
@ stdcall RtlCompactHeap(long long)
@ stdcall RtlCompareMemory(ptr ptr long)
@ stdcall RtlCompareMemoryUlong(ptr long long)
@ stdcall RtlCompareString(ptr ptr long)
@ stdcall RtlCompareUnicodeString(ptr ptr long)
@ stdcall RtlCompareUnicodeStrings(ptr long ptr long long)
@ stdcall RtlCompressBuffer(long ptr long ptr long long ptr ptr)
@ stdcall RtlComputeCrc32(long ptr long)
# @ stub RtlComputeImportTableHash
# @ stub RtlComputePrivatizedDllName_U
@ stdcall RtlConsoleMultiByteToUnicodeN(ptr long ptr str long ptr)
@ stdcall RtlConvertDeviceFamilyInfoToString(ptr ptr ptr ptr)
@ stdcall RtlConvertExclusiveToShared(ptr)
@ stdcall -arch=win32 -ret64 RtlConvertLongToLargeInteger(long)
# @ stub RtlConvertPropertyToVariant
@ stdcall RtlConvertSRWLockExclusiveToShared(ptr)
@ stdcall RtlConvertSharedToExclusive(ptr)
@ stdcall RtlConvertSidToUnicodeString(ptr ptr long)
@ stdcall RtlConvertToAutoInheritSecurityObject(ptr ptr ptr ptr long ptr)
@ stub RtlConvertUiListToApiList
@ stdcall -arch=win32 -ret64 RtlConvertUlongToLargeInteger(long)
# @ stub RtlConvertVariantToProperty
@ stdcall RtlCopyContext(ptr long ptr)
@ stdcall RtlCopyExtendedContext(ptr long ptr)
@ stdcall RtlCopyLuid(ptr ptr)
@ stdcall RtlCopyLuidAndAttributesArray(long ptr ptr)
@ stdcall RtlCopyMappedMemory(ptr ptr long)
@ stdcall -arch=!i386 RtlCopyMemory(ptr ptr long)
@ stdcall -arch=x86_64 RtlCopyMemoryNonTemporal(ptr ptr long) RtlCopyMemory
# @ stub RtlCopyMemoryStreamTo
# @ stub RtlCopyOutOfProcessMemoryStreamTo
# @ stub RtlCopyRangeList
@ stdcall RtlCopySecurityDescriptor(ptr ptr)
@ stdcall RtlCopySid(long ptr ptr)
@ stdcall RtlCopySidAndAttributesArray(long ptr long ptr ptr ptr ptr)
@ stdcall RtlCopyString(ptr ptr)
@ stdcall RtlCopyUnicodeString(ptr ptr)
@ stdcall RtlCrc32(ptr long long)
@ stdcall -ret64 RtlCrc64(ptr long int64)
@ stdcall RtlCreateAcl(ptr long long)
@ stdcall RtlCreateActivationContext(long ptr long ptr ptr ptr)
@ stdcall RtlCreateAndSetSD(ptr long ptr ptr ptr)
@ stdcall RtlCreateAtomTable(long ptr)
# @ stub RtlCreateBootStatusDataFile
@ stdcall RtlCreateEnvironment(long ptr)
@ stdcall RtlCreateHeap(long ptr long long ptr ptr)
@ stdcall RtlCreateProcessParameters(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlCreateProcessParametersEx(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr long)
@ stub RtlCreatePropertySet
@ stdcall RtlCreateQueryDebugBuffer(long long)
@ stdcall RtlCreateRegistryKey(long wstr)
@ stdcall RtlCreateServiceSid(ptr ptr ptr)
@ stdcall RtlCreateSecurityDescriptor(ptr long)
# @ stub RtlCreateSystemVolumeInformationFolder
@ stdcall RtlCreateTagHeap(ptr long wstr wstr)
@ stdcall RtlCreateTimer(ptr ptr ptr ptr long long long)
@ stdcall RtlCreateTimerQueue(ptr)
@ stdcall RtlCreateUnicodeString(ptr wstr)
@ stdcall RtlCreateUnicodeStringFromAsciiz(ptr str)
@ stdcall RtlCreateUserProcess(ptr long ptr ptr ptr long long long long ptr)
@ stdcall RtlCreateUserSecurityObject(ptr long ptr ptr long ptr ptr)
@ stdcall RtlCreateUserStack(long long long long long ptr)
@ stdcall RtlCreateUserThread(long ptr long long long long ptr ptr ptr ptr)
@ stdcall RtlCustomCPToUnicodeN(ptr ptr long ptr str long)
@ stdcall RtlCutoverTimeToSystemTime(ptr ptr ptr long)
@ stdcall RtlDeNormalizeProcessParams(ptr)
@ stdcall RtlDeactivateActivationContext(long long)
@ stdcall -fastcall RtlDeactivateActivationContextUnsafeFast(ptr)
@ stdcall RtlDebugPrintTimes()
@ stdcall RtlDecodePointer(ptr)
@ stdcall RtlDecodeSystemPointer(ptr) RtlDecodePointer
@ stdcall RtlDecompressBuffer(long ptr long ptr long ptr)
@ stdcall RtlDecompressFragment(long ptr long ptr long long ptr ptr)
@ stdcall RtlDefaultNpAcl(ptr)
@ stdcall RtlDelete(ptr)
@ stdcall RtlDeleteAce(ptr long)
@ stdcall RtlDeleteAtomFromAtomTable(ptr long)
@ stdcall RtlDeleteBarrier(ptr)
@ stdcall RtlDeleteCriticalSection(ptr)
@ stdcall -arch=!i386 RtlDeleteGrowableFunctionTable(ptr)
@ stdcall RtlDeleteElementGenericTable(ptr ptr)
@ stdcall RtlDeleteElementGenericTableAvl(ptr ptr)
@ cdecl -arch=!i386 RtlDeleteFunctionTable(ptr)
@ stdcall RtlDeleteNoSplay(ptr ptr)
@ stub RtlDeleteOwnersRanges
@ stub RtlDeleteRange
@ stdcall RtlDeleteRegistryValue(long ptr wstr)
@ stdcall RtlDeleteResource(ptr)
@ stdcall RtlDeleteSecurityObject(ptr)
@ stdcall RtlDeleteTimer(ptr ptr ptr)
# @ stub RtlDeleteTimerQueue
@ stdcall RtlDeleteTimerQueueEx(ptr ptr)
@ stdcall RtlDeregisterSecureMemoryCacheCallback(ptr)
@ stdcall RtlDeregisterWait(ptr)
@ stdcall RtlDeregisterWaitEx(ptr ptr)
@ stdcall RtlDeriveCapabilitySidsFromName(ptr ptr ptr)
@ stdcall RtlDestroyAtomTable(ptr)
@ stdcall RtlDestroyEnvironment(ptr)
@ stdcall RtlDestroyHandleTable(ptr)
@ stdcall RtlDestroyHeap(long)
@ stdcall RtlDestroyProcessParameters(ptr)
@ stdcall RtlDestroyQueryDebugBuffer(ptr)
@ stdcall RtlDetermineDosPathNameType_U(wstr)
@ stdcall RtlDllShutdownInProgress()
# @ stub RtlDnsHostNameToComputerName
@ stdcall RtlDoesFileExists_U(wstr)
# @ stub RtlDosApplyFileIsolationRedirection_Ustr
@ stdcall RtlDosPathNameToNtPathName_U(wstr ptr ptr ptr)
@ stdcall RtlDosPathNameToNtPathName_U_WithStatus(wstr ptr ptr ptr)
@ stdcall RtlDosPathNameToRelativeNtPathName_U(wstr ptr ptr ptr)
@ stdcall RtlDosPathNameToRelativeNtPathName_U_WithStatus(wstr ptr ptr ptr)
@ stdcall RtlDosSearchPath_U(wstr wstr wstr long ptr ptr)
# @ stub RtlDosSearchPath_Ustr
@ stdcall RtlDowncaseUnicodeChar(long)
@ stdcall RtlDowncaseUnicodeString(ptr ptr long)
@ stdcall RtlDumpResource(ptr)
@ stdcall RtlDuplicateUnicodeString(long ptr ptr)
@ stdcall RtlEmptyAtomTable(ptr long)
# @ stub RtlEnableEarlyCriticalSectionEventCreation
@ stdcall RtlEncodePointer(ptr)
@ stdcall RtlEncodeSystemPointer(ptr) RtlEncodePointer
@ stdcall -arch=win32 -ret64 RtlEnlargedIntegerMultiply(long long)
@ stdcall -arch=win32 RtlEnlargedUnsignedDivide(int64 long ptr)
@ stdcall -arch=win32 -ret64 RtlEnlargedUnsignedMultiply(long long)
@ stdcall RtlEnterCriticalSection(ptr)
@ stdcall RtlEnumProcessHeaps(ptr ptr)
@ stdcall RtlEnumerateGenericTable(ptr long)
# @ stub RtlEnumerateGenericTableAvl
# @ stub RtlEnumerateGenericTableLikeADirectory
@ stdcall RtlEnumerateGenericTableWithoutSplaying(ptr ptr)
@ stdcall RtlEnumerateGenericTableWithoutSplayingAvl(ptr ptr)
@ stub RtlEnumerateProperties
@ stdcall RtlEqualComputerName(ptr ptr)
@ stdcall RtlEqualDomainName(ptr ptr)
@ stdcall RtlEqualLuid(ptr ptr)
@ stdcall RtlEqualPrefixSid(ptr ptr)
@ stdcall RtlEqualSid(ptr ptr)
@ stdcall RtlEqualString(ptr ptr long)
@ stdcall RtlEqualUnicodeString(ptr ptr long)
@ stdcall RtlEqualWnfChangeStamps(long long)
@ stdcall RtlEraseUnicodeString(ptr)
@ stdcall RtlEthernetAddressToStringA(ptr ptr)
@ stdcall RtlEthernetAddressToStringW(ptr ptr)
@ stdcall RtlEthernetStringToAddressA(str ptr ptr)
@ stdcall RtlEthernetStringToAddressW(wstr ptr ptr)
@ stdcall RtlExitUserProcess(long)
@ stdcall RtlExitUserThread(long)
@ stdcall RtlExpandEnvironmentStrings(ptr wstr long ptr long ptr)
@ stdcall RtlExpandEnvironmentStrings_U(ptr ptr ptr ptr)
@ stub RtlExtendHeap
@ stdcall -arch=win32 -ret64 RtlExtendedIntegerMultiply(int64 long)
@ stdcall -arch=win32 -ret64 RtlExtendedLargeIntegerDivide(int64 long ptr)
@ stdcall -arch=win32 -ret64 RtlExtendedMagicDivide(int64 int64 long)
@ stdcall RtlFillMemory(ptr long long)
@ stdcall -arch=win64 RtlFillMemoryNonTemporal(ptr long long)
@ stdcall RtlFillMemoryUlong(ptr long long)
@ stdcall RtlFinalReleaseOutOfProcessMemoryStream(ptr)
@ stdcall RtlFindActivationContextSectionGuid(long ptr long ptr ptr)
@ stdcall RtlFindActivationContextSectionString(long ptr long ptr ptr)
@ stdcall RtlFindCharInUnicodeString(long ptr ptr ptr)
@ stdcall RtlFindClearBits(ptr long long)
@ stdcall RtlFindClearBitsAndSet(ptr long long)
@ stdcall RtlFindClearRuns(ptr ptr long long)
@ stdcall RtlFindExportedRoutineByName(ptr str)
@ stdcall RtlFindLastBackwardRunClear(ptr long ptr)
@ stdcall RtlFindLastBackwardRunSet(ptr long ptr)
@ stdcall RtlFindLeastSignificantBit(int64)
@ stdcall RtlFindLongestRunClear(ptr ptr)
@ stdcall RtlFindLongestRunSet(ptr ptr)
@ stdcall RtlFindMessage(long long long long ptr)
@ stdcall RtlFindMostSignificantBit(int64)
@ stdcall RtlFindNextForwardRunClear(ptr long ptr)
@ stdcall RtlFindNextForwardRunSet(ptr long ptr)
@ stub RtlFindRange
@ stdcall RtlFindSetBits(ptr long long)
@ stdcall RtlFindSetBitsAndClear(ptr long long)
@ stdcall RtlFindSetRuns(ptr ptr long long)
@ stdcall RtlFindUnicodeSubstring(ptr ptr long)
@ stdcall RtlFirstEntrySList(ptr)
@ stdcall RtlFirstFreeAce(ptr ptr)
@ stdcall RtlFlsAlloc(ptr ptr)
@ stdcall RtlFlsFree(long)
@ stdcall RtlFlsGetValue(long ptr)
@ stdcall RtlFlsSetValue(long ptr)
@ stdcall RtlFlushHeaps()
@ stub RtlFlushPropertySet
@ stdcall RtlFlushSecureMemoryCache(ptr long)
@ stdcall RtlFormatCurrentUserKeyPath(ptr)
@ stdcall RtlFormatMessage(ptr long long long long ptr ptr long ptr)
@ stdcall RtlFormatMessageEx(ptr long long long long ptr ptr long ptr long)
@ stdcall RtlFreeActivationContextStack(ptr)
@ stdcall RtlFreeAnsiString(ptr)
@ stdcall RtlFreeHandle(ptr ptr)
@ stdcall RtlFreeHeap(long long ptr)
@ stdcall RtlFreeOemString(ptr)
# @ stub RtlFreeRangeList
@ stdcall RtlFreeSid (ptr)
@ stdcall RtlFreeThreadActivationContextStack()
@ stdcall RtlFreeUTF8String(ptr)
@ stdcall RtlFreeUnicodeString(ptr)
@ stdcall RtlFreeUserStack(ptr)
@ stdcall RtlGetAppContainerSidType(ptr ptr)
@ stdcall RtlGetCriticalSectionRecursionCount(ptr)
@ stdcall RtlGetCurrentProcessorNumber()
@ stdcall RtlGetCurrentServiceSessionId()
@ stdcall RtlGetDeviceFamilyInfoEnum(ptr ptr ptr)
@ stdcall RtlGUIDFromString(ptr ptr)
@ stdcall RtlGenerate8dot3Name(ptr long ptr ptr)
@ stdcall RtlGetAce(ptr long ptr)
@ stdcall RtlGetActiveActivationContext(ptr)
@ stdcall RtlGetCallersAddress(ptr ptr)
@ stdcall RtlGetCompressionWorkSpaceSize(long ptr ptr)
@ stdcall RtlGetControlSecurityDescriptor(ptr ptr ptr)
@ stdcall RtlGetCurrentDirectory_U(long ptr)
@ stdcall RtlGetCurrentPeb()
@ stdcall RtlGetCurrentProcessorNumberEx(ptr)
@ stdcall RtlGetCurrentTransaction()
@ stdcall RtlGetDaclSecurityDescriptor(ptr ptr ptr ptr)
@ stdcall RtlGetElementGenericTable(ptr long)
# @ stub RtlGetElementGenericTableAvl
@ stdcall RtlGetEnabledExtendedFeatures(int64)
@ stdcall RtlGetExePath(wstr ptr)
@ stdcall RtlGetExtendedContextLength(long ptr)
@ stdcall RtlGetExtendedContextLength2(long ptr int64)
@ stdcall -ret64 RtlGetExtendedFeaturesMask(ptr)
# @ stub RtlGetFirstRange
@ stdcall RtlGetFrame()
@ stdcall RtlGetFullPathName_U(wstr long ptr ptr)
@ stdcall RtlGetFullPathName_UEx(wstr long ptr ptr ptr)
@ stdcall RtlGetGroupSecurityDescriptor(ptr ptr ptr)
@ stdcall -ret64 RtlGetInterruptTimePrecise(ptr)
@ stdcall RtlGetLastNtStatus()
@ stdcall RtlGetLastWin32Error()
@ stdcall RtlGetLengthWithoutLastFullDosOrNtPathElement(long ptr ptr)
# Yes, Microsoft really misspelled this one!
@ stdcall RtlGetLengthWithoutTrailingPathSeperators(long ptr ptr)
@ stdcall RtlGetLocaleFileMappingAddress(ptr ptr ptr)
@ stdcall RtlGetLongestNtPathLength()
@ stdcall RtlGetNativeSystemInformation(long ptr long ptr)
# @ stub RtlGetNextRange
@ stdcall RtlGetNtGlobalFlags()
@ stdcall RtlGetNtProductType(ptr)
@ stdcall RtlGetNtSystemRoot()
@ stdcall RtlGetNtVersionNumbers(ptr ptr ptr)
@ stdcall RtlGetOwnerSecurityDescriptor(ptr ptr ptr)
@ stdcall RtlGetProductInfo(long long long long ptr)
@ stdcall RtlGetProcessHeaps(long ptr)
@ stdcall RtlGetProcessPreferredUILanguages(long ptr ptr ptr)
@ stdcall RtlGetSaclSecurityDescriptor(ptr ptr ptr ptr)
@ stdcall RtlGetSearchPath(ptr)
@ stdcall RtlGetSecurityDescriptorRMControl(ptr ptr)
# @ stub RtlGetSetBootStatusData
@ stdcall RtlGetSuiteMask()
@ stdcall RtlGetSystemPreferredUILanguages(long long ptr ptr ptr)
@ stdcall -ret64 RtlGetSystemTimeAndBias(ptr ptr ptr)
@ stdcall -ret64 RtlGetSystemTimePrecise()
@ stdcall RtlGetThreadErrorMode()
@ stdcall RtlGetThreadPreferredUILanguages(long ptr ptr ptr)
@ stdcall RtlGetUnloadEventTrace()
@ stdcall RtlGetUnloadEventTraceEx(ptr ptr ptr)
@ stdcall RtlGetUserInfoHeap(ptr long ptr ptr ptr)
@ stdcall RtlGetUserPreferredUILanguages(long long ptr ptr ptr)
@ stdcall RtlGetVersion(ptr)
@ stdcall -arch=!i386 RtlGrowFunctionTable(ptr long)
@ stub RtlGuidToPropertySetName
@ stdcall RtlHashUnicodeString(ptr long long ptr)
@ stdcall RtlIdentifierAuthoritySid(ptr)
@ stdcall RtlIdnToAscii(long wstr long ptr ptr)
@ stdcall RtlIdnToNameprepUnicode(long wstr long ptr ptr)
@ stdcall RtlIdnToUnicode(long wstr long ptr ptr)
@ stdcall RtlImageDirectoryEntryToData(long long long ptr)
@ stdcall RtlImageNtHeader(long)
@ stdcall RtlImageRvaToSection(ptr long long)
@ stdcall RtlImageRvaToVa(ptr long long ptr)
@ stdcall RtlImpersonateSelf(long)
@ stdcall RtlInitAnsiString(ptr str)
@ stdcall RtlInitAnsiStringEx(ptr str)
@ stdcall RtlInitBarrier(ptr long long)
@ stdcall RtlInitCodePageTable(ptr ptr)
# @ stub RtlInitMemoryStream
@ stdcall RtlInitNlsTables(ptr ptr ptr ptr)
# @ stub RtlInitOutOfProcessMemoryStream
@ stdcall RtlInitString(ptr str)
@ stdcall RtlInitUnicodeString(ptr wstr)
@ stdcall RtlInitUnicodeStringEx(ptr wstr)
# @ stub RtlInitializeAtomPackage
@ stdcall RtlInitializeBitMap(ptr ptr long)
@ stdcall RtlInitializeConditionVariable(ptr)
@ stdcall RtlInitializeContext(long ptr ptr ptr ptr)
@ stdcall RtlInitializeCriticalSection(ptr)
@ stdcall RtlInitializeCriticalSectionAndSpinCount(ptr long)
@ stdcall RtlInitializeCriticalSectionEx(ptr long long)
@ stdcall RtlInitializeExtendedContext(ptr long ptr)
@ stdcall RtlInitializeExtendedContext2(ptr long ptr int64)
@ stdcall RtlInitializeGenericTable(ptr ptr ptr ptr ptr)
@ stdcall RtlInitializeGenericTableAvl(ptr ptr ptr ptr ptr)
@ stdcall RtlInitializeHandleTable(long long ptr)
@ stdcall RtlInitializeNtUserPfn(ptr long ptr long ptr long)
@ stdcall RtlInitializeRXact(long long ptr)
# @ stub RtlInitializeRangeList
@ stdcall RtlInitializeResource(ptr)
@ stdcall RtlInitializeSListHead(ptr)
@ stdcall RtlInitializeSRWLock(ptr)
@ stdcall RtlInitializeSid(ptr ptr long)
# @ stub RtlInitializeStackTraceDataBase
@ stdcall RtlInsertElementGenericTable(ptr ptr long ptr)
@ stdcall RtlInsertElementGenericTableAvl(ptr ptr long ptr)
@ cdecl -arch=!i386 RtlInstallFunctionTableCallback(long long long ptr ptr wstr)
@ stdcall RtlInt64ToUnicodeString(int64 long ptr)
@ stdcall RtlIntegerToChar(long long long ptr)
@ stdcall RtlIntegerToUnicodeString(long long ptr)
@ stdcall -arch=win32 -ret64 RtlInterlockedCompareExchange64(ptr int64 int64)
@ stdcall RtlInterlockedFlushSList(ptr)
@ stdcall RtlInterlockedPopEntrySList(ptr)
@ stdcall RtlInterlockedPushEntrySList(ptr ptr)
@ stdcall -fastcall RtlInterlockedPushListSList(ptr ptr ptr long)
@ stdcall RtlInterlockedPushListSListEx(ptr ptr ptr long)
# @ stub RtlInvertRangeList
@ stdcall RtlIpv4AddressToStringA(ptr ptr)
@ stdcall RtlIpv4AddressToStringExA(ptr long ptr ptr)
@ stdcall RtlIpv4AddressToStringExW(ptr long ptr ptr)
@ stdcall RtlIpv4AddressToStringW(ptr ptr)
@ stdcall RtlIpv4StringToAddressA(str long ptr ptr)
@ stdcall RtlIpv4StringToAddressExA(str long ptr ptr)
@ stdcall RtlIpv4StringToAddressExW(wstr long ptr ptr)
@ stdcall RtlIpv4StringToAddressW(wstr long ptr ptr)
@ stdcall RtlIpv6AddressToStringA(ptr ptr)
@ stdcall RtlIpv6AddressToStringExA(ptr long long ptr ptr)
@ stdcall RtlIpv6AddressToStringExW(ptr long long ptr ptr)
@ stdcall RtlIpv6AddressToStringW(ptr ptr)
@ stdcall RtlIpv6StringToAddressA(str ptr ptr)
@ stdcall RtlIpv6StringToAddressExA(str ptr ptr ptr)
@ stdcall RtlIpv6StringToAddressExW(wstr ptr ptr ptr)
@ stdcall RtlIpv6StringToAddressW(wstr ptr ptr)
@ stdcall RtlIsActivationContextActive(ptr)
@ stdcall RtlIsCriticalSectionLocked(ptr)
@ stdcall RtlIsCriticalSectionLockedByThread(ptr)
@ stdcall RtlIsCurrentProcess(long)
@ stdcall RtlIsCurrentThread(long)
@ stdcall RtlIsDosDeviceName_U(wstr)
@ stdcall -arch=x86_64 -norelay RtlIsEcCode(ptr)
@ stdcall RtlIsGenericTableEmpty(ptr)
# @ stub RtlIsGenericTableEmptyAvl
@ stdcall RtlIsNameLegalDOS8Dot3(ptr ptr ptr)
@ stdcall RtlIsNormalizedString(long wstr long ptr)
@ stdcall RtlIsProcessorFeaturePresent(long)
# @ stub RtlIsRangeAvailable
@ stdcall RtlIsTextUnicode(ptr long ptr)
# @ stub RtlIsThreadWithinLoaderCallout
@ stdcall RtlIsValidHandle(ptr ptr)
@ stdcall RtlIsValidIndexHandle(ptr long ptr)
@ stdcall RtlIsValidLocaleName(wstr long)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerAdd(int64 int64)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerArithmeticShift(int64 long)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerDivide(int64 int64 ptr)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerNegate(int64)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerShiftLeft(int64 long)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerShiftRight(int64 long)
@ stdcall -arch=win32 -ret64 RtlLargeIntegerSubtract(int64 int64)
@ stdcall RtlLargeIntegerToChar(ptr long long ptr)
@ stdcall RtlLcidToLocaleName(long ptr long long)
@ stdcall RtlLeaveCriticalSection(ptr)
@ stdcall RtlLengthRequiredSid(long)
@ stdcall RtlLengthSecurityDescriptor(ptr)
@ stdcall RtlLengthSid(ptr)
@ stdcall RtlLocalTimeToSystemTime(ptr ptr)
@ stdcall RtlLocaleNameToLcid(wstr ptr long)
@ stdcall RtlLocateExtendedFeature(ptr long ptr)
@ stdcall RtlLocateExtendedFeature2(ptr long ptr ptr)
@ stdcall RtlLocateLegacyContext(ptr ptr)
# @ stub RtlLockBootStatusData
@ stdcall RtlLockHeap(long)
# @ stub RtlLockMemoryStreamRegion
# @ stub RtlLogStackBackTrace
@ stdcall RtlLookupAtomInAtomTable(ptr wstr ptr)
@ stdcall RtlLookupElementGenericTable(ptr ptr)
@ stdcall RtlLookupElementGenericTableAvl(ptr ptr)
@ stdcall -arch=!i386 RtlLookupFunctionEntry(long ptr ptr)
@ stdcall -arch=!i386 RtlLookupFunctionTable(long ptr ptr)
@ stdcall RtlMakeSelfRelativeSD(ptr ptr ptr)
@ stdcall RtlMapGenericMask(ptr ptr)
# @ stub RtlMapSecurityErrorToNtStatus
# @ stub RtlMergeRangeLists
@ stdcall RtlMoveMemory(ptr ptr long)
# @ stub RtlMultiAppendUnicodeStringBuffer
@ stdcall RtlMultiByteToUnicodeN(ptr long ptr ptr long)
@ stdcall RtlMultiByteToUnicodeSize(ptr str long)
@ stdcall RtlNewInstanceSecurityObject(long long ptr ptr ptr ptr ptr long long ptr)
@ stdcall RtlNewSecurityGrantedAccess(long ptr ptr long ptr ptr)
@ stdcall RtlNewSecurityObject(ptr ptr ptr long ptr ptr)
@ stdcall RtlNewSecurityObjectEx(ptr ptr ptr ptr long long long ptr)
@ stdcall RtlNewSecurityObjectWithMultipleInheritance(ptr ptr ptr ptr long long long long ptr)
@ stdcall RtlNormalizeProcessParams(ptr)
@ stdcall RtlNormalizeString(long wstr long ptr ptr)
# @ stub RtlNtPathNameToDosPathName
@ stdcall RtlNtStatusToDosError(long)
@ stdcall RtlNtStatusToDosErrorNoTeb(long)
@ stdcall RtlNumberGenericTableElements(ptr)
@ stdcall RtlNumberGenericTableElementsAvl(ptr)
@ stdcall RtlNumberOfClearBits(ptr)
@ stdcall RtlNumberOfSetBits(ptr)
@ stdcall RtlOemStringToUnicodeSize(ptr)
@ stdcall RtlOemStringToUnicodeString(ptr ptr long)
@ stdcall RtlOemToUnicodeN(ptr long ptr ptr long)
@ stdcall -arch=win64 RtlOpenCrossProcessEmulatorWorkConnection(long ptr ptr)
@ stdcall RtlOpenCurrentUser(long ptr)
@ stdcall RtlPcToFileHeader(ptr ptr)
@ stdcall RtlPinAtomInAtomTable(ptr long)
@ stdcall RtlPopFrame(ptr)
@ stdcall RtlPrefixString(ptr ptr long)
@ stdcall RtlPrefixUnicodeString(ptr ptr long)
@ stdcall RtlProcessFlsData(ptr long)
@ stub RtlPropertySetNameToGuid
@ stdcall RtlProtectHeap(ptr long)
@ stdcall RtlPushFrame(ptr)
@ stdcall RtlQueryActivationContextApplicationSettings(long ptr wstr wstr ptr long ptr)
@ stdcall RtlQueryAtomInAtomTable(ptr long ptr ptr ptr ptr)
@ stdcall RtlQueryDepthSList(ptr)
@ stdcall RtlQueryDynamicTimeZoneInformation(ptr)
@ stdcall RtlQueryEnvironmentVariable_U(ptr ptr ptr)
@ stdcall RtlQueryEnvironmentVariable(ptr ptr long ptr long ptr)
@ stdcall RtlQueryHeapInformation(long long ptr long ptr)
@ stdcall RtlQueryInformationAcl(ptr ptr long long)
@ stdcall RtlQueryInformationActivationContext(long long ptr long ptr long ptr)
@ stdcall RtlQueryInformationActiveActivationContext(long ptr long ptr)
@ stdcall RtlQueryInterfaceMemoryStream(ptr ptr ptr)
@ stdcall RtlQueryPackageIdentity(ptr ptr ptr ptr ptr ptr)
@ stdcall RtlQueryPackageIdentityEx(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlQueryPerformanceCounter(ptr)
@ stdcall RtlQueryPerformanceFrequency(ptr)
@ stdcall RtlQueryProcessBackTraceInformation(ptr)
@ stdcall RtlQueryProcessDebugInformation(long long ptr)
@ stdcall RtlQueryProcessHeapInformation(ptr)
@ stdcall RtlQueryProcessLockInformation(ptr)
@ stdcall RtlQueryProcessPlaceholderCompatibilityMode()
@ stub RtlQueryProperties
@ stub RtlQueryPropertyNames
@ stub RtlQueryPropertySet
@ stdcall RtlQueryRegistryValues(long ptr ptr ptr ptr)
@ stdcall RtlQueryRegistryValuesEx(long ptr ptr ptr ptr) RtlQueryRegistryValues
@ stdcall RtlQuerySecurityObject(ptr long ptr long ptr)
@ stdcall RtlQueryTagHeap(ptr long long long ptr)
@ stdcall RtlQueryTimeZoneInformation(ptr)
@ stdcall RtlQueryUnbiasedInterruptTime(ptr)
@ stdcall RtlQueueApcWow64Thread(ptr ptr ptr ptr ptr)
@ stdcall RtlQueueWorkItem(ptr ptr long)
@ stdcall -norelay RtlRaiseException(ptr)
@ stdcall RtlRaiseStatus(long)
@ stdcall RtlRandom(ptr)
@ stdcall RtlRandomEx(ptr)
@ stdcall RtlRbInsertNodeEx(ptr ptr long ptr)
@ stdcall RtlRbRemoveNode(ptr ptr)
@ stdcall RtlReAllocateHeap(long long ptr long)
@ stdcall RtlReadMemoryStream(ptr ptr long ptr)
@ stdcall RtlReadOutOfProcessMemoryStream(ptr ptr long ptr)
@ stdcall RtlRealPredecessor(ptr)
@ stdcall RtlRealSuccessor(ptr)
@ stdcall RtlRegisterSecureMemoryCacheCallback(ptr)
@ stdcall RtlRegisterWait(ptr ptr ptr ptr long long)
@ stdcall RtlReleaseActivationContext(ptr)
@ stdcall RtlReleaseMemoryStream(ptr)
@ stdcall RtlReleasePath(ptr)
@ stdcall RtlReleasePebLock()
@ stdcall RtlReleaseRelativeName(ptr)
@ stdcall RtlReleaseResource(ptr)
@ stdcall RtlReleaseSRWLockExclusive(ptr)
@ stdcall RtlReleaseSRWLockShared(ptr)
@ stdcall RtlRemoteCall(long long ptr long ptr long long)
@ stdcall RtlRemoveVectoredContinueHandler(ptr)
@ stdcall RtlRemoveVectoredExceptionHandler(ptr)
@ stdcall RtlResetNtUserPfn()
@ stdcall RtlResetRtlTranslations(ptr)
@ cdecl RtlRestoreContext(ptr ptr)
@ stdcall RtlRestoreLastWin32Error(long) RtlSetLastWin32Error
@ stdcall RtlRetrieveNtUserPfn(ptr ptr ptr)
@ stdcall RtlRevertMemoryStream(ptr)
@ stdcall RtlRunDecodeUnicodeString(long ptr)
@ stdcall RtlRunEncodeUnicodeString(ptr ptr)
@ stdcall RtlRunOnceBeginInitialize(ptr long ptr)
@ stdcall RtlRunOnceComplete(ptr long ptr)
@ stdcall RtlRunOnceExecuteOnce(ptr ptr ptr ptr)
@ stdcall RtlRunOnceInitialize(ptr)
@ stdcall RtlSecondsSince1970ToTime(long ptr)
@ stdcall RtlSecondsSince1980ToTime(long ptr)
# @ stub RtlSeekMemoryStream
# @ stub RtlSelfRelativeToAbsoluteSD2
@ stdcall RtlSelfRelativeToAbsoluteSD(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlSetAllBits(ptr)
# @ stub RtlSetAttributesSecurityDescriptor
@ stdcall RtlSetBits(ptr long long)
@ stdcall RtlSetControlSecurityDescriptor(ptr long long)
@ stdcall RtlSetCriticalSectionSpinCount(ptr long)
@ stdcall RtlSetCurrentDirectory_U(ptr)
@ stdcall RtlSetCurrentEnvironment(wstr ptr)
@ stdcall RtlSetCurrentTransaction(ptr)
@ stdcall RtlSetDaclSecurityDescriptor(ptr long ptr long)
@ stdcall RtlSetEnvironmentVariable(ptr ptr ptr)
@ stdcall RtlSetExtendedFeaturesMask(ptr int64)
@ stdcall RtlSetGroupSecurityDescriptor(ptr ptr long)
@ stdcall RtlSetHeapInformation(long long ptr long)
@ stdcall RtlSetInformationAcl(ptr ptr long long)
@ stdcall RtlSetIoCompletionCallback(long ptr long)
@ stdcall RtlSetLastWin32Error(long)
@ stdcall RtlSetLastWin32ErrorAndNtStatusFromNtStatus(long)
# @ stub RtlSetMemoryStreamSize
@ stdcall RtlSetOwnerSecurityDescriptor(ptr ptr long)
# @ stub RtlSetProcessIsCritical
@ stdcall RtlSetProcessPreferredUILanguages(long ptr ptr)
@ stub RtlSetProperties
@ stub RtlSetPropertyClassId
@ stub RtlSetPropertyNames
@ stub RtlSetPropertySetClassId
@ stdcall RtlSetSaclSecurityDescriptor(ptr long ptr long)
@ stdcall RtlSetSearchPathMode(long)
# @ stub RtlSetSecurityDescriptorRMControl
@ stdcall RtlSetSecurityObject(long ptr ptr ptr long)
# @ stub RtlSetSecurityObjectEx
@ stdcall RtlSetThreadErrorMode(long ptr)
# @ stub RtlSetThreadIsCritical
@ stdcall RtlSetThreadPreferredUILanguages(long ptr ptr)
# @ stub RtlSetThreadPoolStartFunc
@ stdcall RtlSetTimeZoneInformation(ptr)
# @ stub RtlSetTimer
@ stdcall RtlSetUnhandledExceptionFilter(ptr)
@ stub RtlSetUnicodeCallouts
@ stdcall RtlSetUserFlagsHeap(ptr long ptr long long)
@ stdcall RtlSetUserValueHeap(ptr long ptr ptr)
@ stdcall RtlSizeHeap(long long ptr)
@ stdcall RtlSleepConditionVariableCS(ptr ptr ptr)
@ stdcall RtlSleepConditionVariableSRW(ptr ptr ptr long)
@ stdcall RtlSplay(ptr)
@ stdcall RtlStartRXact(ptr)
# @ stub RtlStatMemoryStream
@ stdcall RtlStringFromGUID(ptr ptr)
@ stdcall RtlSubAuthorityCountSid(ptr)
@ stdcall RtlSubAuthoritySid(ptr long)
@ stdcall RtlSubtreePredecessor(ptr)
@ stdcall RtlSubtreeSuccessor(ptr)
@ stdcall RtlSystemTimeToLocalTime(ptr ptr)
@ stdcall RtlTimeFieldsToTime(ptr ptr)
@ stdcall RtlTimeToElapsedTimeFields(ptr ptr)
@ stdcall RtlTimeToSecondsSince1970(ptr ptr)
@ stdcall RtlTimeToSecondsSince1980(ptr ptr)
@ stdcall RtlTimeToTimeFields (ptr ptr)
# @ stub RtlTraceDatabaseAdd
# @ stub RtlTraceDatabaseCreate
# @ stub RtlTraceDatabaseDestroy
# @ stub RtlTraceDatabaseEnumerate
# @ stub RtlTraceDatabaseFind
# @ stub RtlTraceDatabaseLock
# @ stub RtlTraceDatabaseUnlock
# @ stub RtlTraceDatabaseValidate
@ stdcall RtlTryAcquireSRWLockExclusive(ptr)
@ stdcall RtlTryAcquireSRWLockShared(ptr)
@ stdcall RtlTryEnterCriticalSection(ptr)
@ stdcall RtlUTF8ToUnicodeN(ptr long ptr ptr long)
@ stdcall -fastcall -arch=i386 -norelay RtlUlongByteSwap(long)
@ stdcall -fastcall -arch=i386 -norelay RtlUlonglongByteSwap(int64)
# @ stub RtlUnhandledExceptionFilter2
# @ stub RtlUnhandledExceptionFilter
@ stdcall RtlUnicodeStringToAnsiSize(ptr)
@ stdcall RtlUnicodeStringToAnsiString(ptr ptr long)
@ stdcall RtlUnicodeStringToCountedOemString(ptr ptr long)
@ stdcall RtlUnicodeStringToInteger(ptr long ptr)
@ stdcall RtlUnicodeStringToOemSize(ptr)
@ stdcall RtlUnicodeStringToOemString(ptr ptr long)
@ stdcall RtlUnicodeToCustomCPN(ptr ptr long ptr wstr long)
@ stdcall RtlUnicodeToMultiByteN(ptr long ptr ptr long)
@ stdcall RtlUnicodeToMultiByteSize(ptr ptr long)
@ stdcall RtlUnicodeToOemN(ptr long ptr ptr long)
@ stdcall RtlUnicodeToUTF8N(ptr long ptr ptr long)
@ stdcall RtlUniform(ptr)
# @ stub RtlUnlockBootStatusData
@ stdcall RtlUnlockHeap(long)
# @ stub RtlUnlockMemoryStreamRegion
@ stdcall -norelay RtlUnwind(ptr ptr ptr ptr)
@ stdcall -arch=!i386 RtlUnwindEx(ptr ptr ptr ptr ptr ptr)
@ stdcall RtlUpcaseUnicodeChar(long)
@ stdcall RtlUpcaseUnicodeString(ptr ptr long)
@ stdcall RtlUpcaseUnicodeStringToAnsiString(ptr ptr long)
@ stdcall RtlUpcaseUnicodeStringToCountedOemString(ptr ptr long)
@ stdcall RtlUpcaseUnicodeStringToOemString(ptr ptr long)
@ stdcall RtlUpcaseUnicodeToCustomCPN(ptr ptr long ptr wstr long)
@ stdcall RtlUpcaseUnicodeToMultiByteN(ptr long ptr ptr long)
@ stdcall RtlUpcaseUnicodeToOemN(ptr long ptr ptr long)
@ stdcall RtlUpdateTimer(ptr ptr long long)
@ stdcall RtlUpperChar(long)
@ stdcall RtlUpperString(ptr ptr)
@ stub RtlUsageHeap
@ stdcall -norelay RtlUserThreadStart(ptr ptr)
@ stdcall -fastcall -arch=i386 -norelay RtlUshortByteSwap(long)
@ stdcall RtlValidAcl(ptr)
@ stdcall RtlValidRelativeSecurityDescriptor(ptr long long)
@ stdcall RtlValidSecurityDescriptor(ptr)
@ stdcall RtlValidSid(ptr)
@ stdcall RtlValidateHeap(long long ptr)
@ stdcall RtlValidateProcessHeaps()
# @ stub RtlValidateUnicodeString
@ stdcall RtlVerifyVersionInfo(ptr long int64)
@ stdcall -arch=!i386 RtlVirtualUnwind(long long long ptr ptr ptr ptr ptr)
@ stdcall -arch=!i386 RtlVirtualUnwind2(long long long ptr ptr ptr ptr ptr ptr ptr ptr ptr long)
@ stdcall RtlWaitOnAddress(ptr ptr long ptr)
@ stdcall RtlWakeAddressAll(ptr)
@ stdcall RtlWakeAddressSingle(ptr)
@ stdcall RtlWakeAllConditionVariable(ptr)
@ stdcall RtlWakeConditionVariable(ptr)
@ stdcall RtlWalkFrameChain(ptr long long)
@ stdcall RtlWalkHeap(long ptr)
@ stdcall RtlWow64EnableFsRedirection(long)
@ stdcall RtlWow64EnableFsRedirectionEx(long ptr)
@ stdcall -arch=win64 RtlWow64GetCpuAreaInfo(ptr long ptr)
@ stdcall -arch=win64 RtlWow64GetCurrentCpuArea(ptr ptr ptr)
@ stdcall RtlWow64GetCurrentMachine()
@ stdcall RtlWow64GetProcessMachines(long ptr ptr)
@ stdcall RtlWow64GetSharedInfoProcess(long ptr ptr)
@ stdcall -arch=win64 RtlWow64GetThreadContext(long ptr)
@ stdcall -arch=win64 RtlWow64GetThreadSelectorEntry(long ptr long ptr)
@ stdcall RtlWow64IsWowGuestMachineSupported(long ptr)
@ stdcall -arch=win64 RtlWow64PopAllCrossProcessWorkFromWorkList(ptr ptr)
@ stdcall -arch=win64 RtlWow64PopCrossProcessWorkFromFreeList(ptr)
@ stdcall -arch=win64 RtlWow64PushCrossProcessWorkOntoFreeList(ptr ptr)
@ stdcall -arch=win64 RtlWow64PushCrossProcessWorkOntoWorkList(ptr ptr ptr)
@ stdcall -arch=win64 RtlWow64RequestCrossProcessHeavyFlush(ptr)
@ stdcall -arch=win64 RtlWow64SetThreadContext(long ptr)
@ stdcall -arch=win64 RtlWow64SuspendThread(long ptr)
@ stdcall RtlWriteMemoryStream(ptr ptr long ptr)
@ stdcall RtlWriteRegistryValue(long ptr wstr long ptr long)
@ stdcall RtlZeroHeap(ptr long)
@ stdcall RtlZeroMemory(ptr long)
@ stdcall RtlZombifyActivationContext(ptr)
# @ stub RtlpApplyLengthFunction
# @ stub RtlpEnsureBufferSize
# @ stub RtlpNotOwnerCriticalSection
@ stdcall RtlpNtCreateKey(ptr long ptr long ptr ptr)
@ stdcall RtlpNtEnumerateSubKey(ptr ptr long long)
@ stdcall RtlpNtMakeTemporaryKey(ptr)
@ stdcall RtlpNtOpenKey(ptr long ptr long)
@ stdcall RtlpNtQueryValueKey(long ptr ptr ptr ptr)
@ stdcall RtlpNtSetValueKey(ptr long ptr long)
@ stdcall RtlpQueryDefaultUILanguage(ptr long)
@ stdcall RtlpUnWaitCriticalSection(ptr)
@ stdcall RtlpWaitForCriticalSection(ptr)
@ stdcall RtlxAnsiStringToUnicodeSize(ptr) RtlAnsiStringToUnicodeSize
@ stdcall RtlxOemStringToUnicodeSize(ptr) RtlOemStringToUnicodeSize
@ stdcall RtlxUnicodeStringToAnsiSize(ptr) RtlUnicodeStringToAnsiSize
@ stdcall RtlxUnicodeStringToOemSize(ptr) RtlUnicodeStringToOemSize
@ stdcall TpAllocCleanupGroup(ptr)
@ stdcall TpAllocIoCompletion(ptr ptr ptr ptr ptr)
@ stdcall TpAllocPool(ptr ptr)
@ stdcall TpAllocTimer(ptr ptr ptr ptr)
@ stdcall TpAllocWait(ptr ptr ptr ptr)
@ stdcall TpAllocWork(ptr ptr ptr ptr)
@ stdcall TpCallbackIndependent(ptr)
@ stdcall TpCallbackLeaveCriticalSectionOnCompletion(ptr ptr)
@ stdcall TpCallbackMayRunLong(ptr)
@ stdcall TpCallbackReleaseMutexOnCompletion(ptr long)
@ stdcall TpCallbackReleaseSemaphoreOnCompletion(ptr long long)
@ stdcall TpCallbackSetEventOnCompletion(ptr long)
@ stdcall TpCallbackUnloadDllOnCompletion(ptr ptr)
@ stdcall TpCancelAsyncIoOperation(ptr)
@ stdcall TpDisablePoolCallbackChecks(ptr)
@ stdcall TpDisassociateCallback(ptr)
@ stdcall TpIsTimerSet(ptr)
@ stdcall TpPostWork(ptr)
@ stdcall TpQueryPoolStackInformation(ptr ptr)
@ stdcall TpReleaseCleanupGroup(ptr)
@ stdcall TpReleaseCleanupGroupMembers(ptr long ptr)
@ stdcall TpReleaseIoCompletion(ptr)
@ stdcall TpReleasePool(ptr)
@ stdcall TpReleaseTimer(ptr)
@ stdcall TpReleaseWait(ptr)
@ stdcall TpReleaseWork(ptr)
@ stdcall TpSetDefaultPoolMaxThreads(long)
@ stdcall TpSetDefaultPoolStackInformation(ptr)
@ stdcall TpSetPoolMaxThreads(ptr long)
@ stdcall TpSetPoolMaxThreadsSoftLimit(ptr long)
@ stdcall TpSetPoolMinThreads(ptr long)
@ stdcall TpSetPoolStackInformation(ptr ptr)
@ stdcall TpSetPoolWorkerThreadIdleTimeout(ptr int64)
@ stdcall TpSetTimer(ptr ptr long long)
@ stdcall TpSetTimerEx(ptr ptr long long)
@ stdcall TpSetWait(ptr long ptr)
@ stdcall TpSetWaitEx(ptr ptr ptr ptr)
@ stdcall TpSimpleTryPost(ptr ptr ptr)
@ stdcall TpStartAsyncIoOperation(ptr)
@ stdcall TpTimerOutstandingCallbackCount(ptr)
@ stdcall TpTrimPools()
@ stdcall TpWaitForIoCompletion(ptr long)
@ stdcall TpWaitForTimer(ptr long)
@ stdcall TpWaitForWait(ptr long)
@ stdcall TpWaitForWork(ptr long)
@ stdcall -ret64 VerSetConditionMask(int64 long long)
@ stdcall WinSqmEndSession(long)
@ stdcall WinSqmIncrementDWORD(long long long)
@ stdcall WinSqmIsOptedIn()
@ stdcall WinSqmSetDWORD(ptr long long)
@ stdcall WinSqmSetIfMaxDWORD(long long long)
@ stdcall WinSqmStartSession(ptr long long)
@ extern -arch=win32 Wow64Transition
@ stdcall -private ZwAcceptConnectPort(ptr long ptr long ptr ptr) NtAcceptConnectPort
@ stdcall -private ZwAccessCheck(ptr long long ptr ptr ptr ptr ptr) NtAccessCheck
@ stdcall -private ZwAccessCheckAndAuditAlarm(ptr long ptr ptr ptr long ptr long ptr ptr ptr) NtAccessCheckAndAuditAlarm
@ stdcall -private ZwAccessCheckByType(ptr ptr ptr long ptr long ptr ptr ptr ptr ptr) NtAccessCheckByType
@ stdcall -private ZwAccessCheckByTypeAndAuditAlarm(ptr long ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr) NtAccessCheckByTypeAndAuditAlarm
@ stdcall -private ZwAccessCheckByTypeResultList(ptr ptr ptr long ptr long ptr ptr ptr ptr ptr) NtAccessCheckByTypeResultList
@ stdcall -private ZwAccessCheckByTypeResultListAndAuditAlarm(ptr ptr ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr) NtAccessCheckByTypeResultListAndAuditAlarm
@ stdcall -private ZwAccessCheckByTypeResultListAndAuditAlarmByHandle(ptr ptr ptr ptr ptr ptr ptr long long long ptr long ptr long ptr ptr ptr) NtAccessCheckByTypeResultListAndAuditAlarmByHandle
@ stdcall -private ZwAcquireCrossVmMutant(ptr ptr) NtAcquireCrossVmMutant
@ stdcall -private ZwAcquireProcessActivityReference(ptr ptr long) NtAcquireProcessActivityReference
@ stdcall -private ZwAddAtom(ptr long ptr) NtAddAtom
@ stdcall -private ZwAddAtomEx(ptr long ptr long) NtAddAtomEx
@ stdcall -private ZwAddBootEntry(ptr ptr) NtAddBootEntry
@ stdcall -private ZwAddDriverEntry(ptr ptr) NtAddDriverEntry
@ stdcall -private ZwAdjustGroupsToken(long long ptr long ptr ptr) NtAdjustGroupsToken
@ stdcall -private ZwAdjustPrivilegesToken(long long ptr long ptr ptr) NtAdjustPrivilegesToken
@ stdcall -private ZwAdjustTokenClaimsAndDeviceGroups(ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr long ptr ptr ptr) NtAdjustTokenClaimsAndDeviceGroups
@ stdcall -private ZwAlertMultipleThreadByThreadId(ptr long ptr ptr) NtAlertMultipleThreadByThreadId
@ stdcall -private ZwAlertResumeThread(long ptr) NtAlertResumeThread
@ stdcall -private ZwAlertThread(long) NtAlertThread
@ stdcall -private ZwAlertThreadByThreadId(ptr) NtAlertThreadByThreadId
@ stdcall -private ZwAlertThreadByThreadIdEx(ptr ptr) NtAlertThreadByThreadIdEx
@ stdcall -private ZwAllocateLocallyUniqueId(ptr) NtAllocateLocallyUniqueId
@ stdcall -private ZwAllocateReserveObject(ptr ptr long) NtAllocateReserveObject
@ stdcall -private ZwAllocateUserPhysicalPages(long ptr ptr) NtAllocateUserPhysicalPages
@ stdcall -private ZwAllocateUserPhysicalPagesEx(long ptr ptr ptr long) NtAllocateUserPhysicalPagesEx
@ stdcall -private ZwAllocateUuids(ptr ptr ptr ptr) NtAllocateUuids
@ stdcall -private ZwAllocateVirtualMemory(long ptr long ptr long long) NtAllocateVirtualMemory
@ stdcall -private ZwAllocateVirtualMemoryEx(long ptr ptr long long ptr long) NtAllocateVirtualMemoryEx
@ stdcall -private ZwAlpcAcceptConnectPort(ptr ptr long ptr ptr ptr ptr ptr long) NtAlpcAcceptConnectPort
@ stdcall -private ZwAlpcCancelMessage(ptr long ptr) NtAlpcCancelMessage
@ stdcall -private ZwAlpcConnectPort(ptr ptr ptr ptr long ptr ptr ptr ptr ptr ptr) NtAlpcConnectPort
@ stdcall -private ZwAlpcConnectPortEx(ptr ptr ptr ptr long ptr ptr ptr ptr ptr ptr) NtAlpcConnectPortEx
@ stdcall -private ZwAlpcCreatePort(ptr ptr ptr) NtAlpcCreatePort
@ stdcall -private ZwAlpcCreatePortSection(ptr long ptr long ptr ptr) NtAlpcCreatePortSection
@ stdcall -private ZwAlpcCreateResourceReserve(ptr long long ptr) NtAlpcCreateResourceReserve
@ stdcall -private ZwAlpcCreateSectionView(ptr long ptr) NtAlpcCreateSectionView
@ stdcall -private ZwAlpcCreateSecurityContext(ptr long ptr) NtAlpcCreateSecurityContext
@ stdcall -private ZwAlpcDeletePortSection(ptr long ptr) NtAlpcDeletePortSection
@ stdcall -private ZwAlpcDeleteResourceReserve(ptr long ptr) NtAlpcDeleteResourceReserve
@ stdcall -private ZwAlpcDeleteSectionView(ptr long ptr) NtAlpcDeleteSectionView
@ stdcall -private ZwAlpcDeleteSecurityContext(ptr long ptr) NtAlpcDeleteSecurityContext
@ stdcall -private ZwAlpcDisconnectPort(ptr long) NtAlpcDisconnectPort
@ stdcall -private ZwAlpcImpersonateClientContainerOfPort(ptr ptr long) NtAlpcImpersonateClientContainerOfPort
@ stdcall -private ZwAlpcImpersonateClientOfPort(ptr ptr ptr) NtAlpcImpersonateClientOfPort
@ stdcall -private ZwAlpcOpenSenderProcess(ptr ptr ptr long long ptr) NtAlpcOpenSenderProcess
@ stdcall -private ZwAlpcOpenSenderThread(ptr ptr ptr long long ptr) NtAlpcOpenSenderThread
@ stdcall -private ZwAlpcQueryInformation(ptr long ptr long ptr) NtAlpcQueryInformation
@ stdcall -private ZwAlpcQueryInformationMessage(ptr ptr long ptr long ptr) NtAlpcQueryInformationMessage
@ stdcall -private ZwAlpcRevokeSecurityContext(ptr long ptr) NtAlpcRevokeSecurityContext
@ stdcall -private ZwAlpcSendWaitReceivePort(ptr long ptr ptr ptr ptr ptr ptr) NtAlpcSendWaitReceivePort
@ stdcall -private ZwAlpcSetInformation(ptr long ptr long) NtAlpcSetInformation
@ stdcall -private ZwApphelpCacheControl(long ptr) NtApphelpCacheControl
@ stdcall -private ZwAreMappedFilesTheSame(ptr ptr) NtAreMappedFilesTheSame
@ stdcall -private ZwAssignProcessToJobObject(long long) NtAssignProcessToJobObject
@ stdcall -private ZwAssociateWaitCompletionPacket(long long long ptr ptr long long ptr) NtAssociateWaitCompletionPacket
@ stdcall -private ZwCallEnclave(ptr ptr long ptr) NtCallEnclave
@ stdcall -private ZwCallbackReturn(ptr long long) NtCallbackReturn
@ stdcall -private ZwCancelIoFile(long ptr) NtCancelIoFile
@ stdcall -private ZwCancelIoFileEx(long ptr ptr) NtCancelIoFileEx
@ stdcall -private ZwCancelSynchronousIoFile(long ptr ptr) NtCancelSynchronousIoFile
@ stdcall -private ZwCancelTimer(long ptr) NtCancelTimer
@ stdcall -private ZwCancelTimer2(long ptr) NtCancelTimer2
@ stdcall -private ZwCancelWaitCompletionPacket(long long) NtCancelWaitCompletionPacket
@ stdcall -private ZwChangeProcessState(ptr ptr long ptr long long) NtChangeProcessState
@ stdcall -private ZwChangeThreadState(ptr ptr long ptr long long) NtChangeThreadState
@ stdcall -private ZwClearEvent(long) NtClearEvent
@ stdcall -private ZwClose(long) NtClose
@ stdcall -private ZwCloseObjectAuditAlarm(ptr long long) NtCloseObjectAuditAlarm
@ stdcall -private ZwCommitComplete(ptr ptr) NtCommitComplete
@ stdcall -private ZwCommitEnlistment(ptr ptr) NtCommitEnlistment
@ stdcall -private ZwCommitRegistryTransaction(ptr long) NtCommitRegistryTransaction
@ stdcall -private ZwCommitTransaction(long long) NtCommitTransaction
@ stdcall -private ZwCompactKeys(long ptr) NtCompactKeys
@ stdcall -private ZwCompareObjects(ptr ptr) NtCompareObjects
@ stdcall -private ZwCompareSigningLevels(long long) NtCompareSigningLevels
@ stdcall -private ZwCompareTokens(ptr ptr ptr) NtCompareTokens
@ stdcall -private ZwCompleteConnectPort(ptr) NtCompleteConnectPort
@ stdcall -private ZwCompressKey(ptr) NtCompressKey
@ stdcall -private ZwConnectPort(ptr ptr ptr ptr ptr ptr ptr ptr) NtConnectPort
@ stdcall -private ZwContinue(ptr long) NtContinue
@ stdcall -private ZwContinueEx(ptr ptr) NtContinueEx
@ stdcall -private ZwConvertBetweenAuxiliaryCounterAndPerformanceCounter(long ptr ptr ptr) NtConvertBetweenAuxiliaryCounterAndPerformanceCounter
@ stdcall -private ZwCopyFileChunk(ptr ptr ptr ptr long ptr ptr ptr ptr long) NtCopyFileChunk
@ stdcall -private ZwCreateCpuPartition(ptr long ptr long long) NtCreateCpuPartition
@ stdcall -private ZwCreateCrossVmEvent(ptr long ptr long ptr ptr) NtCreateCrossVmEvent
@ stdcall -private ZwCreateCrossVmMutant(ptr long ptr long ptr ptr) NtCreateCrossVmMutant
@ stdcall -private ZwCreateDebugObject(ptr long ptr long) NtCreateDebugObject
@ stdcall -private ZwCreateDirectoryObject(ptr long ptr) NtCreateDirectoryObject
@ stdcall -private ZwCreateDirectoryObjectEx(ptr long ptr long long) NtCreateDirectoryObjectEx
@ stdcall -private ZwCreateEnclave(ptr ptr long long long long ptr long ptr) NtCreateEnclave
@ stdcall -private ZwCreateEnlistment(ptr long ptr ptr ptr long long ptr) NtCreateEnlistment
@ stdcall -private ZwCreateEvent(ptr long ptr long long) NtCreateEvent
@ stdcall -private ZwCreateEventPair(ptr long ptr) NtCreateEventPair
@ stdcall -private ZwCreateFile(ptr long ptr ptr ptr long long long long ptr long) NtCreateFile
@ stdcall -private ZwCreateIRTimer(ptr ptr long) NtCreateIRTimer
@ stdcall -private ZwCreateIoCompletion(ptr long ptr long) NtCreateIoCompletion
@ stdcall -private ZwCreateIoRing(ptr long ptr long ptr) NtCreateIoRing
@ stdcall -private ZwCreateJobObject(ptr long ptr) NtCreateJobObject
@ stdcall -private ZwCreateJobSet(long ptr long) NtCreateJobSet
@ stdcall -private ZwCreateKey(ptr long ptr long ptr long ptr) NtCreateKey
@ stdcall -private ZwCreateKeyTransacted(ptr long ptr long ptr long long ptr) NtCreateKeyTransacted
@ stdcall -private ZwCreateKeyedEvent(ptr long ptr long) NtCreateKeyedEvent
@ stdcall -private ZwCreateLowBoxToken(ptr long long ptr ptr long ptr long ptr) NtCreateLowBoxToken
@ stdcall -private ZwCreateMailslotFile(ptr long ptr ptr long long long ptr) NtCreateMailslotFile
@ stdcall -private ZwCreateMutant(ptr long ptr long) NtCreateMutant
@ stdcall -private ZwCreateNamedPipeFile(ptr long ptr ptr long long long long long long long long long ptr) NtCreateNamedPipeFile
@ stdcall -private ZwCreatePagingFile(ptr ptr ptr ptr) NtCreatePagingFile
@ stdcall -private ZwCreatePartition(ptr ptr long ptr) NtCreatePartition
@ stdcall -private ZwCreatePort(ptr ptr long long ptr) NtCreatePort
@ stdcall -private ZwCreatePrivateNamespace(ptr long ptr ptr) NtCreatePrivateNamespace
@ stdcall -private ZwCreateProcess(ptr long ptr ptr long ptr ptr ptr) NtCreateProcess
@ stdcall -private ZwCreateProcessEx(ptr long ptr long long long long long long) NtCreateProcessEx
@ stdcall -private ZwCreateProcessStateChange(ptr long ptr ptr long) NtCreateProcessStateChange
@ stdcall -private ZwCreateProfile(ptr ptr ptr long long ptr long long long) NtCreateProfile
@ stdcall -private ZwCreateProfileEx(ptr ptr ptr long long ptr long long long ptr) NtCreateProfileEx
@ stdcall -private ZwCreateRegistryTransaction(ptr long ptr long) NtCreateRegistryTransaction
@ stdcall -private ZwCreateResourceManager(ptr long ptr ptr ptr long ptr) NtCreateResourceManager
@ stdcall -private ZwCreateSection(ptr long ptr ptr long long long) NtCreateSection
@ stdcall -private ZwCreateSectionEx(ptr long ptr ptr long long long ptr long) NtCreateSectionEx
@ stdcall -private ZwCreateSemaphore(ptr long ptr long long) NtCreateSemaphore
@ stdcall -private ZwCreateSymbolicLinkObject(ptr long ptr ptr) NtCreateSymbolicLinkObject
@ stdcall -private ZwCreateThread(ptr long ptr long ptr ptr ptr long) NtCreateThread
@ stdcall -private ZwCreateThreadEx(ptr long ptr long ptr ptr long long long long ptr) NtCreateThreadEx
@ stdcall -private ZwCreateThreadStateChange(ptr long ptr ptr long) NtCreateThreadStateChange
@ stdcall -private ZwCreateTimer(ptr long ptr long) NtCreateTimer
@ stdcall -private ZwCreateTimer2(ptr ptr ptr long long) NtCreateTimer2
@ stdcall -private ZwCreateToken(ptr long ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr) NtCreateToken
@ stdcall -private ZwCreateTokenEx(ptr long ptr long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr) NtCreateTokenEx
@ stdcall -private ZwCreateTransaction(ptr long ptr ptr long long long long ptr ptr) NtCreateTransaction
@ stdcall -private ZwCreateTransactionManager(ptr long ptr ptr long long) NtCreateTransactionManager
@ stdcall -private ZwCreateUserProcess(ptr ptr long long ptr ptr long long ptr ptr ptr) NtCreateUserProcess
@ stdcall -private ZwCreateWaitCompletionPacket(ptr long ptr) NtCreateWaitCompletionPacket
@ stdcall -private ZwCreateWaitablePort(ptr ptr long long long) NtCreateWaitablePort
@ stdcall -private ZwCreateWnfStateName(ptr long long long ptr long ptr) NtCreateWnfStateName
@ stdcall -private ZwCreateWorkerFactory(ptr long ptr ptr ptr ptr ptr long long long) NtCreateWorkerFactory
@ stdcall -private ZwDebugActiveProcess(long long) NtDebugActiveProcess
@ stdcall -private ZwDebugContinue(long ptr long) NtDebugContinue
@ stdcall -private ZwDelayExecution(long ptr) NtDelayExecution
@ stdcall -private ZwDeleteAtom(long) NtDeleteAtom
@ stdcall -private ZwDeleteBootEntry(long) NtDeleteBootEntry
@ stdcall -private ZwDeleteDriverEntry(long) NtDeleteDriverEntry
@ stdcall -private ZwDeleteFile(ptr) NtDeleteFile
@ stdcall -private ZwDeleteKey(long) NtDeleteKey
@ stdcall -private ZwDeleteObjectAuditAlarm(ptr ptr long) NtDeleteObjectAuditAlarm
@ stdcall -private ZwDeletePrivateNamespace(ptr) NtDeletePrivateNamespace
@ stdcall -private ZwDeleteValueKey(long ptr) NtDeleteValueKey
@ stdcall -private ZwDeleteWnfStateData(ptr ptr) NtDeleteWnfStateData
@ stdcall -private ZwDeleteWnfStateName(ptr) NtDeleteWnfStateName
@ stdcall -private ZwDeviceIoControlFile(long long ptr ptr ptr long ptr long ptr long) NtDeviceIoControlFile
@ stdcall -private ZwDirectGraphicsCall(long long ptr long ptr) NtDirectGraphicsCall
@ stdcall -private ZwDisableLastKnownGood() NtDisableLastKnownGood
@ stdcall -private ZwDisplayString(ptr) NtDisplayString
@ stdcall -private ZwDrawText(ptr) NtDrawText
@ stdcall -private ZwDuplicateObject(long long long ptr long long long) NtDuplicateObject
@ stdcall -private ZwDuplicateToken(long long ptr long long ptr) NtDuplicateToken
@ stdcall -private ZwEnableLastKnownGood() NtEnableLastKnownGood
@ stdcall -private ZwEnumerateBootEntries(ptr ptr) NtEnumerateBootEntries
@ stdcall -private ZwEnumerateDriverEntries(ptr ptr) NtEnumerateDriverEntries
@ stdcall -private ZwEnumerateKey(long long long ptr long ptr) NtEnumerateKey
@ stdcall -private ZwEnumerateSystemEnvironmentValuesEx(long ptr ptr) NtEnumerateSystemEnvironmentValuesEx
@ stdcall -private ZwEnumerateTransactionObject(ptr long ptr long ptr) NtEnumerateTransactionObject
@ stdcall -private ZwEnumerateValueKey(long long long ptr long ptr) NtEnumerateValueKey
@ stdcall -private ZwExtendSection(long ptr) NtExtendSection
@ stdcall -private ZwFilterBootOption(long long long ptr long) NtFilterBootOption
@ stdcall -private ZwFilterToken(long long ptr ptr ptr ptr) NtFilterToken
@ stdcall -private ZwFilterTokenEx(ptr long ptr ptr ptr long ptr long ptr long ptr long ptr ptr) NtFilterTokenEx
@ stdcall -private ZwFindAtom(ptr long ptr) NtFindAtom
@ stdcall -private ZwFlushBuffersFile(long ptr) NtFlushBuffersFile
@ stdcall -private ZwFlushBuffersFileEx(long long ptr long ptr) NtFlushBuffersFileEx
@ stdcall -private ZwFlushInstallUILanguage(long long) NtFlushInstallUILanguage
@ stdcall -private ZwFlushInstructionCache(long ptr long) NtFlushInstructionCache
@ stdcall -private ZwFlushKey(long) NtFlushKey
@ stdcall -private ZwFlushProcessWriteBuffers() NtFlushProcessWriteBuffers
@ stdcall -private ZwFlushVirtualMemory(long ptr ptr ptr) NtFlushVirtualMemory
@ stdcall -private ZwFlushWriteBuffer() NtFlushWriteBuffer
@ stdcall -private ZwFreeUserPhysicalPages(long ptr ptr) NtFreeUserPhysicalPages
@ stdcall -private ZwFreeVirtualMemory(long ptr ptr long) NtFreeVirtualMemory
@ stdcall -private ZwFreezeRegistry(long) NtFreezeRegistry
@ stdcall -private ZwFreezeTransactions(ptr ptr) NtFreezeTransactions
@ stdcall -private ZwFsControlFile(long long ptr ptr ptr long ptr long ptr long) NtFsControlFile
@ stdcall -private ZwGetCachedSigningLevel(ptr ptr ptr ptr ptr ptr) NtGetCachedSigningLevel
@ stdcall -private ZwGetCompleteWnfStateSubscription(ptr ptr long long ptr long) NtGetCompleteWnfStateSubscription
@ stdcall -private -norelay ZwGetContextThread(long ptr) NtGetContextThread
@ stdcall -private ZwGetCurrentProcessorNumber() NtGetCurrentProcessorNumber
@ stdcall -private ZwGetCurrentProcessorNumberEx(ptr) NtGetCurrentProcessorNumberEx
@ stdcall -private ZwGetDevicePowerState(ptr ptr) NtGetDevicePowerState
@ stdcall -private ZwGetMUIRegistryInfo(long ptr ptr) NtGetMUIRegistryInfo
@ stdcall -private ZwGetNextProcess(ptr long long long ptr) NtGetNextProcess
@ stdcall -private ZwGetNextThread(ptr ptr long long long ptr) NtGetNextThread
@ stdcall -private ZwGetNlsSectionPtr(long long long ptr ptr) NtGetNlsSectionPtr
@ stdcall -private ZwGetNotificationResourceManager(ptr ptr long ptr ptr long ptr) NtGetNotificationResourceManager
# @ stub ZwGetPlugPlayEvent
@ stdcall -private ZwGetWriteWatch(long long ptr long ptr ptr ptr) NtGetWriteWatch
@ stdcall -private ZwImpersonateAnonymousToken(long) NtImpersonateAnonymousToken
@ stdcall -private ZwImpersonateClientOfPort(long ptr) NtImpersonateClientOfPort
@ stdcall -private ZwImpersonateThread(ptr ptr ptr) NtImpersonateThread
@ stdcall -private ZwInitializeEnclave(ptr ptr ptr long ptr) NtInitializeEnclave
@ stdcall -private ZwInitializeNlsFiles(ptr ptr ptr) NtInitializeNlsFiles
@ stdcall -private ZwInitializeRegistry(long) NtInitializeRegistry
@ stdcall -private ZwInitiatePowerAction(long long long long) NtInitiatePowerAction
@ stdcall -private ZwIsProcessInJob(long long) NtIsProcessInJob
@ stdcall -private ZwIsSystemResumeAutomatic() NtIsSystemResumeAutomatic
@ stdcall -private ZwIsUILanguageComitted() NtIsUILanguageComitted
@ stdcall -private ZwListenPort(ptr ptr) NtListenPort
@ stdcall -private ZwLoadDriver(ptr) NtLoadDriver
@ stdcall -private ZwLoadEnclaveData(ptr ptr ptr long long ptr long ptr ptr) NtLoadEnclaveData
@ stdcall -private ZwLoadKey2(ptr ptr long) NtLoadKey2
@ stdcall -private ZwLoadKey(ptr ptr) NtLoadKey
@ stdcall -private ZwLoadKey3(ptr ptr long ptr long long ptr ptr) NtLoadKey3
@ stdcall -private ZwLoadKeyEx(ptr ptr long long long long ptr ptr) NtLoadKeyEx
@ stdcall -private ZwLockFile(long long ptr ptr ptr ptr ptr long long long) NtLockFile
@ stdcall -private ZwLockProductActivationKeys(ptr ptr) NtLockProductActivationKeys
@ stdcall -private ZwLockRegistryKey(ptr) NtLockRegistryKey
@ stdcall -private ZwLockVirtualMemory(long ptr ptr long) NtLockVirtualMemory
@ stdcall -private ZwMakePermanentObject(long) NtMakePermanentObject
@ stdcall -private ZwMakeTemporaryObject(long) NtMakeTemporaryObject
@ stdcall -private ZwManageHotPatch(long ptr long ptr) NtManageHotPatch
@ stdcall -private ZwManagePartition(ptr ptr long ptr long) NtManagePartition
@ stdcall -private ZwManageWobTicket(long ptr long ptr) NtManageWobTicket
@ stdcall -private ZwMapCMFModule(long long ptr ptr ptr ptr) NtMapCMFModule
@ stdcall -private ZwMapUserPhysicalPages(ptr long ptr) NtMapUserPhysicalPages
@ stdcall -private ZwMapUserPhysicalPagesScatter(ptr long ptr) NtMapUserPhysicalPagesScatter
@ stdcall -private ZwMapViewOfSection(long long ptr long long ptr ptr long long long) NtMapViewOfSection
@ stdcall -private ZwMapViewOfSectionEx(long long ptr ptr ptr long long ptr long) NtMapViewOfSectionEx
@ stdcall -private ZwModifyBootEntry(ptr) NtModifyBootEntry
@ stdcall -private ZwModifyDriverEntry(ptr) NtModifyDriverEntry
@ stdcall -private ZwNotifyChangeDirectoryFile(long long ptr ptr ptr ptr long long long) NtNotifyChangeDirectoryFile
@ stdcall -private ZwNotifyChangeDirectoryFileEx(ptr ptr ptr ptr ptr ptr long long long long) NtNotifyChangeDirectoryFileEx
@ stdcall -private ZwNotifyChangeKey(long long ptr ptr ptr long long ptr long long) NtNotifyChangeKey
@ stdcall -private ZwNotifyChangeMultipleKeys(long long ptr long ptr ptr ptr long long ptr long long) NtNotifyChangeMultipleKeys
@ stdcall -private ZwNotifyChangeSession(ptr long ptr long long ptr long long) NtNotifyChangeSession
@ stdcall -private ZwOpenCpuPartition(ptr long ptr) NtOpenCpuPartition
@ stdcall -private ZwOpenDirectoryObject(ptr long ptr) NtOpenDirectoryObject
@ stdcall -private ZwOpenEnlistment(ptr long ptr ptr ptr) NtOpenEnlistment
@ stdcall -private ZwOpenEvent(ptr long ptr) NtOpenEvent
@ stdcall -private ZwOpenEventPair(ptr long ptr) NtOpenEventPair
@ stdcall -private ZwOpenFile(ptr long ptr ptr long long) NtOpenFile
@ stdcall -private ZwOpenIoCompletion(ptr long ptr) NtOpenIoCompletion
@ stdcall -private ZwOpenJobObject(ptr long ptr) NtOpenJobObject
@ stdcall -private ZwOpenKey(ptr long ptr) NtOpenKey
@ stdcall -private ZwOpenKeyEx(ptr long ptr long) NtOpenKeyEx
@ stdcall -private ZwOpenKeyTransacted(ptr long ptr long) NtOpenKeyTransacted
@ stdcall -private ZwOpenKeyTransactedEx(ptr long ptr long long) NtOpenKeyTransactedEx
@ stdcall -private ZwOpenKeyedEvent(ptr long ptr) NtOpenKeyedEvent
@ stdcall -private ZwOpenMutant(ptr long ptr) NtOpenMutant
@ stdcall -private ZwOpenObjectAuditAlarm(ptr ptr ptr ptr ptr ptr long long ptr long long ptr) NtOpenObjectAuditAlarm
@ stdcall -private ZwOpenPartition(ptr long ptr) NtOpenPartition
@ stdcall -private ZwOpenPrivateNamespace(ptr long ptr ptr) NtOpenPrivateNamespace
@ stdcall -private ZwOpenProcess(ptr long ptr ptr) NtOpenProcess
@ stdcall -private ZwOpenProcessToken(long long ptr) NtOpenProcessToken
@ stdcall -private ZwOpenProcessTokenEx(long long long ptr) NtOpenProcessTokenEx
@ stdcall -private ZwOpenRegistryTransaction(ptr long ptr) NtOpenRegistryTransaction
@ stdcall -private ZwOpenResourceManager(ptr long ptr ptr ptr) NtOpenResourceManager
@ stdcall -private ZwOpenSection(ptr long ptr) NtOpenSection
@ stdcall -private ZwOpenSemaphore(ptr long ptr) NtOpenSemaphore
@ stdcall -private ZwOpenSession(ptr long ptr) NtOpenSession
@ stdcall -private ZwOpenSymbolicLinkObject (ptr long ptr) NtOpenSymbolicLinkObject
@ stdcall -private ZwOpenThread(ptr long ptr ptr) NtOpenThread
@ stdcall -private ZwOpenThreadToken(long long long ptr) NtOpenThreadToken
@ stdcall -private ZwOpenThreadTokenEx(long long long long ptr) NtOpenThreadTokenEx
@ stdcall -private ZwOpenTimer(ptr long ptr) NtOpenTimer
@ stdcall -private ZwOpenTransaction(ptr long ptr ptr ptr) NtOpenTransaction
@ stdcall -private ZwOpenTransactionManager(ptr long ptr ptr ptr long) NtOpenTransactionManager
@ stdcall -private ZwPlugPlayControl(long ptr long) NtPlugPlayControl
@ stdcall -private ZwPowerInformation(long ptr long ptr long) NtPowerInformation
@ stdcall -private ZwPrePrepareComplete(ptr ptr) NtPrePrepareComplete
@ stdcall -private ZwPrePrepareEnlistment(ptr ptr) NtPrePrepareEnlistment
@ stdcall -private ZwPrepareComplete(ptr ptr) NtPrepareComplete
@ stdcall -private ZwPrepareEnlistment(ptr ptr) NtPrepareEnlistment
@ stdcall -private ZwPrivilegeCheck(ptr ptr ptr) NtPrivilegeCheck
@ stdcall -private ZwPrivilegeObjectAuditAlarm(ptr ptr ptr long ptr long) NtPrivilegeObjectAuditAlarm
@ stdcall -private ZwPrivilegedServiceAuditAlarm(ptr ptr ptr ptr long) NtPrivilegedServiceAuditAlarm
@ stdcall -private ZwPropagationComplete(ptr long long ptr) NtPropagationComplete
@ stdcall -private ZwPropagationFailed(ptr long long) NtPropagationFailed
@ stdcall -private ZwProtectVirtualMemory(long ptr ptr long ptr) NtProtectVirtualMemory
@ stdcall -private ZwPssCaptureVaSpaceBulk(ptr ptr ptr long ptr) NtPssCaptureVaSpaceBulk
@ stdcall -private ZwPulseEvent(long ptr) NtPulseEvent
@ stdcall -private ZwQueryAttributesFile(ptr ptr) NtQueryAttributesFile
@ stdcall -private ZwQueryAuxiliaryCounterFrequency(ptr) NtQueryAuxiliaryCounterFrequency
@ stdcall -private ZwQueryBootEntryOrder(ptr ptr) NtQueryBootEntryOrder
@ stdcall -private ZwQueryBootOptions(ptr ptr) NtQueryBootOptions
@ stdcall -private ZwQueryDebugFilterState(long long) NtQueryDebugFilterState
@ stdcall -private ZwQueryDefaultLocale(long ptr) NtQueryDefaultLocale
@ stdcall -private ZwQueryDefaultUILanguage(ptr) NtQueryDefaultUILanguage
@ stdcall -private ZwQueryDirectoryFile(long long ptr ptr ptr ptr long long long ptr long) NtQueryDirectoryFile
@ stdcall -private ZwQueryDirectoryFileEx(long long ptr ptr ptr ptr long long long ptr) NtQueryDirectoryFileEx
@ stdcall -private ZwQueryDirectoryObject(long ptr long long long ptr ptr) NtQueryDirectoryObject
@ stdcall -private ZwQueryDriverEntryOrder(ptr ptr) NtQueryDriverEntryOrder
@ stdcall -private ZwQueryEaFile(long ptr ptr long long ptr long ptr long) NtQueryEaFile
@ stdcall -private ZwQueryEvent(long long ptr long ptr) NtQueryEvent
@ stdcall -private ZwQueryFullAttributesFile(ptr ptr) NtQueryFullAttributesFile
@ stdcall -private ZwQueryInformationAtom(long long ptr long ptr) NtQueryInformationAtom
@ stdcall -private ZwQueryInformationByName(ptr ptr ptr long long) NtQueryInformationByName
@ stdcall -private ZwQueryInformationCpuPartition(ptr long ptr long ptr) NtQueryInformationCpuPartition
@ stdcall -private ZwQueryInformationEnlistment(ptr long ptr long ptr) NtQueryInformationEnlistment
@ stdcall -private ZwQueryInformationFile(long ptr ptr long long) NtQueryInformationFile
@ stdcall -private ZwQueryInformationJobObject(long long ptr long ptr) NtQueryInformationJobObject
@ stdcall -private ZwQueryInformationPort(ptr long ptr long ptr) NtQueryInformationPort
@ stdcall -private ZwQueryInformationProcess(long long ptr long ptr) NtQueryInformationProcess
@ stdcall -private ZwQueryInformationResourceManager(ptr long ptr long ptr) NtQueryInformationResourceManager
@ stdcall -private ZwQueryInformationThread(long long ptr long ptr) NtQueryInformationThread
@ stdcall -private ZwQueryInformationToken(long long ptr long ptr) NtQueryInformationToken
@ stdcall -private ZwQueryInformationTransaction(ptr long ptr long ptr) NtQueryInformationTransaction
@ stdcall -private ZwQueryInformationTransactionManager(ptr long ptr long ptr) NtQueryInformationTransactionManager
@ stdcall -private ZwQueryInformationWorkerFactory(ptr long ptr long ptr) NtQueryInformationWorkerFactory
@ stdcall -private ZwQueryInstallUILanguage(ptr) NtQueryInstallUILanguage
@ stdcall -private ZwQueryIntervalProfile(long ptr) NtQueryIntervalProfile
@ stdcall -private ZwQueryIoCompletion(long long ptr long ptr) NtQueryIoCompletion
@ stdcall -private ZwQueryIoRingCapabilities(long ptr) NtQueryIoRingCapabilities
@ stdcall -private ZwQueryKey(long long ptr long ptr) NtQueryKey
@ stdcall -private ZwQueryLicenseValue(ptr ptr ptr long ptr) NtQueryLicenseValue
@ stdcall -private ZwQueryMultipleValueKey(long ptr long ptr ptr ptr) NtQueryMultipleValueKey
@ stdcall -private ZwQueryMutant(long long ptr long ptr) NtQueryMutant
@ stdcall -private ZwQueryObject(long long ptr long ptr) NtQueryObject
@ stdcall -private ZwQueryOpenSubKeys(ptr ptr) NtQueryOpenSubKeys
@ stdcall -private ZwQueryOpenSubKeysEx(ptr long ptr ptr) NtQueryOpenSubKeysEx
@ stdcall -private ZwQueryPerformanceCounter(ptr ptr) NtQueryPerformanceCounter
@ stdcall -private ZwQueryPortInformationProcess() NtQueryPortInformationProcess
@ stdcall -private ZwQueryQuotaInformationFile(ptr ptr ptr long long ptr long ptr long) NtQueryQuotaInformationFile
@ stdcall -private ZwQuerySection(long long ptr long ptr) NtQuerySection
@ stdcall -private ZwQuerySecurityAttributesToken(ptr ptr long ptr long ptr) NtQuerySecurityAttributesToken
@ stdcall -private ZwQuerySecurityObject(long long ptr long ptr) NtQuerySecurityObject
@ stdcall -private ZwQuerySecurityPolicy(ptr ptr ptr long ptr ptr) NtQuerySecurityPolicy
@ stdcall -private ZwQuerySemaphore(long long ptr long ptr) NtQuerySemaphore
@ stdcall -private ZwQuerySymbolicLinkObject(long ptr ptr) NtQuerySymbolicLinkObject
@ stdcall -private ZwQuerySystemEnvironmentValue(ptr ptr long ptr) NtQuerySystemEnvironmentValue
@ stdcall -private ZwQuerySystemEnvironmentValueEx(ptr ptr ptr ptr ptr) NtQuerySystemEnvironmentValueEx
@ stdcall -private ZwQuerySystemInformation(long ptr long ptr) NtQuerySystemInformation
@ stdcall -private ZwQuerySystemInformationEx(long ptr long ptr long ptr) NtQuerySystemInformationEx
@ stdcall -private ZwQuerySystemTime(ptr) NtQuerySystemTime
@ stdcall -private ZwQueryTimer(ptr long ptr long ptr) NtQueryTimer
@ stdcall -private ZwQueryTimerResolution(ptr ptr ptr) NtQueryTimerResolution
@ stdcall -private ZwQueryValueKey(long ptr long ptr long ptr) NtQueryValueKey
@ stdcall -private ZwQueryVirtualMemory(long ptr long ptr long ptr) NtQueryVirtualMemory
@ stdcall -private ZwQueryVolumeInformationFile(long ptr ptr long long) NtQueryVolumeInformationFile
@ stdcall -private ZwQueryWnfStateData(ptr ptr ptr ptr ptr ptr) NtQueryWnfStateData
@ stdcall -private ZwQueryWnfStateNameInformation(ptr long ptr ptr long) NtQueryWnfStateNameInformation
@ stdcall -private ZwQueueApcThread(long ptr long long long) NtQueueApcThread
@ stdcall -private ZwQueueApcThreadEx(long long ptr long long long) NtQueueApcThreadEx
@ stdcall -private ZwQueueApcThreadEx2(long long long ptr long long long) NtQueueApcThreadEx2
@ stdcall -private ZwRaiseException(ptr ptr long) NtRaiseException
@ stdcall -private ZwRaiseHardError(long long long ptr long ptr) NtRaiseHardError
@ stdcall -private ZwReadFile(long long ptr ptr ptr ptr long ptr ptr) NtReadFile
@ stdcall -private ZwReadFileScatter(long long ptr ptr ptr ptr long ptr ptr) NtReadFileScatter
@ stdcall -private ZwReadOnlyEnlistment(ptr ptr) NtReadOnlyEnlistment
@ stdcall -private ZwReadRequestData(long ptr long ptr long ptr) NtReadRequestData
@ stdcall -private ZwReadVirtualMemory(long ptr ptr long ptr) NtReadVirtualMemory
@ stdcall -private ZwReadVirtualMemoryEx(long ptr ptr long ptr long) NtReadVirtualMemoryEx
@ stdcall -private ZwRecoverEnlistment(ptr ptr) NtRecoverEnlistment
@ stdcall -private ZwRecoverResourceManager(ptr) NtRecoverResourceManager
@ stdcall -private ZwRecoverTransactionManager(ptr) NtRecoverTransactionManager
@ stdcall -private ZwRegisterProtocolAddressInformation(ptr ptr long ptr long) NtRegisterProtocolAddressInformation
@ stdcall -private ZwRegisterThreadTerminatePort(ptr) NtRegisterThreadTerminatePort
@ stdcall -private ZwReleaseKeyedEvent(long ptr long ptr) NtReleaseKeyedEvent
@ stdcall -private ZwReleaseMutant(long ptr) NtReleaseMutant
@ stdcall -private ZwReleaseSemaphore(long long ptr) NtReleaseSemaphore
@ stdcall -private ZwReleaseWorkerFactoryWorker(ptr) NtReleaseWorkerFactoryWorker
@ stdcall -private ZwRemoveIoCompletion(ptr ptr ptr ptr ptr) NtRemoveIoCompletion
@ stdcall -private ZwRemoveIoCompletionEx(ptr ptr long ptr ptr long) NtRemoveIoCompletionEx
@ stdcall -private ZwRemoveProcessDebug(long long) NtRemoveProcessDebug
@ stdcall -private ZwRenameKey(long ptr) NtRenameKey
@ stdcall -private ZwRenameTransactionManager(ptr ptr) NtRenameTransactionManager
@ stdcall -private ZwReplaceKey(ptr long ptr) NtReplaceKey
@ stdcall -private ZwReplacePartitionUnit(ptr ptr long) NtReplacePartitionUnit
@ stdcall -private ZwReplyPort(long ptr) NtReplyPort
@ stdcall -private ZwReplyWaitReceivePort(ptr ptr ptr ptr) NtReplyWaitReceivePort
@ stdcall -private ZwReplyWaitReceivePortEx(long ptr ptr ptr ptr) NtReplyWaitReceivePortEx
@ stdcall -private ZwReplyWaitReplyPort(ptr ptr) NtReplyWaitReplyPort
@ stdcall -private ZwRequestPort(ptr ptr) NtRequestPort
@ stdcall -private ZwRequestWaitReplyPort(ptr ptr ptr) NtRequestWaitReplyPort
@ stdcall -private ZwResetEvent(long ptr) NtResetEvent
@ stdcall -private ZwResetWriteWatch(long ptr long) NtResetWriteWatch
@ stdcall -private ZwRestoreKey(long long long) NtRestoreKey
@ stdcall -private ZwResumeProcess(long) NtResumeProcess
@ stdcall -private ZwResumeThread(long ptr) NtResumeThread
@ stdcall -private ZwRevertContainerImpersonation() NtRevertContainerImpersonation
@ stdcall -private ZwRollbackComplete(ptr ptr) NtRollbackComplete
@ stdcall -private ZwRollbackEnlistment(ptr ptr) NtRollbackEnlistment
@ stdcall -private ZwRollbackRegistryTransaction(ptr long) NtRollbackRegistryTransaction
@ stdcall -private ZwRollbackTransaction(long long) NtRollbackTransaction
@ stdcall -private ZwRollforwardTransactionManager(ptr ptr) NtRollforwardTransactionManager
@ stdcall -private ZwSaveKey(long long) NtSaveKey
@ stdcall -private ZwSaveKeyEx(ptr ptr long) NtSaveKeyEx
@ stdcall -private ZwSaveMergedKeys(ptr ptr ptr) NtSaveMergedKeys
@ stdcall -private ZwSecureConnectPort(ptr ptr ptr ptr ptr ptr ptr ptr ptr) NtSecureConnectPort
@ stdcall -private ZwSerializeBoot() NtSerializeBoot
@ stdcall -private ZwSetBootEntryOrder(ptr long) NtSetBootEntryOrder
@ stdcall -private ZwSetBootOptions(ptr long) NtSetBootOptions
@ stdcall -private ZwSetCachedSigningLevel(long long ptr long ptr) NtSetCachedSigningLevel
@ stdcall -private ZwSetCachedSigningLevel2(long long ptr long ptr ptr) NtSetCachedSigningLevel2
@ stdcall -private ZwSetContextThread(long ptr) NtSetContextThread
@ stdcall -private ZwSetDebugFilterState(long long long) NtSetDebugFilterState
@ stdcall -private ZwSetDefaultHardErrorPort(ptr) NtSetDefaultHardErrorPort
@ stdcall -private ZwSetDefaultLocale(long long) NtSetDefaultLocale
@ stdcall -private ZwSetDefaultUILanguage(long) NtSetDefaultUILanguage
@ stdcall -private ZwSetDriverEntryOrder(ptr long) NtSetDriverEntryOrder
@ stdcall -private ZwSetEaFile(long ptr ptr long) NtSetEaFile
@ stdcall -private ZwSetEvent(long ptr) NtSetEvent
@ stdcall -private ZwSetEventBoostPriority(long) NtSetEventBoostPriority
@ stdcall -private ZwSetEventEx(ptr ptr long) NtSetEventEx
@ stdcall -private ZwSetHighEventPair(ptr) NtSetHighEventPair
@ stdcall -private ZwSetHighWaitLowEventPair(ptr) NtSetHighWaitLowEventPair
@ stdcall -private ZwSetIRTimer(ptr ptr) NtSetIRTimer
@ stdcall -private ZwSetInformationCpuPartition(ptr long ptr long ptr long long) NtSetInformationCpuPartition
@ stdcall -private ZwSetInformationDebugObject(long long ptr long ptr) NtSetInformationDebugObject
@ stdcall -private ZwSetInformationEnlistment(ptr long ptr long) NtSetInformationEnlistment
@ stdcall -private ZwSetInformationFile(long ptr ptr long long) NtSetInformationFile
@ stdcall -private ZwSetInformationIoRing(ptr long long ptr) NtSetInformationIoRing
@ stdcall -private ZwSetInformationJobObject(long long ptr long) NtSetInformationJobObject
@ stdcall -private ZwSetInformationKey(long long ptr long) NtSetInformationKey
@ stdcall -private ZwSetInformationObject(long long ptr long) NtSetInformationObject
@ stdcall -private ZwSetInformationProcess(long long ptr long) NtSetInformationProcess
@ stdcall -private ZwSetInformationResourceManager(ptr long ptr long) NtSetInformationResourceManager
@ stdcall -private ZwSetInformationSymbolicLink(ptr long ptr long) NtSetInformationSymbolicLink
@ stdcall -private ZwSetInformationThread(long long ptr long) NtSetInformationThread
@ stdcall -private ZwSetInformationToken(long long ptr long) NtSetInformationToken
@ stdcall -private ZwSetInformationTransaction(ptr long ptr long) NtSetInformationTransaction
@ stdcall -private ZwSetInformationTransactionManager(ptr long ptr long) NtSetInformationTransactionManager
@ stdcall -private ZwSetInformationVirtualMemory(long long ptr ptr ptr long) NtSetInformationVirtualMemory
@ stdcall -private ZwSetInformationWorkerFactory(ptr long ptr long) NtSetInformationWorkerFactory
@ stdcall -private ZwSetIntervalProfile(long long) NtSetIntervalProfile
@ stdcall -private ZwSetIoCompletion(ptr long long long long) NtSetIoCompletion
@ stdcall -private ZwSetIoCompletionEx(ptr ptr long long long long) NtSetIoCompletionEx
@ stdcall -private ZwSetLdtEntries(long long long long long long) NtSetLdtEntries
@ stdcall -private ZwSetLowEventPair(ptr) NtSetLowEventPair
@ stdcall -private ZwSetLowWaitHighEventPair(ptr) NtSetLowWaitHighEventPair
@ stdcall -private ZwSetQuotaInformationFile(ptr ptr ptr long) NtSetQuotaInformationFile
@ stdcall -private ZwSetSecurityObject(long long ptr) NtSetSecurityObject
@ stdcall -private ZwSetSystemEnvironmentValue(ptr ptr) NtSetSystemEnvironmentValue
@ stdcall -private ZwSetSystemEnvironmentValueEx(ptr ptr ptr long long) NtSetSystemEnvironmentValueEx
@ stdcall -private ZwSetSystemInformation(long ptr long) NtSetSystemInformation
@ stdcall -private ZwSetSystemPowerState(long long long) NtSetSystemPowerState
@ stdcall -private ZwSetSystemTime(ptr ptr) NtSetSystemTime
@ stdcall -private ZwSetThreadExecutionState(long ptr) NtSetThreadExecutionState
@ stdcall -private ZwSetTimer(long ptr ptr ptr long long ptr) NtSetTimer
@ stdcall -private ZwSetTimer2(long ptr ptr ptr) NtSetTimer2
@ stdcall -private ZwSetTimerEx(long long ptr long) NtSetTimerEx
@ stdcall -private ZwSetTimerResolution(long long ptr) NtSetTimerResolution
@ stdcall -private ZwSetUuidSeed(ptr) NtSetUuidSeed
@ stdcall -private ZwSetValueKey(long ptr long long ptr long) NtSetValueKey
@ stdcall -private ZwSetVolumeInformationFile(long ptr ptr long long) NtSetVolumeInformationFile
@ stdcall -private ZwSetWnfProcessNotificationEvent(ptr) NtSetWnfProcessNotificationEvent
@ stdcall -private ZwShutdownSystem(long) NtShutdownSystem
@ stdcall -private ZwShutdownWorkerFactory(ptr ptr) NtShutdownWorkerFactory
@ stdcall -private ZwSignalAndWaitForSingleObject(long long long ptr) NtSignalAndWaitForSingleObject
@ stdcall -private ZwSinglePhaseReject(ptr ptr) NtSinglePhaseReject
@ stdcall -private ZwStartProfile(ptr) NtStartProfile
@ stdcall -private ZwStopProfile(ptr) NtStopProfile
@ stdcall -private ZwSubmitIoRing(ptr long long ptr) NtSubmitIoRing
@ stdcall -private ZwSubscribeWnfStateChange(ptr ptr long ptr) NtSubscribeWnfStateChange
@ stdcall -private ZwSuspendProcess(long) NtSuspendProcess
@ stdcall -private ZwSuspendThread(long ptr) NtSuspendThread
@ stdcall -private ZwSystemDebugControl(long ptr long ptr long ptr) NtSystemDebugControl
@ stdcall -private ZwTerminateEnclave(ptr long) NtTerminateEnclave
@ stdcall -private ZwTerminateJobObject(long long) NtTerminateJobObject
@ stdcall -private ZwTerminateProcess(long long) NtTerminateProcess
@ stdcall -private ZwTerminateThread(long long) NtTerminateThread
@ stdcall -private ZwTestAlert() NtTestAlert
@ stdcall -private ZwThawRegistry() NtThawRegistry
@ stdcall -private ZwThawTransactions() NtThawTransactions
@ stdcall -private ZwTraceControl(long ptr long ptr long long) NtTraceControl
@ stdcall -private ZwTraceEvent(long long long ptr) NtTraceEvent
@ stdcall -private ZwTranslateFilePath(ptr long ptr ptr) NtTranslateFilePath
@ stdcall -private ZwUmsThreadYield(ptr) NtUmsThreadYield
@ stdcall -private ZwUnloadDriver(ptr) NtUnloadDriver
@ stdcall -private ZwUnloadKey(ptr) NtUnloadKey
@ stdcall -private ZwUnloadKey2(ptr long) NtUnloadKey2
@ stdcall -private ZwUnloadKeyEx(ptr ptr) NtUnloadKeyEx
@ stdcall -private ZwUnlockFile(long ptr ptr ptr long) NtUnlockFile
@ stdcall -private ZwUnlockVirtualMemory(long ptr ptr long) NtUnlockVirtualMemory
@ stdcall -private ZwUnmapViewOfSection(long ptr) NtUnmapViewOfSection
@ stdcall -private ZwUnmapViewOfSectionEx(long ptr long) NtUnmapViewOfSectionEx
@ stdcall -private ZwUnsubscribeWnfStateChange(ptr) NtUnsubscribeWnfStateChange
@ stdcall -private ZwUpdateWnfStateData(ptr ptr long ptr ptr long long) NtUpdateWnfStateData
@ stdcall -private ZwVdmControl(long ptr) NtVdmControl
@ stdcall -private ZwWaitForAlertByThreadId(ptr ptr) NtWaitForAlertByThreadId
@ stdcall -private ZwWaitForDebugEvent(long long ptr ptr) NtWaitForDebugEvent
@ stdcall -private ZwWaitForKeyedEvent(long ptr long ptr) NtWaitForKeyedEvent
@ stdcall -private ZwWaitForMultipleObjects(long ptr long long ptr) NtWaitForMultipleObjects
@ stdcall -private ZwWaitForMultipleObjects32(long ptr long long ptr) NtWaitForMultipleObjects32
@ stdcall -private ZwWaitForSingleObject(long long ptr) NtWaitForSingleObject
@ stdcall -private ZwWaitForWorkViaWorkerFactory(ptr ptr long ptr ptr) NtWaitForWorkViaWorkerFactory
@ stdcall -private ZwWaitHighEventPair(ptr) NtWaitHighEventPair
@ stdcall -private ZwWaitLowEventPair(ptr) NtWaitLowEventPair
@ stdcall -private ZwWorkerFactoryWorkerReady(ptr) NtWorkerFactoryWorkerReady
@ stdcall -private -arch=win32 ZwWow64AllocateVirtualMemory64(long ptr long long ptr long long) NtWow64AllocateVirtualMemory64
@ stdcall -private -arch=win32 ZwWow64GetNativeSystemInformation(long ptr long ptr) NtWow64GetNativeSystemInformation
@ stdcall -private -arch=win32 ZwWow64IsProcessorFeaturePresent(long) NtWow64IsProcessorFeaturePresent
@ stdcall -private -arch=win32 ZwWow64QueryInformationProcess64(long long ptr long ptr) NtWow64QueryInformationProcess64
@ stdcall -private -arch=win32 ZwWow64ReadVirtualMemory64(long long long ptr long long ptr) NtWow64ReadVirtualMemory64
@ stdcall -private -arch=win32 ZwWow64WriteVirtualMemory64(long long long ptr long long ptr) NtWow64WriteVirtualMemory64
@ stdcall -private ZwWriteFile(long long ptr ptr ptr ptr long ptr ptr) NtWriteFile
@ stdcall -private ZwWriteFileGather(long long ptr ptr ptr ptr long ptr ptr) NtWriteFileGather
@ stdcall -private ZwWriteRequestData(long ptr long ptr long ptr) NtWriteRequestData
@ stdcall -private ZwWriteVirtualMemory(long ptr ptr long ptr) NtWriteVirtualMemory
@ stdcall -private ZwYieldExecution() NtYieldExecution
@ cdecl -private -arch=i386 _CIcos()
@ cdecl -private -arch=i386 _CIlog()
@ cdecl -private -arch=i386 _CIpow()
@ cdecl -private -arch=i386 _CIsin()
@ cdecl -private -arch=i386 _CIsqrt()
@ stdcall -arch=!i386,!arm64ec __C_specific_handler(ptr long ptr ptr)
@ stdcall -arch=arm64ec -norelay __C_specific_handler(ptr long ptr ptr)
@ cdecl -arch=!i386 -norelay __chkstk()
@ cdecl -arch=arm64ec -norelay __chkstk_arm64ec()
@ cdecl __isascii(long)
@ cdecl __iscsym(long)
@ cdecl __iscsymf(long)
@ stdcall -arch=arm __jump_unwind(ptr ptr) _local_unwind
@ cdecl __toascii(long)
@ cdecl -norelay -arch=i386 -ret64 _alldiv(int64 int64)
@ cdecl -arch=i386 -norelay _alldvrm(int64 int64)
@ cdecl -norelay -arch=i386 -ret64 _allmul(int64 int64)
@ cdecl -arch=i386 -norelay _alloca_probe()
@ cdecl -norelay -arch=i386 -ret64 _allrem(int64 int64)
@ cdecl -norelay -arch=i386 -ret64 _allshl(int64 long)
@ cdecl -norelay -arch=i386 -ret64 _allshr(int64 long)
@ cdecl -ret64 _atoi64(str)
@ cdecl -norelay -arch=i386 -ret64 _aulldiv(int64 int64)
@ cdecl -arch=i386 -norelay _aulldvrm(int64 int64)
@ cdecl -norelay -arch=i386 -ret64 _aullrem(int64 int64)
@ cdecl -norelay -arch=i386 -ret64 _aullshr(int64 long)
@ cdecl -arch=i386 -norelay _chkstk()
@ cdecl _errno()
@ extern _fltused
@ cdecl -arch=i386 -ret64 _ftol()
@ cdecl -arch=i386 -ret64 _ftol2() _ftol
@ cdecl -arch=i386 -ret64 _ftol2_sse() _ftol # FIXME
@ cdecl _i64toa(int64 ptr long)
@ cdecl _i64toa_s(int64 ptr long long)
@ cdecl _i64tow(int64 ptr long)
@ cdecl _i64tow_s(int64 ptr long long)
@ cdecl _itoa(long ptr long)
@ cdecl _itoa_s(long ptr long long)
@ cdecl _itow(long ptr long)
@ cdecl _itow_s(long ptr long long)
@ cdecl _lfind(ptr ptr ptr long ptr)
@ stdcall -arch=win64 _local_unwind(ptr ptr)
@ cdecl _ltoa(long ptr long)
@ cdecl _ltoa_s(long ptr long long)
@ cdecl _ltow(long ptr long)
@ cdecl _ltow_s(long ptr long long)
@ cdecl _makepath_s(ptr long str str str str)
@ cdecl _memccpy(ptr ptr long long)
@ cdecl _memicmp(str str long)
@ cdecl -norelay -arch=arm,x86_64 _setjmp(ptr ptr) NTDLL__setjmpex
@ cdecl -norelay -arch=!i386 _setjmpex(ptr ptr) NTDLL__setjmpex
@ varargs _snprintf(ptr long str) NTDLL__snprintf
@ varargs _snprintf_s(ptr long long str)
@ varargs _snwprintf(ptr long wstr)
@ varargs _snwprintf_s(ptr long long wstr)
@ cdecl _splitpath(str ptr ptr ptr ptr)
@ cdecl _splitpath_s(str ptr long ptr long ptr long ptr long)
@ cdecl _strcmpi(str str) _stricmp
@ cdecl _stricmp(str str)
@ cdecl _strlwr(str)
@ cdecl _strlwr_s(str long)
@ cdecl _strnicmp(str str long)
@ cdecl _strupr(str)
@ cdecl _strupr_s(str long)
@ varargs _swprintf(ptr wstr) NTDLL_swprintf
@ cdecl _tolower(long)
@ cdecl _toupper(long)
@ cdecl _ui64toa(int64 ptr long)
@ cdecl _ui64toa_s(int64 ptr long long)
@ cdecl _ui64tow(int64 ptr long)
@ cdecl _ui64tow_s(int64 ptr long long)
@ cdecl _ultoa(long ptr long)
@ cdecl _ultoa_s(long ptr long long)
@ cdecl _ultow(long ptr long)
@ cdecl _ultow_s(long ptr long long)
@ cdecl _vscprintf(str ptr)
@ cdecl _vscwprintf(wstr ptr)
@ cdecl -norelay _vsnprintf(ptr long str ptr)
@ cdecl _vsnprintf_s(ptr long str ptr)
@ cdecl _vsnwprintf(ptr long wstr ptr)
@ cdecl _vsnwprintf_s(ptr long long wstr ptr)
@ cdecl _vswprintf(ptr wstr ptr)
@ cdecl _wcsicmp(wstr wstr)
@ cdecl _wcslwr(wstr)
@ cdecl _wcslwr_s(wstr long)
@ cdecl _wcsnicmp(wstr wstr long)
@ cdecl -ret64 _wcstoi64(wstr ptr long)
@ cdecl -ret64 _wcstoui64(wstr ptr long)
@ cdecl _wcsupr(wstr)
@ cdecl _wcsupr_s(wstr long)
@ cdecl _wmakepath_s(ptr long wstr wstr wstr wstr)
@ cdecl _wsplitpath_s(wstr ptr long ptr long ptr long ptr long)
@ cdecl _wtoi(wstr)
@ cdecl -ret64 _wtoi64(wstr)
@ cdecl _wtol(wstr)
@ cdecl abs(long)
@ cdecl atan(double)
@ cdecl atan2(double double)
@ cdecl atoi(str)
@ cdecl atol(str)
@ cdecl bsearch(ptr ptr long long ptr)
@ cdecl bsearch_s(ptr ptr long long ptr ptr)
@ cdecl ceil(double)
@ cdecl cos(double)
@ cdecl fabs(double)
@ cdecl floor(double)
@ cdecl isalnum(long)
@ cdecl isalpha(long)
@ cdecl iscntrl(long)
@ cdecl isdigit(long)
@ cdecl isgraph(long)
@ cdecl islower(long)
@ cdecl isprint(long)
@ cdecl ispunct(long)
@ cdecl isspace(long)
@ cdecl isupper(long)
@ cdecl iswalnum(long)
@ cdecl iswalpha(long)
@ cdecl iswascii(long)
@ cdecl iswctype(long long)
@ cdecl iswdigit(long)
@ cdecl iswgraph(long)
@ cdecl iswlower(long)
@ cdecl iswprint(long)
@ cdecl iswspace(long)
@ cdecl iswxdigit(long)
@ cdecl isxdigit(long)
@ cdecl labs(long) abs
@ cdecl log(double)
@ cdecl -arch=!i386 longjmp(ptr long) NTDLL_longjmp
@ cdecl mbstowcs(ptr str long)
@ cdecl memchr(ptr long long)
@ cdecl memcmp(ptr ptr long)
@ cdecl -arch=!arm64ec memcpy(ptr ptr long)
@ cdecl -arch=arm64ec -norelay memcpy(ptr ptr long)
@ cdecl memcpy_s(ptr long ptr long)
@ cdecl -arch=!arm64ec memmove(ptr ptr long)
@ cdecl -arch=arm64ec -norelay memmove(ptr ptr long)
@ cdecl memmove_s(ptr long ptr long)
@ cdecl -arch=!arm64ec memset(ptr long long)
@ cdecl -arch=arm64ec -norelay memset(ptr long long)
@ cdecl pow(double double)
@ cdecl qsort(ptr long long ptr)
@ cdecl qsort_s(ptr long long ptr ptr)
@ cdecl sin(double)
@ varargs sprintf(ptr str) NTDLL_sprintf
@ varargs sprintf_s(ptr long str)
@ cdecl sqrt(double)
@ varargs sscanf(str str)
@ cdecl strcat(str str)
@ cdecl strcat_s(str long str)
@ cdecl strchr(str long)
@ cdecl strcmp(str str)
@ cdecl strcpy(ptr str)
@ cdecl strcpy_s(ptr long str)
@ cdecl strcspn(str str)
@ cdecl strlen(str)
@ cdecl strncat(str str long)
@ cdecl strncat_s(str long str long)
@ cdecl strncmp(str str long)
@ cdecl strncpy(ptr str long)
@ cdecl strncpy_s(ptr long str long)
@ cdecl strnlen(ptr long)
@ cdecl strpbrk(str str)
@ cdecl strrchr(str long)
@ cdecl strspn(str str)
@ cdecl strstr(str str)
@ cdecl strtok_s(str str ptr)
@ cdecl strtol(str ptr long)
@ cdecl strtoul(str ptr long)
@ varargs swprintf(ptr wstr) NTDLL_swprintf
@ varargs swprintf_s(ptr long wstr)
@ cdecl tan(double)
@ cdecl tolower(long)
@ cdecl toupper(long)
@ cdecl towlower(long)
@ cdecl towupper(long)
@ stdcall vDbgPrintEx(long long str ptr)
@ stdcall vDbgPrintExWithPrefix(str long long str ptr)
@ cdecl vsprintf(ptr str ptr)
@ cdecl vsprintf_s(ptr long str ptr)
@ cdecl vswprintf_s(ptr long wstr ptr)
@ cdecl wcscat(wstr wstr)
@ cdecl wcscat_s(wstr long wstr)
@ cdecl wcschr(wstr long)
@ cdecl wcscmp(wstr wstr)
@ cdecl wcscpy(ptr wstr)
@ cdecl wcscpy_s(ptr long wstr)
@ cdecl wcscspn(wstr wstr)
@ cdecl wcslen(wstr)
@ cdecl wcsncat(wstr wstr long)
@ cdecl wcsncat_s(wstr long wstr long)
@ cdecl wcsncmp(wstr wstr long)
@ cdecl wcsncpy(ptr wstr long)
@ cdecl wcsncpy_s(ptr long wstr long)
@ cdecl wcsnlen(ptr long)
@ cdecl wcspbrk(wstr wstr)
@ cdecl wcsrchr(wstr long)
@ cdecl wcsspn(wstr wstr)
@ cdecl wcsstr(wstr wstr)
@ cdecl wcstok(wstr wstr)
@ cdecl wcstok_s(wstr wstr ptr)
@ cdecl wcstol(wstr ptr long)
@ cdecl wcstombs(ptr ptr long)
@ cdecl wcstoul(wstr ptr long)

##################
# Wine extensions
#
# All functions must be prefixed with '__wine_' (for internal functions)
# or 'wine_' (for user-visible functions) to avoid namespace conflicts.

# Server interface
@ cdecl -norelay wine_server_call(ptr)
@ cdecl wine_server_fd_to_handle(long long long ptr)
@ cdecl wine_server_handle_to_fd(long long ptr ptr)

# Unix interface
@ stdcall __wine_unix_spawnvp(long ptr)
@ stdcall __wine_ctrl_routine(ptr)
@ stdcall __wine_create_activation_context(ptr ptr)
@ extern -private __wine_syscall_dispatcher
@ extern -private __wine_unix_call_dispatcher
@ extern -private -arch=arm64ec __wine_unix_call_dispatcher_arm64ec
@ extern -private __wine_unixlib_handle

# Debugging
@ stdcall -norelay __wine_dbg_write(ptr long)
@ cdecl -norelay __wine_dbg_get_channel_flags(ptr)
@ cdecl -norelay __wine_dbg_header(long long str)
@ cdecl -norelay __wine_dbg_output(str)
@ cdecl -norelay __wine_dbg_strdup(str)

# Version
@ cdecl wine_get_version()
@ cdecl wine_get_build_id()
@ cdecl wine_get_host_version(ptr ptr)

# Windows 11 Feature, WNF, WinSqm, Telemetry, Ship, Wer, Sb, ApiSet, PssNt
@ stdcall RtlGetFeatureToggleConfiguration(long int64 ptr)
@ stdcall RtlGetFeatureTogglesChangeToken()
@ stdcall RtlNotifyFeatureToggleUsage(long int64 long)
@ stdcall RtlLogUnexpectedCodepath(ptr)
@ stdcall RtlQueryFeatureConfiguration(long long ptr ptr)
@ stdcall RtlQueryInternalFeatureConfiguration(long long ptr ptr)
@ stdcall RtlQueryAllFeatureConfigurations(long ptr ptr ptr)
@ stdcall RtlQueryAllInternalFeatureConfigurations(long ptr ptr ptr)
@ stdcall RtlQueryAllInternalRuntimeFeatureConfigurations(long long ptr ptr ptr)
@ stdcall -ret64 RtlQueryFeatureConfigurationChangeStamp()
@ stdcall RtlSetFeatureConfigurations(ptr long ptr long)
@ stdcall RtlOverwriteFeatureConfigurationBuffer(long ptr ptr long)
@ stdcall RtlRegisterFeatureConfigurationChangeNotification(ptr ptr ptr ptr)
@ stdcall RtlUnregisterFeatureConfigurationChangeNotification(ptr)
@ stdcall RtlNotifyFeatureUsage(ptr)
@ stdcall RtlSubscribeForFeatureUsageNotification(ptr long)
@ stdcall RtlUnsubscribeFromFeatureUsageNotifications(ptr long)
@ stdcall RtlQueryFeatureUsageNotificationSubscriptions(ptr ptr)
@ stdcall RtlIsFeatureEnabledForEnterprise(long)
@ stdcall RtlIsEnclaveFeaturePresent(long)
@ stdcall RtlIsStateSeparationEnabled()
@ stdcall RtlOsDeploymentState(long)
@ stdcall RtlInitializeAtomPackage(long)
@ stdcall RtlAppxIsFileOwnedByTrustedInstaller(long ptr)
@ stdcall RtlCapabilityCheck(long ptr ptr)
@ stdcall RtlCapabilityCheckForSingleSessionSku(long ptr ptr)
@ stdcall RtlIsCapabilitySid(ptr)
@ stdcall RtlIsPackageSid(ptr)
@ stdcall RtlGetAppContainerParent(ptr ptr)
@ stdcall RtlIsParentOfChildAppContainer(ptr ptr)
@ stdcall RtlGetAppContainerNamedObjectPath(long ptr long ptr)
@ stdcall RtlGetPersistedStateLocation(wstr wstr wstr long ptr long ptr)
@ stdcall RtlQueryPackageClaims(long ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlpGetDeviceFamilyInfoEnum(ptr ptr ptr)
@ stdcall -arch=win64 RtlWow64GetCpuAreaEnabledFeatures(ptr)
@ stdcall RtlAllocateWnfSerializationGroup()
@ stdcall RtlPublishWnfStateData(int64 ptr ptr long ptr)
@ stdcall RtlTestAndPublishWnfStateData(int64 ptr ptr long ptr long)
@ stdcall RtlQueryWnfStateDataWithExplicitScope(int64 ptr ptr ptr ptr ptr)
@ stdcall RtlQueryWnfStateData(int64 ptr ptr ptr ptr)
@ stdcall RtlSubscribeWnfStateChangeNotification(ptr int64 long ptr ptr ptr long long)
@ stdcall RtlUnsubscribeWnfStateChangeNotification(ptr)
@ stdcall RtlUnsubscribeWnfNotificationWaitForCompletion(ptr)
@ stdcall RtlUnsubscribeWnfNotificationWithCompletionCallback(ptr ptr ptr)
@ stdcall RtlQueryWnfMetaNotification(ptr ptr int64 ptr)
@ stdcall RtlRegisterForWnfMetaNotification(ptr ptr long int64 ptr)
@ stdcall RtlWaitForWnfMetaNotification(ptr ptr long int64 ptr)
@ stdcall RtlWnfDllUnloadCallback(ptr)
@ stdcall WinSqmAddToAverageDWORD(ptr long long)
@ stdcall WinSqmAddToStream(ptr long long ptr)
@ stdcall WinSqmAddToStreamEx(ptr long long ptr long)
@ stdcall WinSqmCheckEscalationAddToStreamEx(ptr long long ptr long)
@ stdcall WinSqmCheckEscalationSetDWORD(ptr long long ptr)
@ stdcall WinSqmCheckEscalationSetDWORD64(ptr long int64 ptr)
@ stdcall WinSqmCheckEscalationSetString(ptr long wstr ptr)
@ stdcall WinSqmCommonDatapointDelete(long)
@ stdcall WinSqmCommonDatapointSetDWORD(ptr long long)
@ stdcall WinSqmCommonDatapointSetDWORD64(ptr long int64)
@ stdcall WinSqmCommonDatapointSetStreamEx(ptr long long ptr long)
@ stdcall WinSqmCommonDatapointSetString(ptr long wstr)
@ stdcall WinSqmEventEnabled(ptr ptr)
@ stdcall WinSqmEventWrite(ptr long ptr)
@ stdcall WinSqmGetEscalationRuleStatus(ptr ptr)
@ stdcall WinSqmGetInstrumentationProperty(long long ptr ptr)
@ stdcall WinSqmIsOptedInEx(long)
@ stdcall WinSqmIsSessionDisabled(ptr)
@ stdcall WinSqmSetDWORD64(ptr long int64)
@ stdcall WinSqmSetEscalationInfo(ptr long long ptr)
@ stdcall WinSqmSetIfMinDWORD(ptr long long)
@ stdcall WinSqmSetString(ptr long wstr)
@ stdcall WinSqmStartSessionForPartner(ptr long long long)
@ stdcall WinSqmStartSqmOptinListener()
@ stdcall RtlReportSqmEscalation(ptr long ptr long ptr long)
@ stdcall ShipAssert(long long)
@ stdcall ShipAssertGetBufferInfo(ptr ptr)
@ stdcall ShipAssertMsgA(long long str)
@ stdcall ShipAssertMsgW(long long wstr)
@ stdcall MicrosoftTelemetryAssertTriggeredUM(ptr)
@ stdcall WerReportExceptionWorker(ptr)
@ stdcall WerReportSQMEvent(long long long long)
@ stdcall SbSelectProcedure(long long ptr long)
@ stdcall SbExecuteProcedure(long long ptr long ptr)
@ stdcall ApiSetQuerySchema(ptr ptr)
@ stdcall ApiSetGetImplementationHost(ptr ptr ptr)
@ stdcall PssNtCaptureSnapshot(ptr long long long)
@ stdcall PssNtDuplicateSnapshot(long long long ptr long)
@ stdcall PssNtFreeSnapshot(long)
@ stdcall PssNtFreeRemoteSnapshot(long long)
@ stdcall PssNtFreeWalkMarker(long)
@ stdcall PssNtQuerySnapshot(long long ptr long)
@ stdcall PssNtValidateDescriptor(ptr long)
@ stdcall PssNtWalkSnapshot(long long long ptr long)

# Windows 11 Alpc, Csr, Dbg, Etw/Evt, Tp, Ldr exports
@ stdcall AlpcMaxAllowedMessageLength()
@ stdcall AlpcRegisterCompletionList(long ptr long long long)
@ stdcall AlpcUnregisterCompletionList(long)
@ stdcall AlpcRundownCompletionList(long)
@ stdcall AlpcAdjustCompletionListConcurrencyCount(long long)
@ stdcall AlpcRegisterCompletionListWorkerThread(ptr)
@ stdcall AlpcUnregisterCompletionListWorkerThread(ptr)
@ stdcall AlpcGetCompletionListLastMessageInformation(ptr ptr ptr)
@ stdcall AlpcGetOutstandingCompletionListMessageCount(ptr)
@ stdcall AlpcGetMessageFromCompletionList(ptr ptr)
@ stdcall AlpcFreeCompletionListMessage(ptr ptr)
@ stdcall AlpcGetCompletionListMessageAttributes(ptr ptr)
@ stdcall CsrCaptureMessageMultiUnicodeStringsInPlace(ptr long ptr)
@ stdcall CsrGetProcessId()
@ stdcall CsrVerifyRegion(ptr long)
@ stdcall -arch=i386 NtWow64CsrAllocateCaptureBuffer(long long) CsrAllocateCaptureBuffer
@ stdcall -arch=i386 NtWow64CsrAllocateMessagePointer(ptr long ptr) CsrAllocateMessagePointer
@ stdcall -arch=i386 NtWow64CsrCaptureMessageBuffer(ptr ptr long ptr) CsrCaptureMessageBuffer
@ stdcall -arch=i386 NtWow64CsrCaptureMessageString(ptr str long long ptr) CsrCaptureMessageString
@ stdcall -arch=i386 NtWow64CsrClientCallServer(ptr ptr long long) CsrClientCallServer
@ stdcall -arch=i386 NtWow64CsrClientConnectToServer(wstr long ptr ptr ptr) CsrClientConnectToServer
@ stdcall -arch=i386 NtWow64CsrFreeCaptureBuffer(ptr) CsrFreeCaptureBuffer
@ stdcall -arch=i386 NtWow64CsrGetProcessId() CsrGetProcessId
@ stdcall -arch=i386 NtWow64CsrIdentifyAlertableThread() CsrIdentifyAlertableThread
@ stdcall -arch=i386 NtWow64CsrVerifyRegion(ptr long) CsrVerifyRegion
@ stdcall -arch=i386 ZwWow64CsrAllocateCaptureBuffer(long long) CsrAllocateCaptureBuffer
@ stdcall -arch=i386 ZwWow64CsrAllocateMessagePointer(ptr long ptr) CsrAllocateMessagePointer
@ stdcall -arch=i386 ZwWow64CsrCaptureMessageBuffer(ptr ptr long ptr) CsrCaptureMessageBuffer
@ stdcall -arch=i386 ZwWow64CsrCaptureMessageString(ptr str long long ptr) CsrCaptureMessageString
@ stdcall -arch=i386 ZwWow64CsrClientCallServer(ptr ptr long long) CsrClientCallServer
@ stdcall -arch=i386 ZwWow64CsrClientConnectToServer(wstr long ptr ptr ptr) CsrClientConnectToServer
@ stdcall -arch=i386 ZwWow64CsrFreeCaptureBuffer(ptr) CsrFreeCaptureBuffer
@ stdcall -arch=i386 ZwWow64CsrGetProcessId() CsrGetProcessId
@ stdcall -arch=i386 ZwWow64CsrIdentifyAlertableThread() CsrIdentifyAlertableThread
@ stdcall -arch=i386 ZwWow64CsrVerifyRegion(ptr long) CsrVerifyRegion
@ varargs DbgPrintReturnControlC(str)
@ stdcall DbgUiConvertStateChangeStructureEx(ptr ptr)
@ stdcall EtwCreateTraceInstanceId(long ptr)
@ stdcall EtwDeliverDataBlock(ptr)
@ stdcall EtwEnumerateProcessRegGuids(ptr long ptr)
@ stdcall EtwNotificationRegister(ptr long ptr ptr ptr)
@ stdcall EtwNotificationUnregister(int64 ptr)
@ stdcall EtwProcessPrivateLoggerRequest(ptr)
@ stdcall EtwReplyNotification(ptr)
@ stdcall EtwSendNotification(ptr long ptr long ptr)
@ stdcall EtwSetMark(int64 ptr long)
@ stdcall EtwTraceEventInstance(int64 ptr ptr ptr)
@ stdcall EtwWriteUMSecurityEvent(ptr long long ptr)
@ stdcall EtwpCreateEtwThread(ptr ptr)
@ stdcall EtwpGetCpuSpeed(ptr)
@ stdcall EvtIntReportEventAndSourceAsync(long wstr long long long ptr long long ptr ptr ptr)
@ stdcall EvtIntReportAuthzEventAndSourceAsync(long wstr long long long ptr long long ptr ptr ptr)
@ stdcall TpAllocAlpcCompletion(ptr long ptr ptr ptr)
@ stdcall TpAllocAlpcCompletionEx(ptr long ptr ptr ptr)
@ stdcall TpAllocJobNotification(ptr long ptr ptr ptr)
@ stdcall TpAlpcRegisterCompletionList(ptr)
@ stdcall TpAlpcUnregisterCompletionList(ptr)
@ stdcall TpCallbackDetectedUnrecoverableError(ptr)
@ stdcall TpCallbackSendAlpcMessageOnCompletion(ptr long long ptr)
@ stdcall TpCallbackSendPendingAlpcMessage(ptr)
@ stdcall TpCaptureCaller(long)
@ stdcall TpCheckTerminateWorker(long)
@ stdcall TpDbgDumpHeapUsage(ptr ptr ptr)
@ stdcall TpDbgSetLogRoutine(ptr)
@ stdcall TpReleaseAlpcCompletion(ptr)
@ stdcall TpReleaseJobNotification(ptr)
@ stdcall TpSetPoolThreadBasePriority(ptr long)
@ stdcall TpSetPoolThreadCpuSets(ptr ptr long)
@ stdcall TpWaitForAlpcCompletion(ptr)
@ stdcall TpWaitForJobNotification(ptr)
@ stdcall TpWorkOnBehalfClearTicket(ptr)
@ stdcall TpWorkOnBehalfSetTicket(ptr ptr)
@ stdcall LdrAddLoadAsDataTable(ptr wstr long long ptr)
@ stdcall LdrAppxHandleIntegrityFailure(long)
@ stdcall LdrCallEnclave(ptr long ptr)
@ stdcall LdrCreateEnclave(long ptr long long long long ptr long ptr)
@ stdcall LdrDeleteEnclave(ptr)
@ stdcall LdrFastFailInLoaderCallout()
@ stdcall LdrGetFailureData()
@ stdcall LdrGetFileNameFromLoadAsDataTable(ptr ptr)
@ stdcall -arch=win64 LdrGetKnownDllSectionHandle(wstr long ptr)
@ stdcall LdrHotPatchNotify(ptr)
@ stdcall LdrInitializeEnclave(long ptr ptr long ptr)
@ stdcall LdrLoadAlternateResourceModuleEx(ptr long ptr ptr long)
@ stdcall LdrLoadEnclaveModule(ptr ptr ptr)
@ stdcall LdrOpenImageFileOptionsKey(ptr long ptr)
@ stdcall LdrProcessRelocationBlockEx(long long long ptr long)
@ stdcall LdrQueryImageFileExecutionOptionsEx(ptr wstr long ptr long ptr long)
@ stdcall LdrQueryImageFileKeyOption(long wstr long ptr long ptr)
@ stdcall LdrQueryModuleServiceTags(ptr ptr ptr)
@ stdcall LdrQueryOptionalDelayLoadedAPI(ptr str str long)
@ stdcall LdrRemoveLoadAsDataTable(ptr ptr ptr long)
@ stdcall LdrResFindResource(ptr long long long ptr ptr ptr ptr long)
@ stdcall LdrResFindResourceDirectory(ptr long long ptr ptr ptr long)
@ stdcall LdrResGetRCConfig(ptr long ptr long long)
@ stdcall LdrResRelease(ptr long long)
@ stdcall LdrResSearchResource(ptr ptr long long ptr ptr ptr long)
@ stdcall LdrResolveDelayLoadsFromDll(ptr str long)
@ stdcall LdrRscIsTypeExist(ptr long long ptr)
@ stdcall LdrSetImplicitPathOptions(long ptr)
@ stdcall LdrSetMUICacheType(long)
@ stdcall LdrStandardizeSystemPath(ptr)
@ stdcall LdrUnloadAlternateResourceModuleEx(ptr long)
@ stdcall LdrUpdatePackageSearchPath(wstr)
@ stdcall LdrpResGetMappingSize(ptr ptr long long)
@ stdcall LdrpResGetResourceDirectory(ptr long long ptr ptr)

# Windows 11 Rtl Memory, Bitmap/Ex, Security/SID/ACL, HashTable/String/Path, CRT _s exports
@ stdcall RtlInitMemoryStream(ptr)
@ stdcall RtlInitOutOfProcessMemoryStream(ptr)
@ stdcall RtlAddRefMemoryStream(ptr)
@ stdcall RtlCloneMemoryStream(ptr ptr)
@ stdcall RtlCommitMemoryStream(ptr long)
@ stdcall RtlCopyMemoryStreamTo(ptr ptr int64 ptr ptr)
@ stdcall RtlCopyOutOfProcessMemoryStreamTo(ptr ptr int64 ptr ptr)
@ stdcall RtlLockMemoryStreamRegion(ptr int64 int64 long)
@ stdcall RtlUnlockMemoryStreamRegion(ptr int64 int64 long)
@ stdcall RtlSeekMemoryStream(ptr int64 long ptr)
@ stdcall RtlSetMemoryStreamSize(ptr int64)
@ stdcall RtlStatMemoryStream(ptr ptr long)
@ stdcall RtlCreateMemoryZone(ptr long long)
@ stdcall RtlDestroyMemoryZone(ptr)
@ stdcall RtlAllocateMemoryZone(ptr long ptr)
@ stdcall RtlResetMemoryZone(ptr)
@ stdcall RtlExtendMemoryZone(ptr long)
@ stdcall RtlLockMemoryZone(ptr)
@ stdcall RtlUnlockMemoryZone(ptr)
@ stdcall RtlCreateMemoryBlockLookaside(ptr long long long long)
@ stdcall RtlDestroyMemoryBlockLookaside(ptr)
@ stdcall RtlAllocateMemoryBlockLookaside(ptr long ptr)
@ stdcall RtlFreeMemoryBlockLookaside(ptr ptr)
@ stdcall RtlExtendMemoryBlockLookaside(ptr long)
@ stdcall RtlResetMemoryBlockLookaside(ptr)
@ stdcall RtlLockMemoryBlockLookaside(ptr)
@ stdcall RtlUnlockMemoryBlockLookaside(ptr)
@ stdcall RtlMultipleAllocateHeap(long long long long ptr)
@ stdcall RtlMultipleFreeHeap(long long long ptr)
@ stdcall RtlIsZeroMemory(ptr long)
@ stdcall RtlDetectHeapLeaks()
@ stdcall RtlDisownModuleHeapAllocation(long ptr)
@ stdcall RtlHeapTrkInitialize(ptr)
@ stdcall -arch=i386 RtlFillMemoryUlonglong(ptr long int64)
@ stdcall RtlRcuAllocate(long)
@ stdcall RtlRcuFree(ptr)
@ stdcall RtlRcuReadLock()
@ stdcall RtlRcuReadUnlock()
@ stdcall RtlRcuSynchronize(ptr)
@ stdcall -ret64 RtlCmDecodeMemIoResource(ptr ptr)
@ stdcall RtlCmEncodeMemIoResource(ptr long int64 int64)
@ stdcall -ret64 RtlIoDecodeMemIoResource(ptr ptr ptr ptr)
@ stdcall RtlIoEncodeMemIoResource(ptr long int64 int64 int64 int64)
@ stdcall -arch=win64 RtlGetNonVolatileToken(ptr long ptr)
@ stdcall -arch=win64 RtlFreeNonVolatileToken(ptr)
@ stdcall -arch=win64 RtlFlushNonVolatileMemory(ptr ptr long long)
@ stdcall -arch=win64 RtlDrainNonVolatileFlush(ptr)
@ stdcall -arch=win64 RtlWriteNonVolatileMemory(ptr ptr ptr long long)
@ stdcall -arch=win64 RtlFillNonVolatileMemory(ptr ptr long long long)
@ stdcall -arch=win64 RtlFlushNonVolatileMemoryRanges(ptr ptr long long)
@ stdcall RtlSetBit(ptr long)
@ stdcall RtlClearBit(ptr long)
@ stdcall RtlTestBit(ptr long)
@ stdcall RtlCopyBitMap(ptr ptr long)
@ stdcall RtlExtractBitMap(ptr ptr long long)
@ stdcall RtlInterlockedSetBitRun(ptr long long)
@ stdcall RtlInterlockedClearBitRun(ptr long long)
@ stdcall RtlNumberOfSetBitsInRange(ptr long long)
@ stdcall RtlNumberOfClearBitsInRange(ptr long long)
@ stdcall RtlNumberOfSetBitsUlongPtr(long)
@ stdcall -arch=win64 RtlInitializeBitMapEx(ptr ptr int64)
@ stdcall -arch=win64 RtlTestBitEx(ptr int64)
@ stdcall -arch=win64 RtlSetBitEx(ptr int64)
@ stdcall -arch=win64 RtlClearBitEx(ptr int64)
@ stdcall -arch=win64 RtlSetAllBitsEx(ptr)
@ stdcall -arch=win64 RtlClearAllBitsEx(ptr)
@ stdcall -arch=win64 RtlSetBitsEx(ptr int64 int64)
@ stdcall -arch=win64 RtlClearBitsEx(ptr int64 int64)
@ stdcall -arch=win64 RtlAreBitsClearEx(ptr int64 int64)
@ stdcall -arch=win64 RtlInterlockedClearBitRunEx(ptr int64 int64)
@ stdcall -arch=win64 RtlNumberOfSetBitsEx(ptr)
@ stdcall -arch=win64 RtlNumberOfClearBitsEx(ptr)
@ stdcall -arch=win64 RtlFindClearBitsEx(ptr int64 int64)
@ stdcall -arch=win64 RtlFindClearBitsAndSetEx(ptr int64 int64)
@ stdcall -arch=win64 RtlFindSetBitsEx(ptr int64 int64)
@ stdcall -arch=win64 RtlFindSetBitsAndClearEx(ptr int64 int64)
@ stdcall -arch=win64 RtlLengthCurrentClearRunForwardEx(ptr int64 ptr)
@ stdcall -arch=win64 RtlLengthCurrentClearRunBackwardEx(ptr int64 ptr)
@ stdcall RtlSetSecurityObjectEx(long ptr ptr long ptr long)
@ stdcall RtlSetSecurityDescriptorRMControl(ptr ptr)
@ stdcall RtlSetAttributesSecurityDescriptor(ptr long ptr)
@ stdcall RtlSelfRelativeToAbsoluteSD2(ptr ptr)
@ stdcall RtlNormalizeSecurityDescriptor(ptr long ptr ptr long)
@ stdcall RtlReplaceSidInSd(ptr ptr ptr ptr)
@ varargs RtlInitializeSidEx(ptr ptr long)
@ stdcall RtlAllocateAndInitializeSidEx(ptr long ptr ptr)
@ stdcall RtlCreateVirtualAccountSid(ptr long ptr ptr)
@ stdcall RtlLengthSidAsUnicodeString(ptr ptr)
@ stdcall RtlIsElevatedRid(ptr)
@ stdcall RtlIsValidProcessTrustLabelSid(ptr)
@ stdcall RtlSidDominates(ptr ptr ptr)
@ stdcall RtlSidDominatesForTrust(ptr ptr ptr)
@ stdcall RtlSidEqualLevel(ptr ptr ptr)
@ stdcall RtlSidIsHigherLevel(ptr ptr ptr)
@ stdcall RtlSidHashInitialize(ptr long ptr)
@ stdcall RtlSidHashLookup(ptr ptr)
@ stdcall RtlFindAceByType(ptr long ptr)
@ stdcall RtlOwnerAcesPresent(ptr)
@ stdcall RtlGetAcesBufferSize(ptr ptr)
@ stdcall RtlAddCompoundAce(ptr long long long ptr ptr)
@ stdcall RtlAddMandatoryAccessAllowedAce(ptr long long long ptr)
@ stdcall RtlAddMandatoryAppAccessAllowedAce(ptr long long long ptr ptr)
@ stdcall RtlAddAccessFilterAce(ptr long long long ptr long ptr long)
@ stdcall RtlAddResourceAttributeAce(ptr long long long ptr ptr ptr)
@ stdcall RtlAddScopedPolicyIDAce(ptr long long long ptr)
@ stdcall RtlAcquirePrivilege(ptr long long ptr)
@ stdcall RtlReleasePrivilege(ptr)
@ stdcall RtlRemovePrivileges(long ptr long)
@ stdcall RtlImpersonateSelfEx(long long ptr)
@ stdcall RtlCheckSandboxedToken(long ptr)
@ stdcall RtlQueryTokenHostIdAsUlong64(long ptr)
@ stdcall RtlGetTokenNamedObjectPath(long ptr ptr)
@ stdcall RtlCreateBoundaryDescriptor(ptr long)
@ stdcall RtlDeleteBoundaryDescriptor(ptr)
@ stdcall RtlAddSIDToBoundaryDescriptor(ptr ptr)
@ stdcall RtlAddIntegrityLabelToBoundaryDescriptor(ptr ptr)
@ stdcall RtlMapSecurityErrorToNtStatus(long)
@ stdcall RtlIsUntrustedObject(long long ptr)
@ stdcall RtlTestProtectedAccess(long long)
@ stdcall RtlQueryProtectedPolicy(ptr ptr)
@ stdcall RtlSetProtectedPolicy(ptr long ptr)
@ stdcall RtlCheckBootStatusIntegrity(long ptr)
@ stdcall RtlCheckSystemBootStatusIntegrity(ptr)
@ stdcall RtlpConvertAbsoluteToRelativeSecurityAttribute(ptr ptr ptr)
@ stdcall RtlpConvertRelativeToAbsoluteSecurityAttribute(ptr long ptr ptr)
@ stdcall RtlpMergeSecurityAttributeInformation(ptr ptr ptr ptr)
@ stdcall RtlCreateHashTable(ptr long long)
@ stdcall RtlCreateHashTableEx(ptr long long long)
@ stdcall RtlDeleteHashTable(ptr)
@ stdcall RtlInsertEntryHashTable(ptr ptr long ptr)
@ stdcall RtlRemoveEntryHashTable(ptr ptr ptr)
@ stdcall RtlLookupEntryHashTable(ptr long ptr)
@ stdcall RtlGetNextEntryHashTable(ptr ptr)
@ stdcall RtlExpandHashTable(ptr)
@ stdcall RtlContractHashTable(ptr)
@ stdcall RtlInitEnumerationHashTable(ptr ptr)
@ stdcall RtlEnumerateEntryHashTable(ptr ptr)
@ stdcall RtlEndEnumerationHashTable(ptr ptr)
@ stdcall RtlInitStrongEnumerationHashTable(ptr ptr)
@ stdcall RtlStronglyEnumerateEntryHashTable(ptr ptr)
@ stdcall RtlEndStrongEnumerationHashTable(ptr ptr)
@ stdcall RtlInitWeakEnumerationHashTable(ptr ptr)
@ stdcall RtlWeaklyEnumerateEntryHashTable(ptr ptr)
@ stdcall RtlEndWeakEnumerationHashTable(ptr ptr)
@ stdcall RtlInitStringEx(ptr str) RtlInitAnsiStringEx
@ stdcall RtlInitUTF8String(ptr str) RtlInitAnsiString
@ stdcall RtlInitUTF8StringEx(ptr str) RtlInitAnsiStringEx
@ stdcall RtlUTF8StringToUnicodeString(ptr ptr long)
@ stdcall RtlUnicodeStringToUTF8String(ptr ptr long)
@ stdcall RtlValidateUnicodeString(long ptr)
@ stdcall RtlStringFromGUIDEx(ptr ptr long)
@ stdcall RtlpEnsureBufferSize(long ptr long)
@ stdcall RtlMultiAppendUnicodeStringBuffer(ptr long ptr)
@ stdcall RtlDoesNameContainWildCards(ptr)
@ stdcall RtlIsNameInExpression(ptr ptr long ptr)
@ stdcall RtlIsNameInUnUpcasedExpression(ptr ptr long ptr)
@ stdcall RtlDosLongPathNameToNtPathName_U_WithStatus(wstr ptr ptr ptr)
@ stdcall RtlDosLongPathNameToRelativeNtPathName_U_WithStatus(wstr ptr ptr ptr)
@ stdcall RtlNtPathNameToDosPathName(long ptr ptr ptr)
@ stdcall RtlGetFullPathName_UstrEx(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlAppendPathElement(long ptr ptr)
@ stdcall RtlDosSearchPath_Ustr(long ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlDosApplyFileIsolationRedirection_Ustr(long ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RtlReplaceSystemDirectoryInPath(ptr long long long)
@ stdcall RtlConstructCrossVmEventPath(ptr ptr ptr)
@ stdcall RtlConstructCrossVmMutexPath(ptr ptr ptr)
@ stdcall RtlDecompressBufferEx(long ptr long ptr long ptr ptr)
@ stdcall RtlLoadString(ptr long wstr long ptr ptr ptr ptr)
@ stdcall RtlGetFileMUIPath(long wstr ptr ptr ptr ptr ptr)
@ stdcall RtlConvertLCIDToString(long long long ptr long)
@ stdcall RtlComputeImportTableHash(long ptr long)
@ stdcall RtlCanonicalizeDomainName(ptr ptr long)
@ stdcall RtlDnsHostNameToComputerName(ptr ptr long)
@ stdcall RtlpApplyLengthFunction(long long ptr ptr)
@ cdecl _strset_s(ptr long long) NTDLL__strset_s
@ cdecl _strnset_s(ptr long long long) NTDLL__strnset_s
@ varargs sscanf_s(str str) NTDLL_sscanf_s
@ varargs _snscanf_s(str long str) NTDLL__snscanf_s
@ cdecl _wcsset_s(ptr long long) NTDLL__wcsset_s
@ cdecl _wcsnset_s(ptr long long long) NTDLL__wcsnset_s
@ varargs swscanf_s(wstr wstr) NTDLL_swscanf_s
@ varargs _snwscanf_s(wstr long wstr) NTDLL__snwscanf_s

# Windows 11 Rtl Sync/AVL/UMS, MUI/Locale/BootStatus, Process/Thread/Exception/Misc exports
@ stdcall RtlAvlInsertNodeEx(ptr ptr long ptr)
@ stdcall RtlAvlRemoveNode(ptr ptr)
@ stdcall RtlDeleteElementGenericTableAvlEx(ptr ptr)
@ stdcall RtlEnumerateGenericTableAvl(ptr long)
@ stdcall RtlEnumerateGenericTableLikeADirectory(ptr ptr ptr long ptr ptr ptr)
@ stdcall RtlGetElementGenericTableAvl(ptr long)
@ stdcall RtlInsertElementGenericTableFull(ptr ptr long ptr ptr long)
@ stdcall RtlInsertElementGenericTableFullAvl(ptr ptr long ptr ptr long)
@ stdcall RtlIsGenericTableEmptyAvl(ptr)
@ stdcall RtlLookupElementGenericTableFull(ptr ptr ptr ptr)
@ stdcall RtlLookupElementGenericTableFullAvl(ptr ptr ptr ptr)
@ stdcall RtlLookupFirstMatchingElementGenericTableAvl(ptr ptr ptr)
@ stdcall RtlBarrierForDelete(ptr long)
@ stdcall RtlCancelTimer(long long)
@ stdcall RtlDeleteTimerQueue(long)
@ stdcall RtlSetTimer(ptr ptr ptr ptr long long long) RtlCreateTimer
@ stdcall RtlCheckForOrphanedCriticalSections(long)
@ stdcall RtlEnableEarlyCriticalSectionEventCreation()
@ stdcall RtlQueryCriticalSectionOwner(long long)
@ stdcall RtlpNotOwnerCriticalSection(ptr)
@ stdcall RtlTryAcquirePebLock()
@ stdcall RtlTryConvertSRWLockSharedToExclusiveOrRelease(ptr)
@ stdcall RtlUpdateClonedCriticalSection(ptr)
@ stdcall RtlUpdateClonedSRWLock(ptr long)
@ stdcall RtlWakeAddressAllNoFence(ptr)
@ stdcall RtlWakeAddressSingleNoFence(ptr)
@ stdcall RtlDelayExecution(long ptr)
@ stdcall RtlLockCurrentThread()
@ stdcall RtlUnlockCurrentThread()
@ stdcall RtlGetIntegerAtom(wstr ptr)
@ stdcall RtlCompareExchangePointerMapping(ptr ptr ptr ptr)
@ stdcall RtlQueryPointerMapping(ptr ptr)
@ stdcall RtlRemovePointerMapping(ptr ptr)
@ stdcall RtlCompareExchangePropertyStore(ptr ptr ptr ptr)
@ stdcall RtlQueryPropertyStore(ptr ptr)
@ stdcall RtlRemovePropertyStore(ptr ptr)
@ stdcall -arch=win64 RtlCreateUmsCompletionList(ptr)
@ stdcall -arch=win64 RtlDeleteUmsCompletionList(ptr)
@ stdcall -arch=win64 RtlDequeueUmsCompletionListItems(ptr long ptr)
@ stdcall -arch=win64 RtlGetNextUmsListItem(ptr)
@ stdcall -arch=win64 RtlGetUmsCompletionListEvent(ptr ptr)
@ stdcall -arch=win64 RtlCreateUmsThreadContext(ptr)
@ stdcall -arch=win64 RtlDeleteUmsThreadContext(ptr)
@ stdcall -arch=win64 RtlEnterUmsSchedulingMode(ptr)
@ stdcall -arch=win64 RtlExecuteUmsThread(ptr)
@ stdcall -arch=win64 RtlGetCurrentUmsThread()
@ stdcall -arch=win64 RtlQueryUmsThreadInformation(ptr long ptr long ptr)
@ stdcall -arch=win64 RtlSetUmsThreadInformation(ptr long ptr long)
@ stdcall -arch=win64 RtlUmsThreadYield(ptr)
@ stdcall RtlCultureNameToLCID(ptr ptr)
@ stdcall RtlLCIDToCultureName(long ptr)
@ stdcall RtlGetParentLocaleName(wstr ptr long long)
@ stdcall RtlGetThreadLangIdByIndex(long long ptr long)
@ stdcall RtlGetUILanguageInfo(long wstr ptr ptr ptr)
@ stdcall RtlCleanUpTEBLangLists()
@ stdcall RtlRestoreThreadPreferredUILanguages(long)
@ stdcall RtlSetThreadPreferredUILanguages2(long wstr ptr ptr)
@ stdcall RtlpConvertCultureNamesToLCIDs(wstr ptr)
@ stdcall RtlpConvertLCIDsToCultureNames(ptr ptr)
@ stdcall RtlpGetLCIDFromLangInfoNode(ptr ptr ptr)
@ stdcall RtlpGetNameFromLangInfoNode(ptr ptr ptr)
@ stdcall RtlpGetSystemDefaultUILanguage(ptr long)
@ stdcall RtlpGetUserOrMachineUILanguage4NLS(long ptr ptr)
@ stdcall RtlpIsQualifiedLanguage(long wstr ptr)
@ stdcall RtlpLoadMachineUIByPolicy(ptr long ptr)
@ stdcall RtlpLoadUserUIByPolicy(ptr long ptr)
@ stdcall RtlpRefreshCachedUILanguage(wstr long)
@ stdcall RtlpSetInstallLanguage(long long)
@ stdcall RtlpSetPreferredUILanguages(long wstr ptr)
@ stdcall RtlpSetUserPreferredUILanguages(long wstr ptr)
@ stdcall RtlpVerifyAndCommitUILanguageSettings(ptr)
@ stdcall RtlpInitializeLangRegistryInfo(ptr)
@ stdcall RtlpCreateProcessRegistryInfo(ptr)
@ stdcall RtlpMuiFreeLangRegistryInfo(ptr)
@ stdcall RtlpMuiRegCreateRegistryInfo()
@ stdcall RtlpMuiRegFreeRegistryInfo(ptr long)
@ stdcall RtlpMuiRegLoadRegistryInfo(long ptr)
@ stdcall RtlpCleanupRegistryKeys()
@ stdcall RtlQueryRegistryValueWithFallback(long long ptr long ptr ptr ptr)
@ stdcall RtlCreateEnvironmentEx(ptr ptr long)
@ stdcall RtlSetEnvironmentStrings(ptr long)
@ stdcall RtlSetEnvironmentVar(ptr ptr long ptr long)
@ stdcall RtlSetDynamicTimeZoneInformation(ptr)
@ stdcall RtlpCheckDynamicTimeZoneInformation(ptr long)
@ stdcall RtlGetMultiTimePrecise(ptr long ptr)
@ stdcall RtlpTimeFieldsToTime(ptr ptr ptr)
@ stdcall RtlpTimeToTimeFields(ptr ptr ptr)
@ stdcall RtlConvertHostPerfCounterToPerfCounter(int64 int64 ptr)
@ stdcall RtlCreateBootStatusDataFile(ptr)
@ stdcall RtlLockBootStatusData(ptr)
@ stdcall RtlUnlockBootStatusData(long)
@ stdcall RtlGetSetBootStatusData(long long long ptr long ptr)
@ stdcall RtlRestoreBootStatusDefaults(long)
@ stdcall RtlRestoreSystemBootStatusDefaults()
@ stdcall RtlGetSystemBootStatus(long ptr long ptr)
@ stdcall RtlGetSystemBootStatusEx(ptr long long)
@ stdcall RtlSetSystemBootStatus(long ptr long ptr)
@ stdcall RtlSetSystemBootStatusEx(ptr long long)
@ stdcall RtlCheckPortableOperatingSystem(ptr)
@ stdcall RtlSetPortableOperatingSystem(long)
@ stdcall RtlCreateSystemVolumeInformationFolder(ptr)
@ stdcall RtlGetSystemGlobalData(long ptr long)
@ stdcall RtlAllocateActivationContextStack(ptr)
@ stdcall RtlFlsAllocEx(ptr long ptr)
@ stdcall RtlFlsGetValue2(long)
@ stdcall RtlTlsAlloc(ptr)
@ stdcall RtlTlsFree(long)
@ stdcall RtlTlsSetValue(long ptr)
@ stdcall RtlClearThreadWorkOnBehalfTicket()
@ stdcall RtlGetThreadWorkOnBehalfTicket(ptr ptr)
@ stdcall RtlSetThreadWorkOnBehalfTicket(ptr)
@ stdcall RtlQueryPriorityForWobTicket(ptr ptr)
@ stdcall RtlQueryQosForWobTicket(ptr long ptr)
@ stdcall RtlCloneUserProcess(long ptr ptr long ptr)
@ stdcall RtlCreateProcessParametersWithTemplate(ptr ptr long)
@ stdcall RtlCreateProcessReflection(long long ptr ptr long ptr)
@ stdcall RtlCreateUserProcessEx(ptr ptr ptr ptr long)
@ stdcall RtlEnableThreadProfiling(long long int64 ptr)
@ stdcall RtlDisableThreadProfiling(long)
@ stdcall RtlQueryThreadProfiling(long ptr)
@ stdcall RtlReadThreadProfilingData(long long ptr)
@ stdcall RtlGetActiveConsoleId()
@ stdcall RtlGetConsoleSessionForegroundProcessId()
@ stdcall RtlGetCurrentThreadPrimaryGroup()
@ stdcall RtlIsCurrentThreadAttachExempt()
@ stdcall RtlIsThreadWithinLoaderCallout()
@ stdcall RtlRegisterThreadWithCsrss()
@ cdecl RtlSetProcessIsCritical(long ptr long)
@ cdecl RtlSetThreadIsCritical(long ptr long)
@ stdcall RtlSetProcessPlaceholderCompatibilityMode(long)
@ stdcall RtlQueryThreadPlaceholderCompatibilityMode()
@ stdcall RtlSetThreadPlaceholderCompatibilityMode(long)
@ stdcall RtlSetProxiedProcessId(long)
@ stdcall RtlSetThreadPoolStartFunc(ptr ptr)
@ stdcall RtlSetThreadSubProcessTag(ptr)
@ stdcall RtlValidProcessProtection(long)
@ stdcall RtlKnownExceptionFilter(ptr)
@ stdcall RtlUnhandledExceptionFilter(ptr)
@ stdcall RtlUnhandledExceptionFilter2(ptr long)
@ stdcall RtlReportException(ptr ptr long)
@ stdcall RtlReportExceptionEx(ptr ptr long long long)
@ stdcall RtlReportSilentProcessExit(long long)
@ stdcall RtlWerpReportException(long long long ptr ptr ptr)
@ stdcall RtlRaiseCustomSystemEventTrigger(ptr)
@ stdcall RtlLogStackBackTrace()
@ stdcall RtlGetReturnAddressHijackTarget()
@ stdcall RtlGuardCheckLongJumpTarget(ptr long ptr)
@ stdcall RtlValidateUserCallTarget(ptr long)
@ stdcall RtlEncodeRemotePointer(long ptr ptr)
@ stdcall RtlDecodeRemotePointer(long ptr ptr)
@ stdcall RtlWow64CallFunction64(long long long long long long long)
@ stdcall RtlWow64GetEquivalentMachineCHPE(long)
@ stdcall RtlWow64LogMessageInEventLogger(long wstr long)
@ stdcall RtlpQueryProcessDebugInformationRemote(ptr)
@ stdcall -arch=win64 RtlCaptureContext2(ptr)
@ stdcall -arch=win64 RtlGetFunctionTableListHead()
@ stdcall -arch=win64 RtlPrepareForProcessCloning()
@ stdcall -arch=win64 RtlCompleteProcessCloning(long)
@ stdcall -arch=win64 RtlCreateUserFiberShadowStack(ptr long ptr)
@ stdcall -arch=win64 RtlFreeUserFiberShadowStack(ptr)
@ stdcall -arch=win64 RtlRaiseNoncontinuableException(ptr ptr)
@ stdcall -arch=win64 RtlRaiseExceptionForReturnAddressHijack()
@ stdcall -arch=win64 RtlWow64ChangeProcessState(long long long ptr)
@ stdcall -arch=win64 RtlWow64ChangeThreadState(long long long ptr)
@ stdcall -arch=win64 RtlWow64SuspendProcess(long)
@ stdcall -arch=win64 RtlpQueryProcessDebugInformationFromWow64(long ptr)
@ stdcall -arch=win64 RtlpWow64CtxFromAmd64(long ptr ptr)
@ stdcall -arch=win64 RtlpWow64GetContextOnAmd64(long ptr)
@ stdcall -arch=win64 RtlpWow64SetContextOnAmd64(long ptr)
@ stdcall -arch=i386 NtWow64CallFunction64(long long long long long long long) RtlWow64CallFunction64
@ stdcall -arch=i386 ZwWow64CallFunction64(long long long long long long long) RtlWow64CallFunction64
@ stdcall -arch=i386 NtWow64GetCurrentProcessorNumber()
@ stdcall -arch=i386 ZwWow64GetCurrentProcessorNumber() NtWow64GetCurrentProcessorNumber
@ stdcall -arch=i386 NtWow64GetCurrentProcessorNumberEx(ptr)
@ stdcall -arch=i386 ZwWow64GetCurrentProcessorNumberEx(ptr) NtWow64GetCurrentProcessorNumberEx
@ stdcall -arch=i386 NtWow64DebuggerCall(long long long long long)
@ stdcall -arch=i386 ZwWow64DebuggerCall(long long long long long) NtWow64DebuggerCall
@ stdcall RtlTraceDatabaseCreate(long long long long ptr)
@ stdcall RtlTraceDatabaseDestroy(ptr)
@ stdcall RtlTraceDatabaseAdd(ptr long ptr ptr)
@ stdcall RtlTraceDatabaseFind(ptr long ptr ptr)
@ stdcall RtlTraceDatabaseEnumerate(ptr ptr ptr)
@ stdcall RtlTraceDatabaseLock(ptr)
@ stdcall RtlTraceDatabaseUnlock(ptr)
@ stdcall RtlTraceDatabaseValidate(ptr)
@ stdcall RtlCommitDebugInfo(ptr long)
@ stdcall RtlDeCommitDebugInfo(ptr ptr long)
@ stdcall RtlSetProcessDebugInformation(long long ptr)
@ stdcall RtlComputePrivatizedDllName_U(ptr ptr ptr)
@ stdcall RtlGetImageFileMachines(wstr ptr)
@ stdcall RtlImageNtHeaderEx(long ptr int64 ptr)
@ stdcall RtlQueryImageMitigationPolicy(wstr long long ptr long)
@ stdcall RtlSetImageMitigationPolicy(wstr long long ptr long)
@ stdcall RtlQueryModuleInformation(ptr long ptr)
@ stdcall RtlLockModuleSection(ptr)
@ stdcall RtlUnlockModuleSection(ptr)
@ stdcall RtlInitializeCorrelationVector(ptr long ptr)
@ stdcall RtlIncrementCorrelationVector(ptr)
@ stdcall RtlExtendCorrelationVector(ptr)
@ stdcall RtlValidateCorrelationVector(ptr)
@ stdcall RtlIsPartialPlaceholder(long long)
@ stdcall RtlIsCloudFilesPlaceholder(long long)
@ stdcall RtlIsPartialPlaceholderFileHandle(long ptr)
@ stdcall RtlIsPartialPlaceholderFileInfo(ptr long ptr)
@ stdcall RtlIsNonEmptyDirectoryReparsePointAllowed(long)
@ stdcall RtlApplicationVerifierStop(long str long str long str long str long str)
@ stdcall RtlCompareAltitudes(ptr ptr)
@ stdcall RtlConnectToSm(ptr long long ptr)
@ stdcall RtlSendMsgToSm(long ptr)
@ stdcall RtlFindClosestEncodableLength(int64 ptr)
@ stdcall RtlGetSessionProperties(long ptr)
@ stdcall RtlIsApiSetImplemented(str)
@ stdcall RtlIsMultiSessionSku()
@ stdcall RtlIsMultiUsersInSessionSku()
@ stdcall RtlQueryElevationFlags(ptr)
@ stdcall RtlQueryResourcePolicy(long long ptr long)
@ stdcall RtlQueryValidationRunlevel(ptr)
@ stdcall RtlSwitchedVVI(ptr long int64)
@ stdcall -ret64 RtlUdiv128(int64 int64 int64 ptr)
@ stdcall RtlXSave(ptr int64)
@ stdcall RtlXRestore(ptr int64)
