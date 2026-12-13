@ stdcall BindImage(str str str)
@ stdcall BindImageEx(long str str str ptr)
@ stdcall CheckSumMappedFile(ptr long ptr ptr)
@ stdcall -import EnumerateLoadedModules64(long ptr ptr)
@ stdcall -import EnumerateLoadedModules(long ptr ptr)
@ stdcall -import EnumerateLoadedModulesEx(long ptr ptr)
@ stdcall -import EnumerateLoadedModulesExW(long ptr ptr)
@ stdcall -import EnumerateLoadedModulesW64(long ptr ptr)
@ stdcall -import FindDebugInfoFile(str str ptr)
@ stdcall -import FindDebugInfoFileEx(str str ptr ptr ptr)
@ stdcall -import FindExecutableImage(str str str)
@ stdcall -import FindExecutableImageEx(str str ptr ptr ptr)
@ stdcall FindFileInPath(long str str ptr long long long ptr) dbghelp.FindFileInPath
@ stdcall FindFileInSearchPath(long str str long long long ptr) dbghelp.FindFileInSearchPath
@ stdcall GetImageConfigInformation(ptr ptr)
@ stdcall GetImageUnusedHeaderBytes(ptr ptr)
@ stdcall -import GetTimestampForLoadedLibrary(long)
@ stdcall ImageAddCertificate(long ptr ptr)
@ stdcall -import ImageDirectoryEntryToData(ptr long long ptr)
@ stdcall -import ImageDirectoryEntryToDataEx(ptr long long ptr ptr)
@ stdcall ImageEnumerateCertificates(long long ptr ptr long)
@ stdcall ImageGetCertificateData(long long ptr ptr)
@ stdcall ImageGetCertificateHeader(long long ptr)
@ stdcall ImageGetDigestStream(long long ptr long)
@ stdcall ImageLoad(str str)
@ stdcall -import ImageNtHeader(ptr) RtlImageNtHeader
@ stdcall ImageRemoveCertificate(long long)
@ stdcall -import ImageRvaToSection(ptr ptr long) RtlImageRvaToSection
@ stdcall -import ImageRvaToVa(ptr ptr long ptr) RtlImageRvaToVa
@ stdcall ImageUnload(ptr)
@ stdcall -import ImagehlpApiVersion()
@ stdcall -import ImagehlpApiVersionEx(ptr)
@ stdcall -import MakeSureDirectoryPathExists(str)
@ stdcall MapAndLoad(str str ptr long long)
@ stdcall -import -arch=win32 MapDebugInformation(long str str long)
@ stdcall MapFileAndCheckSumA(str ptr ptr)
@ stdcall MapFileAndCheckSumW(wstr ptr ptr)
@ stub  MarkImageAsRunFromSwap
@ stdcall ReBaseImage(str str long long long long ptr ptr ptr ptr long)
@ stdcall ReBaseImage64(str str long long long long ptr ptr ptr ptr long)
@ stdcall RemovePrivateCvSymbolic(ptr ptr ptr)
@ stdcall RemovePrivateCvSymbolicEx(ptr long ptr ptr)
@ stdcall RemoveRelocations(ptr)
@ stdcall -import SearchTreeForFile(str str ptr)
@ stdcall SetImageConfigInformation(ptr ptr)
@ stdcall SplitSymbols(str str str long)
@ stdcall -import StackWalk64(long long long ptr ptr ptr ptr ptr ptr)
@ stdcall -import StackWalk(long long long ptr ptr ptr ptr ptr ptr)
@ stdcall -import StackWalkEx(long long long ptr ptr ptr ptr ptr ptr long)
@ stdcall -import SymAddrIncludeInlineTrace(long int64)
@ stdcall -import SymCleanup(long)
@ stdcall -import SymEnumSourceFiles(ptr int64 str ptr ptr)
@ stdcall SymEnumSym(ptr int64 ptr ptr) dbghelp.SymEnumSym
@ stdcall -import SymEnumSymbols(ptr int64 str ptr ptr)
@ stdcall -import SymEnumTypes(ptr int64 ptr ptr)
@ stdcall -import SymEnumTypesByName(ptr int64 str ptr ptr)
@ stdcall -import SymEnumTypesByNameW(ptr int64 wstr ptr ptr)
@ stdcall -import SymEnumTypesW(ptr int64 ptr ptr)
@ stdcall -import SymEnumerateModules64(long ptr ptr)
@ stdcall -import SymEnumerateModules(long ptr ptr)
@ stdcall -import SymEnumerateSymbols64(long int64 ptr ptr)
@ stdcall -import SymEnumerateSymbols(long ptr ptr ptr)
@ stdcall SymEnumerateSymbolsW64(long int64 ptr ptr) dbghelp.SymEnumerateSymbolsW64
@ stdcall -arch=win32 SymEnumerateSymbolsW(long long ptr ptr) dbghelp.SymEnumerateSymbolsW
@ stdcall -arch=win64 SymEnumerateSymbolsW(long int64 ptr ptr) dbghelp.SymEnumerateSymbolsW64
@ stdcall -import SymFindFileInPath(long str str ptr long long long ptr ptr ptr)
@ stdcall -import SymFindFileInPathW(long wstr wstr ptr long long long ptr ptr ptr)
@ stdcall -import SymFromAddr(ptr int64 ptr ptr)
@ stdcall -import SymFromInlineContext(long int64 long ptr ptr)
@ stdcall -import SymFromInlineContextW(long int64 long ptr ptr)
@ stdcall -import SymFromName(long str ptr)
@ stdcall -import SymFunctionTableAccess64(long int64)
@ stdcall -import SymFunctionTableAccess(long ptr)
@ stdcall -import SymGetExtendedOption(long)
@ stdcall -import SymGetLineFromAddr64(long int64 ptr ptr)
@ stdcall -import SymGetLineFromAddr(long ptr ptr ptr)
@ stdcall -import SymGetLineFromInlineContext(long int64 long int64 ptr ptr)
@ stdcall -import SymGetLineFromInlineContextW(long int64 long int64 ptr ptr)
@ stdcall -import SymGetLineFromName64(long str str long ptr ptr)
@ stdcall -import SymGetLineFromName(long str str long ptr ptr)
@ stdcall -import SymGetLineNext64(long ptr)
@ stdcall -import SymGetLineNext(long ptr)
@ stdcall -import SymGetLinePrev64(long ptr)
@ stdcall -import SymGetLinePrev(long ptr)
@ stdcall -import SymGetModuleBase64(long int64)
@ stdcall -import SymGetModuleBase(long ptr)
@ stdcall -import SymGetModuleInfo64(long int64 ptr)
@ stdcall -import SymGetModuleInfo(long ptr ptr)
@ stdcall -import SymGetModuleInfoW64(long int64 ptr)
@ stdcall -import SymGetModuleInfoW(long ptr ptr)
@ stdcall -import SymGetOptions()
@ stdcall -import SymGetSearchPath(long ptr long)
@ stdcall -import SymGetSourceFileTokenW(ptr int64 wstr ptr ptr)
@ stdcall -import SymGetSymFromAddr64(long int64 ptr ptr)
@ stdcall -import SymGetSymFromAddr(long ptr ptr ptr)
@ stdcall -import SymGetSymFromName64(long str ptr)
@ stdcall -import SymGetSymFromName(long str ptr)
@ stdcall -import SymGetSymNext64(long ptr)
@ stdcall -import SymGetSymNext(long ptr)
@ stdcall -import SymGetSymPrev64(long ptr)
@ stdcall -import SymGetSymPrev(long ptr)
@ stdcall -import SymGetTypeFromName(ptr int64 str ptr)
@ stdcall -import SymGetTypeInfo(ptr int64 long long ptr)
@ stdcall -import SymInitialize(long str long)
@ stdcall -import SymLoadModule64(long long str str int64 long)
@ stdcall -import SymLoadModule(long long str str ptr long)
@ stdcall -import SymMatchFileName(str str ptr ptr)
@ stdcall -import SymMatchFileNameW(wstr wstr ptr ptr)
@ stdcall -import SymMatchString(str str long)
@ stdcall -import SymMatchStringA(str str long)
@ stdcall -import SymMatchStringW(wstr wstr long)
@ stdcall -import SymQueryInlineTrace(long int64 long int64 int64 ptr ptr)
@ stdcall -import SymRegisterCallback64(long ptr int64)
@ stdcall -import SymRegisterCallback(long ptr ptr)
@ stdcall -import SymRegisterFunctionEntryCallback64(ptr ptr int64)
@ stdcall -import SymRegisterFunctionEntryCallback(ptr ptr ptr)
@ stdcall -import SymSetContext(long ptr ptr)
@ stdcall -import SymSetExtendedOption(long long)
@ stdcall -import SymSetOptions(long)
@ stdcall -import SymSetScopeFromAddr(ptr int64)
@ stdcall -import SymSetScopeFromIndex(ptr int64 long)
@ stdcall -import SymSetScopeFromInlineContext(ptr int64 long)
@ stdcall -import SymSetSearchPath(long str)
@ stdcall -import SymSrvGetFileIndexes(str ptr ptr ptr long)
@ stdcall -import SymSrvGetFileIndexesW(wstr ptr ptr ptr long)
@ stdcall -import SymUnDName64(ptr str long)
@ stdcall -import SymUnDName(ptr str long)
@ stdcall -import SymUnloadModule64(long int64)
@ stdcall -import SymUnloadModule(long ptr)
@ stdcall TouchFileTimes(long ptr)
@ stdcall -import UnDecorateSymbolName(str str long long)
@ stdcall UnMapAndLoad(ptr)
@ stdcall -import -arch=win32 UnmapDebugInformation(ptr)
@ stdcall UpdateDebugInfoFile(str str str ptr)
@ stdcall UpdateDebugInfoFileEx(str str str ptr long)
@ stdcall GetSymLoadError() dbghelp.GetSymLoadError
@ stdcall ImageGetCertificateDataEx(long long ptr ptr ptr)
@ stdcall IsBufferCleanOfInvalidMarkers(ptr long long)
@ stdcall RemoveInvalidModuleList(ptr) dbghelp.RemoveInvalidModuleList
@ stdcall ReportSymbolLoadSummary(ptr wstr ptr) dbghelp.ReportSymbolLoadSummary
@ stdcall SetCheckUserInterruptShared(ptr) dbghelp.SetCheckUserInterruptShared
@ stdcall SetSymLoadError(long) dbghelp.SetSymLoadError
@ stdcall StackWalk2(long long long ptr ptr ptr ptr ptr ptr ptr long) dbghelp.StackWalk2
@ stdcall SymAllocDiaString(wstr) dbghelp.SymAllocDiaString
@ stdcall SymCompareInlineTrace(ptr int64 long int64 int64 int64) dbghelp.SymCompareInlineTrace
@ stdcall SymEnumSymbolsEx(ptr int64 str ptr ptr long) dbghelp.SymEnumSymbolsEx
@ stdcall SymEnumSymbolsExW(ptr int64 wstr ptr ptr long) dbghelp.SymEnumSymbolsExW
@ stdcall SymEnumSymbolsForAddr(ptr int64 ptr ptr) dbghelp.SymEnumSymbolsForAddr
@ stdcall SymFreeDiaString(wstr) dbghelp.SymFreeDiaString
@ stdcall SymFunctionTableAccess64AccessRoutines(ptr int64 ptr ptr) dbghelp.SymFunctionTableAccess64AccessRoutines
@ stdcall SymGetDiaSession(ptr int64 ptr) dbghelp.SymGetDiaSession
@ stdcall SymGetDiaSource(ptr int64 ptr) dbghelp.SymGetDiaSource
@ stdcall SymGetParentWindow(ptr) dbghelp.SymGetParentWindow
@ stdcall SymGetSourceFileChecksumW(ptr int64 wstr ptr ptr long ptr) dbghelp.SymGetSourceFileChecksumW
@ stdcall SymGetSourceFileFromTokenByTokenName(ptr ptr str str ptr long) dbghelp.SymGetSourceFileFromTokenByTokenName
@ stdcall SymGetSourceFileFromTokenByTokenNameW(ptr ptr wstr wstr ptr long) dbghelp.SymGetSourceFileFromTokenByTokenNameW
@ stdcall SymGetSourceFileFromTokenW(ptr ptr wstr ptr long) dbghelp.SymGetSourceFileFromTokenW
@ stdcall SymGetSourceFileTokenByTokenName(ptr int64 str str str ptr ptr) dbghelp.SymGetSourceFileTokenByTokenName
@ stdcall SymGetSourceFileTokenByTokenNameW(ptr int64 wstr wstr wstr ptr ptr) dbghelp.SymGetSourceFileTokenByTokenNameW
@ stdcall SymGetSourceVarFromTokenW(ptr ptr wstr wstr ptr long) dbghelp.SymGetSourceVarFromTokenW
@ stdcall SymGetSymbolFile(ptr str str long ptr long ptr long) dbghelp.SymGetSymbolFile
@ stdcall SymGetSymbolFileW(ptr wstr wstr long ptr long ptr long) dbghelp.SymGetSymbolFileW
@ stdcall SymGetTypeFromNameW(ptr int64 wstr ptr) dbghelp.SymGetTypeFromNameW
@ stdcall SymGetTypeInfoEx(ptr int64 ptr) dbghelp.SymGetTypeInfoEx
@ stdcall SymRegisterGetSourcePathPartCallback(ptr ptr) dbghelp.SymRegisterGetSourcePathPartCallback
@ stdcall SymRegisterSourceFileUrlListCallback(ptr ptr) dbghelp.SymRegisterSourceFileUrlListCallback
@ stdcall SymSetDiaSession(ptr int64 ptr) dbghelp.SymSetDiaSession
@ stdcall SymSetServiceManager(ptr ptr) dbghelp.SymSetServiceManager
@ stdcall SymSrvGetFileIndexString(ptr str str ptr long long) dbghelp.SymSrvGetFileIndexString
@ stdcall SymSrvGetFileIndexStringW(ptr wstr wstr ptr long long) dbghelp.SymSrvGetFileIndexStringW
