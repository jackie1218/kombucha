@ stdcall DavGetHTTPFromUNCPath(wstr ptr ptr)
@ stdcall DavGetUNCFromHTTPPath(wstr ptr ptr)
@ stdcall DsAddressToSiteNamesA(str long ptr ptr) logoncli.DsAddressToSiteNamesA
@ stdcall DsAddressToSiteNamesExA(str long ptr ptr ptr) logoncli.DsAddressToSiteNamesExA
@ stdcall DsAddressToSiteNamesExW(wstr long ptr ptr ptr) logoncli.DsAddressToSiteNamesExW
@ stdcall DsAddressToSiteNamesW(wstr long ptr ptr) logoncli.DsAddressToSiteNamesW
@ stdcall DsDeregisterDnsHostRecordsA(str str ptr ptr str) logoncli.DsDeregisterDnsHostRecordsA
@ stdcall DsDeregisterDnsHostRecordsW(wstr wstr ptr ptr wstr) logoncli.DsDeregisterDnsHostRecordsW
@ stdcall DsEnumerateDomainTrustsA(str long ptr ptr) logoncli.DsEnumerateDomainTrustsA
@ stdcall DsEnumerateDomainTrustsW(wstr long ptr ptr) logoncli.DsEnumerateDomainTrustsW
@ stdcall DsGetDcCloseW(ptr) logoncli.DsGetDcCloseW
@ stdcall DsGetDcNameA(str str ptr str long ptr) logoncli.DsGetDcNameA
@ stdcall DsGetDcNameW(wstr wstr ptr wstr long ptr) logoncli.DsGetDcNameW
@ stdcall DsGetDcNameWithAccountA(str str long str ptr str long ptr) logoncli.DsGetDcNameWithAccountA
@ stdcall DsGetDcNameWithAccountW(wstr wstr long wstr ptr wstr long ptr) logoncli.DsGetDcNameWithAccountW
@ stdcall DsGetDcNextA(ptr ptr ptr ptr) logoncli.DsGetDcNextA
@ stdcall DsGetDcNextW(ptr ptr ptr ptr) logoncli.DsGetDcNextW
@ stdcall DsGetDcOpenA(str long str ptr str long ptr) logoncli.DsGetDcOpenA
@ stdcall DsGetDcOpenW(wstr long wstr ptr wstr long ptr) logoncli.DsGetDcOpenW
@ stdcall DsGetDcSiteCoverageA(str ptr ptr) logoncli.DsGetDcSiteCoverageA
@ stdcall DsGetDcSiteCoverageW(wstr ptr ptr) logoncli.DsGetDcSiteCoverageW
@ stdcall DsGetForestTrustInformationW(wstr wstr long ptr) logoncli.DsGetForestTrustInformationW
@ stdcall DsGetSiteNameA(str ptr) logoncli.DsGetSiteNameA
@ stdcall DsGetSiteNameW(wstr ptr) logoncli.DsGetSiteNameW
@ stdcall DsMergeForestTrustInformationW(wstr ptr ptr ptr) logoncli.DsMergeForestTrustInformationW
@ stdcall DsRoleFreeMemory(ptr) dsrole.DsRoleFreeMemory
@ stdcall DsRoleGetPrimaryDomainInformation(wstr long ptr) dsrole.DsRoleGetPrimaryDomainInformation
@ stdcall DsValidateSubnetNameA(str) logoncli.DsValidateSubnetNameA
@ stdcall DsValidateSubnetNameW(wstr) logoncli.DsValidateSubnetNameW
@ stub I_BrowserDebugCall
@ stub I_BrowserDebugTrace
@ stdcall I_BrowserQueryEmulatedDomains(wstr ptr ptr)
@ stub I_BrowserQueryOtherDomains
@ stub I_BrowserQueryStatistics
@ stub I_BrowserResetNetlogonState
@ stub I_BrowserResetStatistics
@ stub I_BrowserServerEnum
@ stdcall I_BrowserSetNetlogonState(wstr wstr wstr long)
@ stdcall I_DsUpdateReadOnlyServerDnsRecords(wstr wstr wstr long ptr long ptr) logoncli.I_DsUpdateReadOnlyServerDnsRecords
@ stdcall I_NetAccountDeltas(wstr wstr ptr ptr ptr long long long ptr ptr ptr ptr) logoncli.I_NetAccountDeltas
@ stdcall I_NetAccountSync(wstr wstr ptr ptr ptr long long ptr ptr ptr ptr ptr) logoncli.I_NetAccountSync
@ stdcall I_NetChainSetClientAttributes(wstr wstr wstr ptr ptr long ptr ptr ptr) logoncli.I_NetChainSetClientAttributes
@ stdcall I_NetChainSetClientAttributes2(wstr wstr wstr ptr ptr long ptr ptr ptr) logoncli.I_NetChainSetClientAttributes2
@ stdcall I_NetDatabaseDeltas(wstr wstr ptr ptr long ptr long ptr) logoncli.I_NetDatabaseDeltas
@ stdcall I_NetDatabaseRedo(wstr wstr ptr ptr ptr long ptr) logoncli.I_NetDatabaseRedo
@ stdcall I_NetDatabaseSync2(wstr wstr ptr ptr long long ptr long ptr) logoncli.I_NetDatabaseSync2
@ stdcall I_NetDatabaseSync(wstr wstr ptr ptr long ptr long ptr) logoncli.I_NetDatabaseSync
@ stub I_NetDfsCreateExitPoint
@ stub I_NetDfsCreateLocalPartition
@ stub I_NetDfsDeleteExitPoint
@ stub I_NetDfsDeleteLocalPartition
@ stub I_NetDfsFixLocalVolume
@ stub I_NetDfsGetVersion
@ stub I_NetDfsIsThisADomainName
@ stub I_NetDfsModifyPrefix
@ stub I_NetDfsSetLocalVolumeState
@ stub I_NetDfsSetServerInfo
@ stdcall I_NetGetDCList(wstr wstr ptr ptr) logoncli.I_NetGetDCList
@ stdcall I_NetGetForestTrustInformation(wstr wstr ptr ptr long ptr) logoncli.I_NetGetForestTrustInformation
@ stub I_NetListCanonicalize
@ stub I_NetListTraverse
@ stdcall I_NetLogonControl2(wstr long long ptr ptr) logoncli.I_NetLogonControl2
@ stdcall I_NetLogonControl(wstr long long ptr) logoncli.I_NetLogonControl
@ stdcall I_NetLogonGetDomainInfo(wstr wstr ptr ptr long ptr ptr) logoncli.I_NetLogonGetDomainInfo
@ stdcall I_NetLogonSamLogoff(wstr wstr ptr ptr long ptr) logoncli.I_NetLogonSamLogoff
@ stdcall I_NetLogonSamLogon(wstr wstr ptr ptr long ptr long ptr ptr) logoncli.I_NetLogonSamLogon
@ stdcall I_NetLogonSamLogonEx(wstr wstr long ptr long ptr ptr ptr ptr ptr) logoncli.I_NetLogonSamLogonEx
@ stdcall I_NetLogonSamLogonWithFlags(wstr wstr ptr ptr long ptr long ptr ptr ptr) logoncli.I_NetLogonSamLogonWithFlags
@ stdcall I_NetLogonSendToSam(wstr wstr ptr ptr ptr long) logoncli.I_NetLogonSendToSam
@ stdcall I_NetLogonUasLogoff(wstr wstr ptr) logoncli.I_NetLogonUasLogoff
@ stdcall I_NetLogonUasLogon(wstr wstr ptr) logoncli.I_NetLogonUasLogon
@ stub I_NetNameCanonicalize
@ stdcall I_NetNameCompare(ptr wstr wstr ptr ptr)
@ stdcall I_NetNameValidate(ptr wstr ptr ptr)
@ stub I_NetPathCanonicalize
@ stub I_NetPathCompare
@ stub I_NetPathType
@ stdcall I_NetServerAuthenticate2(wstr wstr long wstr ptr ptr ptr) logoncli.I_NetServerAuthenticate2
@ stdcall I_NetServerAuthenticate3(wstr wstr long wstr ptr ptr ptr ptr) logoncli.I_NetServerAuthenticate3
@ stdcall I_NetServerAuthenticate(wstr wstr long wstr ptr ptr) logoncli.I_NetServerAuthenticate
@ stdcall I_NetServerAuthenticateKerberos(wstr wstr long wstr ptr ptr) logoncli.I_NetServerAuthenticateKerberos
@ stdcall I_NetServerGetTrustInfo(wstr wstr long wstr ptr ptr ptr ptr ptr) logoncli.I_NetServerGetTrustInfo
@ stdcall I_NetServerPasswordGet(wstr wstr long wstr ptr ptr ptr) logoncli.I_NetServerPasswordGet
@ stdcall I_NetServerPasswordSet2(wstr wstr long wstr ptr ptr ptr) logoncli.I_NetServerPasswordSet2
@ stdcall I_NetServerPasswordSet(wstr wstr long wstr ptr ptr ptr) logoncli.I_NetServerPasswordSet
@ stdcall I_NetServerReqChallenge(wstr wstr ptr ptr) logoncli.I_NetServerReqChallenge
@ stub I_NetServerSetServiceBits
@ stub I_NetServerSetServiceBitsEx
@ stdcall I_NetServerTrustPasswordsGet(wstr wstr long wstr ptr ptr ptr ptr) logoncli.I_NetServerTrustPasswordsGet
@ stdcall I_NetlogonComputeClientDigest(wstr wstr ptr long ptr ptr) logoncli.I_NetlogonComputeClientDigest
@ stdcall I_NetlogonComputeServerDigest(wstr wstr ptr long ptr ptr) logoncli.I_NetlogonComputeServerDigest
@ stdcall NetAddServiceAccount(wstr wstr wstr long) logoncli.NetAddServiceAccount
@ stub NetAlertRaise
@ stub NetAlertRaiseEx
@ stdcall NetApiBufferAllocate(long ptr) netutils.NetApiBufferAllocate
@ stdcall NetApiBufferFree(ptr) netutils.NetApiBufferFree
@ stdcall NetApiBufferReallocate(ptr long ptr) netutils.NetApiBufferReallocate
@ stdcall NetApiBufferSize(ptr ptr) netutils.NetApiBufferSize
@ stub NetAuditClear
@ stub NetAuditRead
@ stub NetAuditWrite
@ stub NetBrowserStatisticsGet
@ stub NetConfigGet
@ stub NetConfigGetAll
@ stub NetConfigSet
@ stub NetConnectionEnum
@ stub NetDfsAdd
@ stub NetDfsEnum
@ stub NetDfsGetInfo
@ stub NetDfsManagerGetConfigInfo
@ stub NetDfsMove
@ stub NetDfsRemove
@ stub NetDfsRename
@ stub NetDfsSetInfo
@ stdcall NetEnumerateServiceAccounts(wstr long ptr ptr) logoncli.NetEnumerateServiceAccounts
@ stdcall NetEnumerateTrustedDomains(wstr ptr) logoncli.NetEnumerateTrustedDomains
@ stub NetErrorLogClear
@ stub NetErrorLogRead
@ stub NetErrorLogWrite
@ stub NetFileClose
@ stdcall NetFileEnum(wstr wstr wstr long ptr long ptr ptr ptr)
@ stub NetFileGetInfo
@ stdcall NetFreeAadJoinInformation(ptr)
@ stdcall NetGetAadJoinInformation(wstr ptr)
@ stdcall NetGetAnyDCName(wstr wstr ptr) logoncli.NetGetAnyDCName
@ stdcall NetGetDCName(wstr wstr ptr) logoncli.NetGetDCName
@ stdcall NetGetDisplayInformationIndex(wstr long wstr ptr) samcli.NetGetDisplayInformationIndex
@ stdcall NetGetJoinInformation(wstr ptr ptr) wkscli.NetGetJoinInformation
@ stdcall NetGroupAdd(wstr long ptr ptr) samcli.NetGroupAdd
@ stdcall NetGroupAddUser(wstr wstr wstr) samcli.NetGroupAddUser
@ stdcall NetGroupDel(wstr wstr) samcli.NetGroupDel
@ stdcall NetGroupDelUser(wstr wstr wstr) samcli.NetGroupDelUser
@ stdcall NetGroupEnum(wstr long ptr long ptr ptr ptr) samcli.NetGroupEnum
@ stdcall NetGroupGetInfo(wstr wstr long ptr) samcli.NetGroupGetInfo
@ stdcall NetGroupGetUsers(wstr wstr long ptr long ptr ptr ptr) samcli.NetGroupGetUsers
@ stdcall NetGroupSetInfo(wstr wstr long ptr ptr) samcli.NetGroupSetInfo
@ stdcall NetGroupSetUsers(wstr wstr long ptr long) samcli.NetGroupSetUsers
@ stdcall NetIsServiceAccount(wstr wstr ptr) logoncli.NetIsServiceAccount
@ stdcall NetIsServiceAccount2(wstr wstr ptr ptr) logoncli.NetIsServiceAccount2
@ stdcall NetLocalGroupAdd(wstr long ptr ptr) samcli.NetLocalGroupAdd
@ stdcall NetLocalGroupAddMember(wstr wstr ptr) samcli.NetLocalGroupAddMember
@ stdcall NetLocalGroupAddMembers(wstr wstr long ptr long) samcli.NetLocalGroupAddMembers
@ stdcall NetLocalGroupDel(wstr wstr) samcli.NetLocalGroupDel
@ stdcall NetLocalGroupDelMember(wstr wstr ptr) samcli.NetLocalGroupDelMember
@ stdcall NetLocalGroupDelMembers(wstr wstr long ptr long) samcli.NetLocalGroupDelMembers
@ stdcall NetLocalGroupEnum(wstr long ptr long ptr ptr ptr) samcli.NetLocalGroupEnum
@ stdcall NetLocalGroupGetInfo(wstr wstr long ptr) samcli.NetLocalGroupGetInfo
@ stdcall NetLocalGroupGetMembers(wstr wstr long ptr long ptr ptr ptr) samcli.NetLocalGroupGetMembers
@ stdcall NetLocalGroupSetInfo(wstr wstr long ptr ptr) samcli.NetLocalGroupSetInfo
@ stdcall NetLocalGroupSetMembers(wstr wstr long ptr long) samcli.NetLocalGroupSetMembers
@ stdcall NetLogonGetTimeServiceParentDomain(wstr ptr ptr) logoncli.NetLogonGetTimeServiceParentDomain
@ stdcall NetLogonSetServiceBits(wstr long long) logoncli.NetLogonSetServiceBits
@ stub NetMessageBufferSend
@ stub NetMessageNameAdd
@ stub NetMessageNameDel
@ stub NetMessageNameEnum
@ stub NetMessageNameGetInfo
@ stdcall NetQueryDisplayInformation(wstr long long long long ptr ptr) samcli.NetQueryDisplayInformation
@ stdcall NetQueryServiceAccount(wstr wstr long ptr) logoncli.NetQueryServiceAccount
@ stub NetRemoteComputerSupports
@ stdcall NetRemoteTOD(wstr ptr)
@ stdcall NetRemoveServiceAccount(wstr wstr long) logoncli.NetRemoveServiceAccount
@ stub NetReplExportDirAdd
@ stub NetReplExportDirDel
@ stub NetReplExportDirEnum
@ stub NetReplExportDirGetInfo
@ stub NetReplExportDirLock
@ stub NetReplExportDirSetInfo
@ stub NetReplExportDirUnlock
@ stub NetReplGetInfo
@ stub NetReplImportDirAdd
@ stub NetReplImportDirDel
@ stub NetReplImportDirEnum
@ stub NetReplImportDirGetInfo
@ stub NetReplImportDirLock
@ stub NetReplImportDirUnlock
@ stub NetReplSetInfo
@ stub NetRplAdapterAdd
@ stub NetRplAdapterDel
@ stub NetRplAdapterEnum
@ stub NetRplBootAdd
@ stub NetRplBootDel
@ stub NetRplBootEnum
@ stub NetRplClose
@ stub NetRplConfigAdd
@ stub NetRplConfigDel
@ stub NetRplConfigEnum
@ stub NetRplGetInfo
@ stub NetRplOpen
@ stub NetRplProfileAdd
@ stub NetRplProfileClone
@ stub NetRplProfileDel
@ stub NetRplProfileEnum
@ stub NetRplProfileGetInfo
@ stub NetRplProfileSetInfo
@ stub NetRplSetInfo
@ stub NetRplSetSecurity
@ stub NetRplVendorAdd
@ stub NetRplVendorDel
@ stub NetRplVendorEnum
@ stub NetRplWkstaAdd
@ stub NetRplWkstaClone
@ stub NetRplWkstaDel
@ stub NetRplWkstaEnum
@ stub NetRplWkstaGetInfo
@ stub NetRplWkstaSetInfo
@ stdcall NetScheduleJobAdd(wstr ptr ptr)
@ stdcall NetScheduleJobDel(wstr long long)
@ stdcall NetScheduleJobEnum(wstr ptr long ptr ptr ptr)
@ stdcall NetScheduleJobGetInfo(wstr long ptr)
@ stub NetServerComputerNameAdd
@ stub NetServerComputerNameDel
@ stdcall NetServerDiskEnum(wstr long ptr long ptr ptr ptr)
@ stdcall NetServerEnum(wstr long ptr long ptr ptr long wstr ptr)
@ stdcall NetServerEnumEx(wstr long ptr long ptr ptr long wstr wstr)
@ stdcall NetServerGetInfo(wstr long ptr)
@ stub NetServerSetInfo
@ stub NetServerTransportAdd
@ stub NetServerTransportAddEx
@ stub NetServerTransportDel
@ stub NetServerTransportEnum
@ stub NetServiceControl
@ stub NetServiceEnum
@ stub NetServiceGetInfo
@ stub NetServiceInstall
@ stub NetSessionDel
@ stdcall NetSessionEnum(wstr wstr wstr long ptr long ptr ptr ptr)
@ stub NetSessionGetInfo
@ stdcall NetShareAdd(wstr long ptr ptr)
@ stub NetShareCheck
@ stdcall NetShareDel(wstr wstr long)
@ stub NetShareDelSticky
@ stdcall NetShareEnum(wstr long ptr long ptr ptr ptr)
@ stub NetShareEnumSticky
@ stdcall NetShareGetInfo(wstr wstr long ptr)
@ stub NetShareSetInfo
@ stdcall NetStatisticsGet(wstr wstr long long ptr)
@ stdcall NetUseAdd(wstr long ptr ptr) wkscli.NetUseAdd
@ stdcall NetUseDel(wstr wstr long) wkscli.NetUseDel
@ stdcall NetUseEnum(wstr long ptr long ptr ptr ptr) wkscli.NetUseEnum
@ stdcall NetUseGetInfo(ptr ptr long ptr) wkscli.NetUseGetInfo
@ stdcall NetUserAdd(wstr long ptr ptr) samcli.NetUserAdd
@ stdcall NetUserChangePassword(wstr wstr wstr wstr) samcli.NetUserChangePassword
@ stdcall NetUserDel(wstr wstr) samcli.NetUserDel
@ stdcall NetUserEnum(wstr long long ptr long ptr ptr ptr) samcli.NetUserEnum
@ stdcall NetUserGetGroups(wstr wstr long ptr long ptr ptr) samcli.NetUserGetGroups
@ stdcall NetUserGetInfo(wstr wstr long ptr) samcli.NetUserGetInfo
@ stdcall NetUserGetLocalGroups(wstr wstr long long ptr long ptr ptr) samcli.NetUserGetLocalGroups
@ stdcall NetUserModalsGet(wstr long ptr) samcli.NetUserModalsGet
@ stdcall NetUserModalsSet(wstr long ptr ptr) samcli.NetUserModalsSet
@ stdcall NetUserSetGroups(wstr wstr long ptr long) samcli.NetUserSetGroups
@ stdcall NetUserSetInfo(wstr wstr long ptr ptr) samcli.NetUserSetInfo
@ stdcall NetValidatePasswordPolicy(wstr ptr long ptr ptr) samcli.NetValidatePasswordPolicy
@ stdcall NetValidatePasswordPolicyFree(ptr) samcli.NetValidatePasswordPolicyFree
@ stdcall NetWkstaGetInfo(wstr long ptr)
@ stub NetWkstaSetInfo
@ stub NetWkstaTransportAdd
@ stub NetWkstaTransportDel
@ stdcall NetWkstaTransportEnum (wstr long ptr long ptr ptr ptr)
@ stdcall NetWkstaUserEnum(wstr long ptr long ptr ptr ptr)
@ stdcall NetWkstaUserGetInfo(wstr long ptr)
@ stub NetWkstaUserSetInfo
@ stdcall NetapipBufferAllocate(long ptr) netutils.NetapipBufferAllocate
@ stdcall Netbios(ptr)
@ stub NetpAccessCheck
@ stub NetpAccessCheckAndAudit
@ stub NetpAllocConfigName
@ stub NetpAllocStrFromStr
@ stub NetpAllocStrFromWStr
@ stub NetpAllocTStrFromString
@ stub NetpAllocWStrFromStr
@ stub NetpAllocWStrFromWStr
@ stub NetpApiStatusToNtStatus
@ stub NetpAssertFailed
@ stub NetpCloseConfigData
@ stub NetpCopyStringToBuffer
@ stub NetpCreateSecurityObject
@ stub NetpDbgDisplayServerInfo
@ stub NetpDbgPrint
@ stdcall NetpDeleteSecurityObject(long) ntdll.RtlDeleteSecurityObject
@ stdcall NetpGetComputerName(ptr)
@ stub NetpGetConfigBool
@ stub NetpGetConfigDword
@ stub NetpGetConfigTStrArray
@ stub NetpGetConfigValue
@ stub NetpGetDomainName
@ stub NetpGetFileSecurity
@ stub NetpGetPrivilege
@ stub NetpHexDump
@ stdcall NetpInitOemString(ptr str) ntdll.RtlInitAnsiString
@ stub NetpIsRemote
@ stub NetpIsUncComputerNameValid
@ stub NetpLocalTimeZoneOffset
@ stub NetpLogonPutUnicodeString
@ stub NetpNetBiosAddName
@ stub NetpNetBiosCall
@ stub NetpNetBiosDelName
@ stub NetpNetBiosGetAdapterNumbers
@ stub NetpNetBiosHangup
@ stub NetpNetBiosReceive
@ stub NetpNetBiosReset
@ stub NetpNetBiosSend
@ stdcall NetpNetBiosStatusToApiStatus(long)
@ stub NetpNtStatusToApiStatus
@ stub NetpOpenConfigData
@ stub NetpPackString
@ stub NetpReleasePrivilege
@ stub NetpSetConfigBool
@ stub NetpSetConfigDword
@ stub NetpSetConfigTStrArray
@ stub NetpSetFileSecurity
@ stub NetpSmbCheck
@ stub NetpStringToNetBiosName
@ stub NetpTStrArrayEntryCount
@ stub NetpwNameCanonicalize
@ stub NetpwNameCompare
@ stub NetpwNameValidate
@ stub NetpwPathCanonicalize
@ stub NetpwPathCompare
@ stub NetpwPathType
@ stdcall NlBindingAddServerToCache(wstr long) logoncli.NlBindingAddServerToCache
@ stdcall NlBindingRemoveServerFromCache(wstr long) logoncli.NlBindingRemoveServerFromCache
@ stdcall NlBindingSetAuthInfo(wstr wstr long ptr wstr) logoncli.NlBindingSetAuthInfo
@ stub RxNetAccessAdd
@ stub RxNetAccessDel
@ stub RxNetAccessEnum
@ stub RxNetAccessGetInfo
@ stub RxNetAccessGetUserPerms
@ stub RxNetAccessSetInfo
@ stub RxNetServerEnum
@ stub RxNetUserPasswordSet
@ stub RxRemoteApi
