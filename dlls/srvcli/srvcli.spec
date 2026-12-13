@ stub I_NetDfsGetVersion
@ stub I_NetServerSetServiceBits
@ stub I_NetServerSetServiceBitsEx
@ stub LocalAliasGet
@ stub LocalFileClose
@ stub LocalFileEnum
@ stub LocalFileEnumEx
@ stub LocalFileGetInfo
@ stub LocalFileGetInfoEx
@ stub LocalServerCertificateMappingAdd
@ stub LocalServerCertificateMappingEnum
@ stub LocalServerCertificateMappingGet
@ stub LocalServerCertificateMappingRemove
@ stub LocalSessionDel
@ stub LocalSessionEnum
@ stub LocalSessionEnumEx
@ stub LocalSessionGetInfo
@ stub LocalSessionGetInfoEx
@ stub LocalShareAdd
@ stub LocalShareDelEx
@ stub LocalShareEnum
@ stub LocalShareEnumEx
@ stub LocalShareGetInfo
@ stub LocalShareGetInfoEx
@ stub LocalShareSetInfo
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
@ stub NetServerStatisticsGet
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
@ stub NetpsNameCanonicalize
@ stub NetpsNameCompare
@ stub NetpsNameValidate
@ stub NetpsPathCanonicalize
@ stub NetpsPathCompare
@ stub NetpsPathType
