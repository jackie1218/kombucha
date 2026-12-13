@ stdcall I_NetDfsGetVersion(wstr ptr)
@ stdcall I_NetServerSetServiceBits(wstr wstr long long)
@ stdcall I_NetServerSetServiceBitsEx(wstr wstr wstr long long long)
@ stdcall LocalAliasGet(ptr ptr)
@ stdcall LocalFileClose(ptr long long)
@ stdcall LocalFileEnum(ptr wstr wstr long ptr long ptr ptr ptr)
@ stdcall LocalFileEnumEx(ptr wstr wstr long ptr long ptr ptr ptr ptr)
@ stdcall LocalFileGetInfo(ptr long long ptr)
@ stdcall LocalFileGetInfoEx(ptr long long ptr ptr)
@ stdcall LocalServerAlternativePortEnum(ptr ptr)
@ stdcall LocalServerAlternativePortUpdate(ptr ptr)
@ stdcall LocalServerCertificateMappingAceAdd(ptr ptr ptr)
@ stdcall LocalServerCertificateMappingAceRemove(ptr ptr ptr)
@ stdcall LocalServerCertificateMappingAdd(ptr long ptr)
@ stdcall LocalServerCertificateMappingEnum(ptr long ptr long ptr ptr)
@ stdcall LocalServerCertificateMappingGet(ptr wstr wstr long ptr ptr ptr)
@ stdcall LocalServerCertificateMappingModify(ptr long ptr)
@ stdcall LocalServerCertificateMappingRemove(ptr wstr wstr)
@ stdcall LocalServerSmbDirectModuleControl(ptr ptr)
@ stdcall LocalSessionDel(ptr wstr wstr)
@ stdcall LocalSessionEnum(ptr wstr wstr long ptr long ptr ptr)
@ stdcall LocalSessionEnumEx(ptr wstr wstr long ptr long ptr ptr ptr)
@ stdcall LocalSessionGetInfo(ptr wstr wstr ptr)
@ stdcall LocalSessionGetInfoEx(ptr wstr wstr ptr ptr)
@ stdcall LocalShareAdd(ptr long ptr ptr ptr)
@ stdcall LocalShareDelEx(ptr ptr)
@ stdcall LocalShareEnum(ptr long ptr ptr)
@ stdcall LocalShareEnumEx(ptr long ptr ptr ptr)
@ stdcall LocalShareGetInfo(ptr wstr long ptr)
@ stdcall LocalShareGetInfoEx(ptr wstr long ptr ptr)
@ stdcall LocalShareSetInfo(ptr ptr)
@ stdcall NetConnectionEnum(wstr wstr long ptr long ptr ptr ptr) netapi32.NetConnectionEnum
@ stdcall NetFileClose(wstr long) netapi32.NetFileClose
@ stdcall NetFileEnum(wstr wstr wstr long ptr long ptr ptr ptr) netapi32.NetFileEnum
@ stdcall NetFileGetInfo(wstr long long ptr) netapi32.NetFileGetInfo
@ stdcall NetRemoteTOD(wstr ptr) netapi32.NetRemoteTOD
@ stdcall NetServerAliasAdd(wstr long ptr) netapi32.NetServerAliasAdd
@ stdcall NetServerAliasDel(wstr long ptr) netapi32.NetServerAliasDel
@ stdcall NetServerAliasEnum(wstr long ptr long ptr ptr ptr) netapi32.NetServerAliasEnum
@ stdcall NetServerComputerNameAdd(wstr wstr wstr) netapi32.NetServerComputerNameAdd
@ stdcall NetServerComputerNameDel(wstr wstr) netapi32.NetServerComputerNameDel
@ stdcall NetServerDiskEnum(wstr long ptr long ptr ptr ptr) netapi32.NetServerDiskEnum
@ stdcall NetServerGetInfo(wstr long ptr) netapi32.NetServerGetInfo
@ stdcall NetServerSetInfo(wstr long ptr ptr) netapi32.NetServerSetInfo
@ stdcall NetServerStatisticsGet(wstr long long ptr)
@ stdcall NetServerTransportAdd(wstr long ptr) netapi32.NetServerTransportAdd
@ stdcall NetServerTransportAddEx(wstr long ptr) netapi32.NetServerTransportAddEx
@ stdcall NetServerTransportDel(wstr long ptr) netapi32.NetServerTransportDel
@ stdcall NetServerTransportEnum(wstr long ptr long ptr ptr ptr) netapi32.NetServerTransportEnum
@ stdcall NetSessionDel(wstr wstr wstr) netapi32.NetSessionDel
@ stdcall NetSessionEnum(wstr wstr wstr long ptr long ptr ptr ptr) netapi32.NetSessionEnum
@ stdcall NetSessionGetInfo(wstr wstr wstr long ptr) netapi32.NetSessionGetInfo
@ stdcall NetShareAdd(wstr long ptr ptr) netapi32.NetShareAdd
@ stdcall NetShareCheck(wstr wstr ptr) netapi32.NetShareCheck
@ stdcall NetShareDel(wstr wstr long) netapi32.NetShareDel
@ stdcall NetShareDelEx(wstr long ptr) netapi32.NetShareDelEx
@ stdcall NetShareDelSticky(wstr wstr long) netapi32.NetShareDelSticky
@ stdcall NetShareEnum(wstr long ptr long ptr ptr ptr) netapi32.NetShareEnum
@ stdcall NetShareEnumSticky(wstr long ptr long ptr ptr ptr) netapi32.NetShareEnumSticky
@ stdcall NetShareGetInfo(wstr wstr long ptr) netapi32.NetShareGetInfo
@ stdcall NetShareSetInfo(wstr wstr long ptr ptr) netapi32.NetShareSetInfo
@ stdcall NetpsNameCanonicalize(wstr wstr ptr long long long)
@ stdcall NetpsNameCompare(wstr wstr wstr long long)
@ stdcall NetpsNameValidate(wstr wstr long long)
@ stdcall NetpsPathCanonicalize(wstr wstr ptr long wstr ptr long)
@ stdcall NetpsPathCompare(wstr wstr wstr long long)
@ stdcall NetpsPathType(wstr wstr ptr long)
