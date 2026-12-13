# 1000 stub ADVAPI32_1000
@ stdcall A_SHAFinal(ptr ptr) ntdll.A_SHAFinal
@ stdcall A_SHAInit(ptr) ntdll.A_SHAInit
@ stdcall A_SHAUpdate(ptr ptr long) ntdll.A_SHAUpdate
@ stdcall AbortSystemShutdownA(ptr)
@ stdcall AbortSystemShutdownW(ptr)
@ stdcall -import AccessCheck(ptr long long ptr ptr ptr ptr ptr)
@ stdcall AccessCheckAndAuditAlarmA(str ptr str str ptr long ptr long ptr ptr ptr)
@ stdcall -import AccessCheckAndAuditAlarmW(wstr ptr wstr wstr ptr long ptr long ptr ptr ptr)
@ stdcall -import AccessCheckByType(ptr ptr long long ptr long ptr ptr ptr ptr ptr)
# @ stub AccessCheckByTypeAndAuditAlarmA
# @ stub AccessCheckByTypeAndAuditAlarmW
# @ stub AccessCheckByTypeResultList
# @ stub AccessCheckByTypeResultListAndAuditAlarmA
# @ stub AccessCheckByTypeResultListAndAuditAlarmByHandleA
# @ stub AccessCheckByTypeResultListAndAuditAlarmByHandleW
# @ stub AccessCheckByTypeResultListAndAuditAlarmW
@ stdcall -import AddAccessAllowedAce (ptr long long ptr)
@ stdcall -import AddAccessAllowedAceEx (ptr long long long ptr)
@ stdcall -import AddAccessAllowedObjectAce(ptr long long long ptr ptr ptr)
@ stdcall -import AddAccessDeniedAce(ptr long long ptr)
@ stdcall -import AddAccessDeniedAceEx(ptr long long long ptr)
@ stdcall -import AddAccessDeniedObjectAce(ptr long long long ptr ptr ptr)
@ stdcall -import AddAce(ptr long long ptr long)
@ stdcall -import AddAuditAccessAce(ptr long long ptr long long)
@ stdcall -import AddAuditAccessAceEx(ptr long long long ptr long long)
@ stdcall -import AddAuditAccessObjectAce(ptr long long long ptr ptr ptr long long)
@ stdcall AddConditionalAce(ptr long long long long ptr wstr ptr)
@ stdcall -import AddMandatoryAce(ptr long long long ptr)
# @ stub AddUsersToEncryptedFile
# @ stub AddUsersToEncryptedFileEx
@ stdcall -import AdjustTokenGroups(long long ptr long ptr ptr)
@ stdcall -import AdjustTokenPrivileges(long long ptr long ptr ptr)
@ stdcall -import AllocateAndInitializeSid(ptr long long long long long long long long long ptr)
@ stdcall -import AllocateLocallyUniqueId(ptr)
@ stdcall -import AreAllAccessesGranted(long long)
@ stdcall -import AreAnyAccessesGranted(long long)
# @ stub AuditComputeEffectivePolicyBySid
# @ stub AuditComputeEffectivePolicyByToken
# @ stub AuditEnumerateCategories
# @ stub AuditEnumeratePerUserPolicy
# @ stub AuditEnumerateSubCategories
# @ stub AuditFree
# @ stub AuditLookupCategoryGuidFromCategoryId
# @ stub AuditLookupCategoryIdFromCategoryGuid
# @ stub AuditLookupCategoryNameA
# @ stub AuditLookupCategoryNameW
# @ stub AuditLookupSubCategoryNameA
# @ stub AuditLookupSubCategoryNameW
# @ stub AuditQueryGlobalSaclA
# @ stub AuditQueryGlobalSaclW
# @ stub AuditQueryPerUserPolicy
# @ stub AuditQuerySecurity
@ stdcall AuditQuerySystemPolicy(ptr long ptr)
# @ stub AuditSetGlobalSaclA
# @ stub AuditSetGlobalSaclW
# @ stub AuditSetPerUserPolicy
# @ stub AuditSetSecurity
# @ stub AuditSetSystemPolicy
@ stdcall BackupEventLogA (long str)
@ stdcall BackupEventLogW (long wstr)
# @ stub BaseRegCloseKey
# @ stub BaseRegCreateKey
# @ stub BaseRegDeleteKeyEx
# @ stub BaseRegDeleteValue
# @ stub BaseRegFlushKey
# @ stub BaseRegGetVersion
# @ stub BaseRegLoadKey
# @ stub BaseRegOpenKey
# @ stub BaseRegRestoreKey
# @ stub BaseRegSaveKeyEx
# @ stub BaseRegSetKeySecurity
# @ stub BaseRegSetValue
# @ stub BaseRegUnLoadKey
@ stdcall BuildExplicitAccessWithNameA(ptr str long long long)
@ stdcall BuildExplicitAccessWithNameW(ptr wstr long long long)
# @ stub BuildImpersonateExplicitAccessWithNameA
# @ stub BuildImpersonateExplicitAccessWithNameW
# @ stub BuildImpersonateTrusteeA
# @ stub BuildImpersonateTrusteeW
@ stdcall BuildSecurityDescriptorA(ptr ptr long ptr long ptr ptr ptr ptr)
@ stdcall BuildSecurityDescriptorW(ptr ptr long ptr long ptr ptr ptr ptr)
@ stdcall BuildTrusteeWithNameA(ptr str)
@ stdcall BuildTrusteeWithNameW(ptr wstr)
@ stdcall BuildTrusteeWithObjectsAndNameA(ptr ptr long str str str)
@ stdcall BuildTrusteeWithObjectsAndNameW(ptr ptr long wstr wstr wstr)
@ stdcall BuildTrusteeWithObjectsAndSidA(ptr ptr ptr ptr ptr)
@ stdcall BuildTrusteeWithObjectsAndSidW(ptr ptr ptr ptr ptr)
@ stdcall BuildTrusteeWithSidA(ptr ptr)
@ stdcall BuildTrusteeWithSidW(ptr ptr)
# @ stub CancelOverlappedAccess
@ stdcall -import ChangeServiceConfig2A(long long ptr)
@ stdcall -import ChangeServiceConfig2W(long long ptr)
@ stdcall -import ChangeServiceConfigA(long long long long str str ptr str str str str)
@ stdcall -import ChangeServiceConfigW(long long long long wstr wstr ptr wstr wstr wstr wstr)
# @ stub CheckForHiberboot
@ stdcall -import CheckTokenMembership(long ptr ptr)
@ stdcall ClearEventLogA (long str)
@ stdcall ClearEventLogW (long wstr)
# @ stub CloseCodeAuthzLevel
@ stdcall CloseEncryptedFileRaw(ptr)
@ stdcall CloseEventLog (long)
@ stdcall -import CloseServiceHandle(long)
# @ stub CloseThreadWaitChainSession
@ stdcall -import CloseTrace(int64)
@ stdcall CommandLineFromMsiDescriptor(wstr ptr ptr)
# @ stub ComputeAccessTokenFromCodeAuthzLevel
@ stdcall -import ControlService(long long ptr)
# @ stub ControlServiceExA
# @ stub ControlServiceExW
@ stdcall -import ControlTraceA(int64 str ptr long)
@ stdcall -import ControlTraceW(int64 wstr ptr long)
# @ stub ConvertAccessToSecurityDescriptorA
# @ stub ConvertAccessToSecurityDescriptorW
# @ stub ConvertSDToStringSDDomainW
# @ stub ConvertSDToStringSDRootDomainA
# @ stub ConvertSDToStringSDRootDomainW
# @ stub ConvertSecurityDescriptorToAccessA
# @ stub ConvertSecurityDescriptorToAccessNamedA
# @ stub ConvertSecurityDescriptorToAccessNamedW
# @ stub ConvertSecurityDescriptorToAccessW
@ stdcall ConvertSecurityDescriptorToStringSecurityDescriptorA(ptr long long ptr ptr)
@ stdcall -import ConvertSecurityDescriptorToStringSecurityDescriptorW(ptr long long ptr ptr)
@ stdcall ConvertSidToStringSidA(ptr ptr)
@ stdcall -import ConvertSidToStringSidW(ptr ptr)
# @ stub ConvertStringSDToSDDomainA
# @ stub ConvertStringSDToSDDomainW
# @ stub ConvertStringSDToSDRootDomainA
# @ stub ConvertStringSDToSDRootDomainW
@ stdcall ConvertStringSecurityDescriptorToSecurityDescriptorA(str long ptr ptr)
@ stdcall -import ConvertStringSecurityDescriptorToSecurityDescriptorW(wstr long ptr ptr)
@ stdcall ConvertStringSidToSidA(str ptr)
@ stdcall -import ConvertStringSidToSidW(wstr ptr)
@ stdcall -import ConvertToAutoInheritPrivateObjectSecurity(ptr ptr ptr ptr long ptr)
@ stdcall -import CopySid(long ptr ptr)
# @ stub CreateCodeAuthzLevel
@ stdcall -import CreatePrivateObjectSecurity(ptr ptr ptr long long ptr)
@ stdcall -import CreatePrivateObjectSecurityEx(ptr ptr ptr ptr long long long ptr)
@ stdcall -import CreatePrivateObjectSecurityWithMultipleInheritance(ptr ptr ptr ptr long long long long ptr)
@ stdcall CreateProcessAsUserA(long str str ptr ptr long long ptr str ptr ptr) kernel32.CreateProcessAsUserA
# @ stub CreateProcessAsUserSecure
@ stdcall CreateProcessAsUserW(long wstr wstr ptr ptr long long ptr wstr ptr ptr) kernel32.CreateProcessAsUserW
@ stdcall CreateProcessWithLogonW(wstr wstr wstr long wstr wstr long ptr wstr ptr ptr)
@ stdcall CreateProcessWithTokenW(long long wstr wstr long ptr wstr ptr ptr)
@ stdcall -import CreateRestrictedToken(long long long ptr long ptr long ptr ptr)
@ stdcall -import CreateServiceA(long str str long long long long str str ptr str str str)
@ stdcall -import CreateServiceW(long wstr wstr long long long long wstr wstr ptr wstr wstr wstr)
# @ stub CreateTraceInstanceId
@ stdcall -import CreateWellKnownSid(long ptr ptr ptr)
# @ stub CredBackupCredentials
@ stdcall CredDeleteA(str long long)
@ stdcall CredDeleteW(wstr long long)
# @ stub CredEncryptAndMarshalBinaryBlob
@ stdcall CredEnumerateA(str long ptr ptr)
@ stdcall CredEnumerateW(wstr long ptr ptr)
# @ stub CredFindBestCredentialA
# @ stub CredFindBestCredentialW
@ stdcall CredFree(ptr)
@ stdcall CredGetSessionTypes(long ptr)
# @ stub CredGetTargetInfoA
# @ stub CredGetTargetInfoW
@ stdcall CredIsMarshaledCredentialA(str)
@ stdcall CredIsMarshaledCredentialW(wstr)
# @ stub CredIsProtectedA
# @ stub CredIsProtectedW
@ stdcall CredMarshalCredentialA(long ptr ptr)
@ stdcall CredMarshalCredentialW(long ptr ptr)
@ stdcall CredProfileLoaded() sechost.CredProfileLoaded
# @ stub CredProfileLoadedEx
# @ stub CredProfileUnloaded
# @ stub CredProtectA
# @ stub CredProtectW
@ stdcall CredReadA(str long long ptr)
# @ stub CredReadByTokenHandle
@ stdcall CredReadDomainCredentialsA(ptr long ptr ptr)
@ stdcall CredReadDomainCredentialsW(ptr long ptr ptr)
@ stdcall CredReadW(wstr long long ptr)
# @ stub CredRenameA
# @ stub CredRenameW
# @ stub CredRestoreCredentials
@ stdcall CredUnmarshalCredentialA(str ptr ptr)
@ stdcall CredUnmarshalCredentialW(wstr ptr ptr)
# @ stub CredUnprotectA
# @ stub CredUnprotectW
@ stdcall CredWriteA(ptr long)
# @ stub CredWriteDomainCredentialsA
# @ stub CredWriteDomainCredentialsW
@ stdcall CredWriteW(ptr long)
# @ stub CredpConvertCredential
# @ stub CredpConvertOneCredentialSize
# @ stub CredpConvertTargetInfo
# @ stub CredpDecodeCredential
# @ stub CredpEncodeCredential
# @ stub CredpEncodeSecret
@ stdcall CryptAcquireContextA(ptr str str long long)
@ stdcall CryptAcquireContextW(ptr wstr wstr long long)
@ stdcall CryptContextAddRef(long ptr long)
@ stdcall CryptCreateHash(long long long long ptr)
@ stdcall CryptDecrypt(long long long long ptr ptr)
@ stdcall CryptDeriveKey(long long long long ptr)
@ stdcall CryptDestroyHash(long)
@ stdcall CryptDestroyKey(long)
@ stdcall CryptDuplicateHash(long ptr long ptr)
@ stdcall CryptDuplicateKey(long ptr long ptr)
@ stdcall CryptEncrypt(long long long long ptr ptr long)
@ stdcall CryptEnumProviderTypesA(long ptr long ptr ptr ptr)
@ stdcall CryptEnumProviderTypesW(long ptr long ptr ptr ptr)
@ stdcall CryptEnumProvidersA(long ptr long ptr ptr ptr)
@ stdcall CryptEnumProvidersW(long ptr long ptr ptr ptr)
@ stdcall CryptExportKey(long long long long ptr ptr)
@ stdcall CryptGenKey(long long long ptr)
@ stdcall CryptGenRandom(long long ptr)
@ stdcall CryptGetDefaultProviderA(long ptr long ptr ptr)
@ stdcall CryptGetDefaultProviderW(long ptr long ptr ptr)
@ stdcall CryptGetHashParam(long long ptr ptr long)
@ stdcall CryptGetKeyParam(long long ptr ptr long)
@ stdcall CryptGetProvParam(long long ptr ptr long)
@ stdcall CryptGetUserKey(long long ptr)
@ stdcall CryptHashData(long ptr long long)
@ stdcall CryptHashSessionKey(long long long)
@ stdcall CryptImportKey(long ptr long long long ptr)
@ stdcall CryptReleaseContext(long long)
@ stdcall CryptSetHashParam(long long ptr long)
@ stdcall CryptSetKeyParam(long long ptr long)
@ stdcall CryptSetProvParam(long long ptr long)
@ stdcall CryptSetProviderA(str long)
@ stdcall CryptSetProviderExA(str long ptr long)
@ stdcall CryptSetProviderExW(wstr long ptr long)
@ stdcall CryptSetProviderW(wstr long)
@ stdcall CryptSignHashA(long long str long ptr ptr)
@ stdcall CryptSignHashW(long long wstr long ptr ptr)
@ stdcall CryptVerifySignatureA(long ptr long long str long)
@ stdcall CryptVerifySignatureW(long ptr long long wstr long)
# @ stub CveEventWrite
@ stdcall DecryptFileA(str long)
@ stdcall DecryptFileW(wstr long)
@ stdcall -import DeleteAce(ptr long)
@ stdcall -import DeleteService(long)
@ stdcall DeregisterEventSource(long)
@ stdcall -import DestroyPrivateObjectSecurity(ptr)
# @ stub DuplicateEncryptionInfoFile
@ stdcall -import DuplicateToken(long long ptr)
@ stdcall -import DuplicateTokenEx(long long ptr long long ptr)
# @ stub ElfBackupEventLogFileA
# @ stub ElfBackupEventLogFileW
# @ stub ElfChangeNotify
# @ stub ElfClearEventLogFileA
# @ stub ElfClearEventLogFileW
# @ stub ElfCloseEventLog
@ stdcall ElfDeregisterEventSource(ptr)
@ stdcall ElfDeregisterEventSourceW(ptr)
# @ stub ElfFlushEventLog
# @ stub ElfNumberOfRecords
# @ stub ElfOldestRecord
# @ stub ElfOpenBackupEventLogA
# @ stub ElfOpenBackupEventLogW
# @ stub ElfOpenEventLogA
# @ stub ElfOpenEventLogW
# @ stub ElfReadEventLogA
# @ stub ElfReadEventLogW
# @ stub ElfRegisterEventSourceA
@ stdcall ElfRegisterEventSourceW(ptr ptr ptr)
# @ stub ElfReportEventA
# @ stub ElfReportEventAndSourceW
@ stdcall ElfReportEventW(ptr long long long ptr long long ptr ptr long ptr ptr)
@ stdcall EnableTrace(long long long ptr int64)
@ stdcall EnableTraceEx(ptr ptr int64 long long int64 int64 long ptr)
@ stdcall -import EnableTraceEx2(int64 ptr long long int64 int64 long ptr)
@ stdcall EncryptFileA(str)
@ stdcall EncryptFileW(wstr)
# @ stub EncryptedFileKeyInfo
# @ stub EncryptionDisable
@ stdcall EnumDependentServicesA(long long ptr long ptr ptr)
@ stdcall -import EnumDependentServicesW(long long ptr long ptr ptr)
@ stdcall -import EnumDynamicTimeZoneInformation(long ptr)
@ stdcall EnumServiceGroupA(long long long ptr long ptr ptr ptr str)
@ stdcall EnumServiceGroupW(long long long ptr long ptr ptr ptr wstr)
@ stdcall EnumServicesStatusA (long long long ptr long ptr ptr ptr)
@ stdcall EnumServicesStatusExA(long long long long ptr long ptr ptr ptr str)
@ stdcall -import EnumServicesStatusExW(long long long long ptr long ptr ptr ptr wstr)
@ stdcall EnumServicesStatusW (long long long ptr long ptr ptr ptr)
@ stdcall EnumerateTraceGuids(ptr long ptr)
@ stdcall EnumerateTraceGuidsEx(long ptr long ptr long ptr)
@ stdcall -import EqualDomainSid(ptr ptr ptr)
@ stdcall -import EqualPrefixSid(ptr ptr)
@ stdcall -import EqualSid(ptr ptr)
# @ stub EventAccessControl
# @ stub EventAccessQuery
# @ stub EventAccessRemove
@ stdcall EventActivityIdControl(long ptr) ntdll.EtwEventActivityIdControl
@ stdcall EventEnabled(int64 ptr) ntdll.EtwEventEnabled
@ stdcall EventProviderEnabled(int64 long int64) ntdll.EtwEventProviderEnabled
@ stdcall EventRegister(ptr ptr ptr ptr) ntdll.EtwEventRegister
@ stdcall EventSetInformation(int64 long ptr long) ntdll.EtwEventSetInformation
@ stdcall EventUnregister(int64) ntdll.EtwEventUnregister
@ stdcall EventWrite(int64 ptr long ptr) ntdll.EtwEventWrite
# @ stub EventWriteEndScenario
@ stdcall EventWriteEx(int64 ptr int64 long ptr ptr long ptr) ntdll.EtwEventWriteEx
# @ stub EventWriteStartScenario
@ stdcall EventWriteString(int64 long int64 ptr) ntdll.EtwEventWriteString
@ stdcall EventWriteTransfer(int64 ptr ptr ptr long ptr) ntdll.EtwEventWriteTransfer
@ stdcall FileEncryptionStatusA(str ptr)
@ stdcall FileEncryptionStatusW(wstr ptr)
@ stdcall -import FindFirstFreeAce(ptr ptr)
# @ stub FlushEfsCache
@ stdcall FlushTraceA(int64 str ptr)
@ stdcall FlushTraceW(int64 wstr ptr)
# @ stub FreeEncryptedFileKeyInfo
# @ stub FreeEncryptedFileMetadata
# @ stub FreeEncryptionCertificateHashList
# @ stub FreeInheritedFromArray
@ stdcall -import FreeSid(ptr)
# @ stub GetAccessPermissionsForObjectA
# @ stub GetAccessPermissionsForObjectW
@ stdcall -import GetAce(ptr long ptr)
@ stdcall -import GetAclInformation(ptr ptr long long)
@ stdcall GetAuditedPermissionsFromAclA(ptr ptr ptr ptr)
@ stdcall GetAuditedPermissionsFromAclW(ptr ptr ptr ptr)
@ stdcall GetCurrentHwProfileA(ptr)
@ stdcall GetCurrentHwProfileW(ptr)
@ stdcall GetDynamicTimeZoneInformationEffectiveYears(ptr ptr ptr) kernel32.GetDynamicTimeZoneInformationEffectiveYears
@ stdcall GetEffectiveRightsFromAclA(ptr ptr ptr)
@ stdcall GetEffectiveRightsFromAclW(ptr ptr ptr)
# @ stub GetEncryptedFileMetadata
@ stdcall GetEventLogInformation(long long ptr long ptr)
@ stdcall GetExplicitEntriesFromAclA(ptr ptr ptr)
@ stdcall GetExplicitEntriesFromAclW(ptr ptr ptr)
@ stdcall GetFileSecurityA(str long ptr long ptr)
@ stdcall -import GetFileSecurityW(wstr long ptr long ptr)
# @ stub GetInformationCodeAuthzLevelW
# @ stub GetInformationCodeAuthzPolicyW
# @ stub GetInheritanceSourceA
# @ stub GetInheritanceSourceW
@ stdcall -import GetKernelObjectSecurity(long long ptr long ptr)
@ stdcall -import GetLengthSid(ptr)
# @ stub GetLocalManagedApplicationData
# @ stub GetLocalManagedApplications
# @ stub GetManagedApplicationCategories
# @ stub GetManagedApplications
@ stdcall GetMangledSiteSid(ptr long ptr)
# @ stub GetMultipleTrusteeA
# @ stub GetMultipleTrusteeOperationA
# @ stub GetMultipleTrusteeOperationW
# @ stub GetMultipleTrusteeW
@ stdcall GetNamedSecurityInfoA (str long long ptr ptr ptr ptr ptr)
@ stdcall GetNamedSecurityInfoExA(str long long str str ptr ptr ptr ptr)
@ stdcall GetNamedSecurityInfoExW(wstr long long wstr wstr ptr ptr ptr ptr)
@ stdcall GetNamedSecurityInfoW (wstr long long ptr ptr ptr ptr ptr)
@ stdcall GetNumberOfEventLogRecords (long ptr)
@ stdcall GetOldestEventLogRecord (long ptr)
# @ stub GetOverlappedAccessResults
@ stdcall -import GetPrivateObjectSecurity(ptr long ptr long ptr)
@ stdcall -import GetSecurityDescriptorControl (ptr ptr ptr)
@ stdcall -import GetSecurityDescriptorDacl (ptr ptr ptr ptr)
@ stdcall -import GetSecurityDescriptorGroup(ptr ptr ptr)
@ stdcall -import GetSecurityDescriptorLength(ptr)
@ stdcall -import GetSecurityDescriptorOwner(ptr ptr ptr)
# @ stub GetSecurityDescriptorRMControl
@ stdcall -import GetSecurityDescriptorSacl (ptr ptr ptr ptr)
@ stdcall GetSecurityInfo (long long long ptr ptr ptr ptr ptr)
@ stdcall GetSecurityInfoExA (long long long str str ptr ptr ptr ptr)
@ stdcall GetSecurityInfoExW (long long long wstr wstr ptr ptr ptr ptr)
@ stdcall GetServiceDisplayNameA(ptr str ptr ptr)
@ stdcall -import GetServiceDisplayNameW(ptr wstr ptr ptr)
@ stdcall GetServiceKeyNameA(long str ptr ptr)
@ stdcall -import GetServiceKeyNameW(long wstr ptr ptr)
@ stdcall -import GetSidIdentifierAuthority(ptr)
@ stdcall -import GetSidLengthRequired(long)
@ stdcall -import GetSidSubAuthority(ptr long)
@ stdcall -import GetSidSubAuthorityCount(ptr)
@ stdcall GetSiteSidFromToken(ptr ptr)
# @ stub GetStringConditionFromBinary
@ stdcall GetThreadWaitChain(ptr ptr long long ptr ptr ptr)
@ stdcall -import GetTokenInformation(long long ptr long ptr)
@ stdcall GetTraceEnableFlags(int64) ntdll.EtwGetTraceEnableFlags
@ stdcall GetTraceEnableLevel(int64) ntdll.EtwGetTraceEnableLevel
@ stdcall -ret64 GetTraceLoggerHandle(ptr) ntdll.EtwGetTraceLoggerHandle
@ stdcall GetTrusteeFormA(ptr)
@ stdcall GetTrusteeFormW(ptr)
@ stdcall GetTrusteeNameA(ptr)
@ stdcall GetTrusteeNameW(ptr)
@ stdcall GetTrusteeTypeA(ptr)
@ stdcall GetTrusteeTypeW(ptr)
@ stdcall GetUserNameA(ptr ptr)
@ stdcall GetUserNameW(ptr ptr)
@ stdcall -import GetWindowsAccountDomainSid(ptr ptr ptr)
# @ stub I_QueryTagInformation
# @ stub I_ScGetCurrentGroupStateW
# @ stub I_ScIsSecurityProcess
# @ stub I_ScPnPGetServiceName
# @ stub I_ScQueryServiceConfig
# @ stub I_ScRegisterPreshutdownRestart
# @ stub I_ScReparseServiceDatabase
# @ stub I_ScSendPnPMessage
# @ stub I_ScSendTSMessage
@ stdcall I_ScSetServiceBit(ptr long long long wstr)
@ stdcall I_ScSetServiceBitsA(ptr long long long str) sechost.I_ScSetServiceBitsA
# @ stub I_ScSetServiceBitsW
# @ stub I_ScValidatePnPService
# @ stub IdentifyCodeAuthzLevelW
@ stdcall -import ImpersonateAnonymousToken(long)
@ stdcall -import ImpersonateLoggedOnUser(long)
@ stdcall -import ImpersonateNamedPipeClient(long)
@ stdcall -import ImpersonateSelf(long)
@ stdcall -import InitializeAcl(ptr long long)
@ stdcall -import InitializeSecurityDescriptor(ptr long)
@ stdcall -import InitializeSid(ptr ptr long)
@ stdcall InitiateShutdownA(str str long long long)
@ stdcall InitiateShutdownW(wstr wstr long long long)
@ stdcall InitiateSystemShutdownA(str str long long long)
@ stdcall InitiateSystemShutdownExA(str str long long long long)
@ stdcall InitiateSystemShutdownExW(wstr wstr long long long long)
@ stdcall InitiateSystemShutdownW(wstr wstr long long long)
@ stdcall InstallApplication(ptr)
@ stdcall IsProcessRestricted()
@ stdcall IsTextUnicode(ptr long ptr)
@ stdcall -import IsTokenRestricted(long)
# @ stub IsTokenUntrusted
@ stdcall -import IsValidAcl(ptr)
# @ stub IsValidRelativeSecurityDescriptor
@ stdcall -import IsValidSecurityDescriptor(ptr)
@ stdcall -import IsValidSid(ptr)
@ stdcall -import IsWellKnownSid(ptr long)
@ stdcall LockServiceDatabase(ptr)
@ stdcall LogonUserA(str str str long long ptr)
# @ stub LogonUserExA
# @ stub LogonUserExExW
# @ stub LogonUserExW
@ stdcall LogonUserW(wstr wstr wstr long long ptr)
@ stdcall LookupAccountNameA(str str ptr ptr ptr ptr ptr)
@ stdcall LookupAccountNameW(wstr wstr ptr ptr ptr ptr ptr)
@ stdcall LookupAccountSidA(str ptr ptr ptr ptr ptr ptr)
@ stdcall LookupAccountSidLocalA(ptr ptr ptr ptr ptr ptr)
@ stdcall LookupAccountSidLocalW(ptr ptr ptr ptr ptr ptr)
@ stdcall LookupAccountSidW(wstr ptr ptr ptr ptr ptr ptr)
@ stdcall LookupPrivilegeDisplayNameA(str str ptr ptr ptr)
@ stdcall LookupPrivilegeDisplayNameW(wstr wstr ptr ptr ptr)
@ stdcall LookupPrivilegeNameA(str ptr ptr ptr)
@ stdcall LookupPrivilegeNameW(wstr ptr ptr ptr)
@ stdcall LookupPrivilegeValueA(str str ptr)
@ stdcall LookupPrivilegeValueW(wstr wstr ptr)
@ stdcall LookupSecurityDescriptorPartsA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall LookupSecurityDescriptorPartsW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall LsaAddAccountRights(ptr ptr ptr long)
@ stdcall LsaAddPrivilegesToAccount(ptr ptr)
# @ stub LsaClearAuditLog
@ stdcall LsaClose(ptr)
@ stdcall LsaCreateAccount(ptr ptr long ptr)
@ stdcall LsaCreateSecret(ptr ptr long ptr) sechost.LsaCreateSecret
@ stdcall LsaCreateTrustedDomain(ptr ptr long ptr)
@ stdcall LsaCreateTrustedDomainEx(ptr ptr ptr long ptr)
@ stdcall LsaDelete(ptr) sechost.LsaDelete
@ stdcall LsaDeleteTrustedDomain(ptr ptr)
@ stdcall LsaEnumerateAccountRights(ptr ptr ptr ptr)
@ stdcall LsaEnumerateAccounts(ptr ptr ptr long ptr)
@ stdcall LsaEnumerateAccountsWithUserRight(ptr ptr ptr ptr)
@ stdcall LsaEnumeratePrivileges(ptr ptr ptr long ptr)
@ stdcall LsaEnumeratePrivilegesOfAccount(ptr ptr)
@ stdcall LsaEnumerateTrustedDomains(ptr ptr ptr long ptr)
@ stdcall LsaEnumerateTrustedDomainsEx(ptr ptr ptr long ptr)
@ stdcall LsaFreeMemory(ptr)
# @ stub LsaGetAppliedCAPIDs
# @ stub LsaGetQuotasForAccount
# @ stub LsaGetRemoteUserName
@ stdcall LsaGetSystemAccessAccount(ptr ptr)
@ stdcall LsaGetUserName(ptr ptr)
@ stdcall LsaICLookupNames(ptr long long ptr ptr ptr long ptr long long) sechost.LsaICLookupNames
# @ stub LsaICLookupNamesWithCreds
@ stdcall LsaICLookupSids(ptr long ptr ptr ptr long ptr long long) sechost.LsaICLookupSids
# @ stub LsaICLookupSidsWithCreds
@ stdcall LsaLookupNames(long long ptr ptr ptr)
@ stdcall LsaLookupNames2(ptr long long ptr ptr ptr)
@ stdcall LsaLookupPrivilegeDisplayName(long ptr ptr ptr)
@ stdcall LsaLookupPrivilegeName(long ptr ptr)
# @ stub LsaLookupPrivilegeValue
@ stdcall LsaLookupSids(ptr long ptr ptr ptr)
# @ stub LsaLookupSids2
# @ stub LsaManageSidNameMapping
@ stdcall LsaNtStatusToWinError(long)
@ stdcall LsaOpenAccount(ptr ptr long ptr)
@ stdcall LsaOpenPolicy(long ptr long long)
# @ stub LsaOpenPolicySce
@ stdcall LsaOpenSecret(ptr ptr long ptr) sechost.LsaOpenSecret
@ stdcall LsaOpenTrustedDomain(ptr ptr long ptr)
@ stdcall LsaOpenTrustedDomainByName(ptr ptr long ptr)
# @ stub LsaQueryCAPs
# @ stub LsaQueryDomainInformationPolicy
# @ stub LsaQueryForestTrustInformation
@ stdcall LsaQueryInfoTrustedDomain(ptr long ptr)
@ stdcall LsaQueryInformationPolicy(ptr long ptr)
@ stdcall LsaQuerySecret(ptr ptr ptr ptr ptr) sechost.LsaQuerySecret
# @ stub LsaQuerySecurityObject
@ stdcall LsaQueryTrustedDomainInfo(ptr ptr long ptr)
@ stdcall LsaQueryTrustedDomainInfoByName(ptr ptr long ptr)
@ stdcall LsaRegisterPolicyChangeNotification(long long)
@ stdcall LsaRemoveAccountRights(ptr ptr long ptr long)
@ stdcall LsaRemovePrivilegesFromAccount(ptr long ptr)
@ stdcall LsaRetrievePrivateData(ptr ptr ptr)
# @ stub LsaSetCAPs
# @ stub LsaSetDomainInformationPolicy
# @ stub LsaSetForestTrustInformation
@ stdcall LsaSetInformationPolicy(long long ptr)
@ stdcall LsaSetInformationTrustedDomain(ptr long ptr)
# @ stub LsaSetQuotasForAccount
@ stdcall LsaSetSecret(ptr ptr ptr)
# @ stub LsaSetSecurityObject
@ stdcall LsaSetSystemAccessAccount(ptr long)
@ stdcall LsaSetTrustedDomainInfoByName(ptr ptr long ptr)
@ stdcall LsaSetTrustedDomainInformation(ptr ptr long ptr)
@ stdcall LsaStorePrivateData(ptr ptr ptr)
@ stdcall LsaUnregisterPolicyChangeNotification(long long)
@ stdcall MD4Final(ptr) ntdll.MD4Final
@ stdcall MD4Init(ptr) ntdll.MD4Init
@ stdcall MD4Update(ptr ptr long) ntdll.MD4Update
@ stdcall MD5Final(ptr) ntdll.MD5Final
@ stdcall MD5Init(ptr) ntdll.MD5Init
@ stdcall MD5Update(ptr ptr long) ntdll.MD5Update
# @ stub MIDL_user_free_Ext
# @ stub MSChapSrvChangePassword
# @ stub MSChapSrvChangePassword2
@ stdcall -import MakeAbsoluteSD(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
# @ stub MakeAbsoluteSD2
@ stdcall -import MakeSelfRelativeSD(ptr ptr ptr)
@ stdcall -import MapGenericMask(ptr ptr)
@ stdcall NotifyBootConfigStatus(long)
@ stdcall NotifyChangeEventLog (long long)
# @ stub NotifyServiceStatusChange
# @ stub NotifyServiceStatusChangeA
@ stdcall -import NotifyServiceStatusChangeW(ptr long ptr)
# @ stub NpGetUserName
@ stdcall ObjectCloseAuditAlarmA(str ptr long)
@ stdcall -import ObjectCloseAuditAlarmW(wstr ptr long)
# @ stub ObjectDeleteAuditAlarmA
@ stdcall -import ObjectDeleteAuditAlarmW(wstr ptr long)
@ stdcall ObjectOpenAuditAlarmA(str ptr str str ptr long long long ptr long long ptr)
@ stdcall -import ObjectOpenAuditAlarmW(wstr ptr wstr wstr ptr long long long ptr long long ptr)
@ stdcall ObjectPrivilegeAuditAlarmA(str ptr long long ptr long)
@ stdcall -import ObjectPrivilegeAuditAlarmW(wstr ptr long long ptr long)
@ stdcall OpenBackupEventLogA (str str)
@ stdcall OpenBackupEventLogW (wstr wstr)
@ stdcall OpenEncryptedFileRawA(str long ptr)
@ stdcall OpenEncryptedFileRawW(wstr long ptr)
@ stdcall OpenEventLogA (str str)
@ stdcall OpenEventLogW (wstr wstr)
@ stdcall -import OpenProcessToken(long long ptr)
@ stdcall -import OpenSCManagerA(str str long)
@ stdcall -import OpenSCManagerW(wstr wstr long)
@ stdcall -import OpenServiceA(long str long)
@ stdcall -import OpenServiceW(long wstr long)
@ stdcall -import OpenThreadToken(long long long ptr)
@ stdcall OpenThreadWaitChainSession(long ptr)
@ stdcall -ret64 OpenTraceA(ptr)
@ stdcall -ret64 -import OpenTraceW(ptr)
# @ stub OperationEnd
# @ stub OperationStart
@ stdcall PerfAddCounters(long ptr long)
@ stdcall PerfCloseQueryHandle(long)
@ stdcall -import PerfCreateInstance(long ptr wstr long)
# @ stub PerfDecrementULongCounterValue
# @ stub PerfDecrementULongLongCounterValue
# @ stub PerfDeleteCounters
@ stdcall -import PerfDeleteInstance(long ptr)
# @ stub PerfEnumerateCounterSet
# @ stub PerfEnumerateCounterSetInstances
# @ stub PerfIncrementULongCounterValue
# @ stub PerfIncrementULongLongCounterValue
@ stdcall PerfOpenQueryHandle(wstr ptr)
@ stdcall PerfQueryCounterData(long ptr long ptr)
# @ stub PerfQueryCounterInfo
# @ stub PerfQueryCounterSetRegistrationInfo
# @ stub PerfQueryInstance
# @ stub PerfRegCloseKey
# @ stub PerfRegEnumKey
# @ stub PerfRegEnumValue
# @ stub PerfRegQueryInfoKey
# @ stub PerfRegQueryValue
# @ stub PerfRegSetValue
@ stdcall -import PerfSetCounterRefValue(long ptr long ptr)
@ stdcall -import PerfSetCounterSetInfo(long ptr long)
@ stdcall -import PerfSetULongCounterValue(long ptr long long)
@ stdcall -import PerfSetULongLongCounterValue(long ptr long int64)
@ stdcall -import PerfStartProvider(ptr ptr ptr)
@ stdcall -import PerfStartProviderEx(ptr ptr ptr)
@ stdcall -import PerfStopProvider(long)
@ stdcall -import PrivilegeCheck(ptr ptr ptr)
@ stdcall PrivilegedServiceAuditAlarmA(str str long ptr long)
@ stdcall -import PrivilegedServiceAuditAlarmW(wstr wstr long ptr long)
# @ stub ProcessIdleTasks
# @ stub ProcessIdleTasksW
@ stdcall -import ProcessTrace(ptr long ptr ptr)
@ stdcall -import QueryAllTracesA(ptr long ptr)
@ stdcall -import QueryAllTracesW(ptr long ptr)
# @ stub QueryLocalUserServiceName
# @ stub QueryRecoveryAgentsOnEncryptedFile
# @ stub QuerySecurityAccessMask
@ stdcall -import QueryServiceConfig2A(long long ptr long ptr)
@ stdcall -import QueryServiceConfig2W(long long ptr long ptr)
@ stdcall -import QueryServiceConfigA(long ptr long ptr)
@ stdcall -import QueryServiceConfigW(long ptr long ptr)
# @ stub QueryServiceDynamicInformation
@ stdcall QueryServiceLockStatusA(long ptr long ptr)
@ stdcall QueryServiceLockStatusW(long ptr long ptr)
@ stdcall -import QueryServiceObjectSecurity(long long ptr long ptr)
@ stdcall -import QueryServiceStatus(long ptr)
@ stdcall -import QueryServiceStatusEx (long long ptr long ptr)
@ stdcall QueryTraceA(int64 str ptr)
@ stdcall QueryTraceW(int64 wstr ptr)
# @ stub QueryUserServiceName
# @ stub QueryUsersOnEncryptedFile
@ stdcall QueryWindows31FilesMigration(long)
@ stdcall ReadEncryptedFileRaw(ptr ptr ptr)
@ stdcall ReadEventLogA (long long long ptr long ptr ptr)
@ stdcall ReadEventLogW (long long long ptr long ptr ptr)
@ stdcall -import RegCloseKey(long)
@ stdcall RegConnectRegistryA(str long ptr)
# @ stub RegConnectRegistryExA
# @ stub RegConnectRegistryExW
@ stdcall RegConnectRegistryW(wstr long ptr)
@ stdcall RegCopyTreeA(long str long)
@ stdcall -import RegCopyTreeW(long wstr long)
@ stdcall RegCreateKeyA(long str ptr)
@ stdcall -import RegCreateKeyExA(long str long ptr long long ptr ptr ptr)
@ stdcall -import RegCreateKeyExW(long wstr long ptr long long ptr ptr ptr)
@ stdcall RegCreateKeyTransactedA(long str long ptr long long ptr ptr ptr long ptr)
@ stdcall RegCreateKeyTransactedW(long wstr long ptr long long ptr ptr ptr long ptr)
@ stdcall RegCreateKeyW(long wstr ptr)
@ stdcall RegDeleteKeyA(long str)
@ stdcall -import RegDeleteKeyExA(long str long long)
@ stdcall -import RegDeleteKeyExW(long wstr long long)
# @ stub RegDeleteKeyTransactedA
# @ stub RegDeleteKeyTransactedW
@ stdcall -import RegDeleteKeyValueA(long str str)
@ stdcall -import RegDeleteKeyValueW(long wstr wstr)
@ stdcall RegDeleteKeyW(long wstr)
@ stdcall -import RegDeleteTreeA(long str)
@ stdcall -import RegDeleteTreeW(long wstr)
@ stdcall -import RegDeleteValueA(long str)
@ stdcall -import RegDeleteValueW(long wstr)
@ stdcall RegDisablePredefinedCache()
# @ stub RegDisablePredefinedCacheEx
@ stdcall RegDisableReflectionKey(ptr)
@ stdcall RegEnableReflectionKey(ptr)
@ stdcall RegEnumKeyA(long long ptr long)
@ stdcall -import RegEnumKeyExA(long long ptr ptr ptr ptr ptr ptr)
@ stdcall -import RegEnumKeyExW(long long ptr ptr ptr ptr ptr ptr)
@ stdcall RegEnumKeyW(long long ptr long)
@ stdcall -import RegEnumValueA(long long ptr ptr ptr ptr ptr ptr)
@ stdcall -import RegEnumValueW(long long ptr ptr ptr ptr ptr ptr)
@ stdcall -import RegFlushKey(long)
@ stdcall -import RegGetKeySecurity(long long ptr ptr)
@ stdcall -import RegGetValueA(long str str long ptr ptr ptr)
@ stdcall -import RegGetValueW(long wstr wstr long ptr ptr ptr)
@ stdcall -import RegLoadAppKeyA(str ptr long long long)
@ stdcall -import RegLoadAppKeyW(wstr ptr long long long)
@ stdcall -import RegLoadKeyA(long str str)
@ stdcall -import RegLoadKeyW(long wstr wstr)
@ stdcall -import RegLoadMUIStringA(long str str long ptr long str)
@ stdcall -import RegLoadMUIStringW(long wstr wstr long ptr long wstr)
@ stdcall -import RegNotifyChangeKeyValue(long long long long long)
@ stdcall -import RegOpenCurrentUser(long ptr)
@ stdcall RegOpenKeyA(long str ptr)
@ stdcall -import RegOpenKeyExA(long str long long ptr)
@ stdcall -import RegOpenKeyExW(long wstr long long ptr)
# @ stub RegOpenKeyTransactedA
# @ stub RegOpenKeyTransactedW
@ stdcall RegOpenKeyW(long wstr ptr)
@ stdcall -import RegOpenUserClassesRoot(ptr long long ptr)
@ stdcall RegOverridePredefKey(long long)
@ stdcall -import RegQueryInfoKeyA(long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall -import RegQueryInfoKeyW(long ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RegQueryMultipleValuesA(long ptr long ptr ptr)
@ stdcall RegQueryMultipleValuesW(long ptr long ptr ptr)
@ stdcall RegQueryReflectionKey(long ptr)
@ stdcall RegQueryValueA(long str ptr ptr)
@ stdcall -import RegQueryValueExA(long str ptr ptr ptr ptr)
@ stdcall -import RegQueryValueExW(long wstr ptr ptr ptr ptr)
@ stdcall RegQueryValueW(long wstr ptr ptr)
@ stdcall RegRemapPreDefKey(long long)
@ stdcall RegRenameKey(long wstr wstr)
@ stdcall RegReplaceKeyA(long str str str)
@ stdcall RegReplaceKeyW(long wstr wstr wstr)
@ stdcall -import RegRestoreKeyA(long str long)
@ stdcall -import RegRestoreKeyW(long wstr long)
@ stdcall RegSaveKeyA(long str ptr)
@ stdcall -import RegSaveKeyExA(long str ptr long)
@ stdcall -import RegSaveKeyExW(long wstr ptr long)
@ stdcall RegSaveKeyW(long wstr ptr)
@ stdcall -import RegSetKeySecurity(long long ptr)
@ stdcall -import RegSetKeyValueA(long str str long ptr long)
@ stdcall -import RegSetKeyValueW(long wstr wstr long ptr long)
@ stdcall RegSetValueA(long str long str long)
@ stdcall -import RegSetValueExA(long str long long ptr long)
@ stdcall -import RegSetValueExW(long wstr long long ptr long)
@ stdcall RegSetValueW(long wstr long wstr long)
@ stdcall -import RegUnLoadKeyA(long str)
@ stdcall -import RegUnLoadKeyW(long wstr)
@ stdcall RegisterEventSourceA(str str)
@ stdcall RegisterEventSourceW(wstr wstr)
# @ stub RegisterIdleTask
@ stdcall -import RegisterServiceCtrlHandlerA(str ptr)
@ stdcall -import RegisterServiceCtrlHandlerExA(str ptr ptr)
@ stdcall -import RegisterServiceCtrlHandlerExW(wstr ptr ptr)
@ stdcall -import RegisterServiceCtrlHandlerW(wstr ptr)
@ stdcall RegisterTraceGuidsA(ptr ptr ptr long ptr str str ptr) ntdll.EtwRegisterTraceGuidsA
@ stdcall RegisterTraceGuidsW(ptr ptr ptr long ptr wstr wstr ptr) ntdll.EtwRegisterTraceGuidsW
@ stdcall RegisterWaitChainCOMCallback(ptr ptr)
# @ stub RemoteRegEnumKeyWrapper
# @ stub RemoteRegEnumValueWrapper
# @ stub RemoteRegQueryInfoKeyWrapper
# @ stub RemoteRegQueryValueWrapper
# @ stub RemoveTraceCallback
# @ stub RemoveUsersFromEncryptedFile
@ stdcall ReportEventA(long long long long ptr long long ptr ptr)
@ stdcall ReportEventW(long long long long ptr long long ptr ptr)
@ stdcall -import RevertToSelf()
# @ stub SafeBaseRegGetKeySecurity
@ stdcall SaferCloseLevel(ptr)
@ stdcall SaferComputeTokenFromLevel(ptr ptr ptr long ptr)
@ stdcall SaferCreateLevel(long long long ptr ptr)
# @ stub SaferGetLevelInformation
@ stdcall SaferGetPolicyInformation(long long long ptr ptr ptr)
@ stdcall SaferIdentifyLevel(long ptr ptr ptr)
# @ stub SaferRecordEventLogEntry
@ stdcall SaferSetLevelInformation(ptr long ptr long)
# @ stub SaferSetPolicyInformation
# @ stub SaferiChangeRegistryScope
# @ stub SaferiCompareTokenLevels
# @ stub SaferiIsDllAllowed
@ stdcall SaferiIsExecutableFileType(wstr long)
# @ stub SaferiPopulateDefaultsInRegistry
# @ stub SaferiRecordEventLogEntry
# @ stub SaferiReplaceProcessThreadTokens
# @ stub SaferiSearchMatchingHashRules
@ stdcall -import SetAclInformation(ptr ptr long long)
# @ stub SetEncryptedFileMetadata
# @ stub SetEntriesInAccessListA
# @ stub SetEntriesInAccessListW
@ stdcall SetEntriesInAclA(long ptr ptr ptr)
@ stdcall SetEntriesInAclW(long ptr ptr ptr)
# @ stub SetEntriesInAuditListA
# @ stub SetEntriesInAuditListW
@ stdcall SetFileSecurityA(str long ptr )
@ stdcall -import SetFileSecurityW(wstr long ptr)
# @ stub SetInformationCodeAuthzLevelW
# @ stub SetInformationCodeAuthzPolicyW
@ stdcall -import SetKernelObjectSecurity(long long ptr)
@ stdcall SetNamedSecurityInfoA(str long long ptr ptr ptr ptr)
# @ stub SetNamedSecurityInfoExA
# @ stub SetNamedSecurityInfoExW
@ stdcall SetNamedSecurityInfoW(wstr long long ptr ptr ptr ptr)
@ stdcall -import SetPrivateObjectSecurity(long ptr ptr ptr long)
@ stdcall -import SetPrivateObjectSecurityEx(long ptr ptr long ptr long)
# @ stub SetSecurityAccessMask
@ stdcall -import SetSecurityDescriptorControl(ptr long long)
@ stdcall -import SetSecurityDescriptorDacl(ptr long ptr long)
@ stdcall -import SetSecurityDescriptorGroup (ptr ptr long)
@ stdcall -import SetSecurityDescriptorOwner (ptr ptr long)
# @ stub SetSecurityDescriptorRMControl
@ stdcall -import SetSecurityDescriptorSacl(ptr long ptr long)
@ stdcall SetSecurityInfo (long long long ptr ptr ptr ptr)
# @ stub SetSecurityInfoExA
# @ stub SetSecurityInfoExW
@ stdcall SetServiceBits(long long long long)
@ stdcall -import SetServiceObjectSecurity(long long ptr)
@ stdcall -import SetServiceStatus(long ptr)
@ stdcall -import SetThreadToken(ptr ptr)
@ stdcall -import SetTokenInformation(long long ptr long)
# @ stub SetTraceCallback
# @ stub SetUserFileEncryptionKey
# @ stub SetUserFileEncryptionKeyEx
@ stdcall -import StartServiceA(long long ptr)
@ stdcall -import StartServiceCtrlDispatcherA(ptr)
@ stdcall -import StartServiceCtrlDispatcherW(ptr)
@ stdcall -import StartServiceW(long long ptr)
@ stdcall -import StartTraceA(ptr str ptr)
@ stdcall -import StartTraceW(ptr wstr ptr)
@ stdcall StopTraceA(int64 str ptr)
@ stdcall -import StopTraceW(int64 wstr ptr)
@ stdcall SynchronizeWindows31FilesAndWindowsNTRegistry(long long long long)
@ stdcall SystemFunction001(ptr ptr ptr) cryptbase.SystemFunction001
@ stdcall SystemFunction002(ptr ptr ptr) cryptbase.SystemFunction002
@ stdcall SystemFunction003(ptr ptr) cryptbase.SystemFunction003
@ stdcall SystemFunction004(ptr ptr ptr) cryptbase.SystemFunction004
@ stdcall SystemFunction005(ptr ptr ptr) cryptbase.SystemFunction005
@ stdcall SystemFunction006(ptr ptr) cryptsp.SystemFunction006
@ stdcall SystemFunction007(ptr ptr) cryptsp.SystemFunction007
@ stdcall SystemFunction008(ptr ptr ptr) cryptsp.SystemFunction008
@ stdcall SystemFunction009(ptr ptr ptr) cryptsp.SystemFunction009
@ stdcall SystemFunction010(ptr ptr ptr) cryptsp.SystemFunction010
@ stdcall SystemFunction011(ptr ptr ptr) cryptsp.SystemFunction011
@ stdcall SystemFunction012(ptr ptr ptr) cryptsp.SystemFunction012
@ stdcall SystemFunction013(ptr ptr ptr) cryptsp.SystemFunction013
@ stdcall SystemFunction014(ptr ptr ptr) cryptsp.SystemFunction014
@ stdcall SystemFunction015(ptr ptr ptr) cryptsp.SystemFunction015
@ stdcall SystemFunction016(ptr ptr ptr) cryptsp.SystemFunction016
@ stdcall -import SystemFunction017(ptr ptr ptr) SystemFunction013
@ stdcall SystemFunction018(ptr ptr ptr) cryptsp.SystemFunction018
@ stdcall -import SystemFunction019(ptr ptr ptr) SystemFunction013
@ stdcall SystemFunction020(ptr ptr ptr) cryptsp.SystemFunction020
@ stdcall SystemFunction021(ptr ptr ptr) cryptsp.SystemFunction021
@ stdcall SystemFunction022(ptr ptr ptr) cryptsp.SystemFunction022
@ stdcall SystemFunction023(ptr ptr ptr) cryptsp.SystemFunction023
@ stdcall SystemFunction024(ptr ptr ptr) cryptsp.SystemFunction024
@ stdcall SystemFunction025(ptr ptr ptr) cryptsp.SystemFunction025
@ stdcall SystemFunction026(ptr ptr ptr) cryptsp.SystemFunction026
@ stdcall SystemFunction027(ptr ptr ptr) cryptsp.SystemFunction027
@ stdcall SystemFunction028(ptr ptr)
@ stdcall SystemFunction029(ptr ptr)
@ stdcall SystemFunction030(ptr ptr) cryptsp.SystemFunction030
@ stdcall SystemFunction031(ptr ptr) cryptsp.SystemFunction031
@ stdcall SystemFunction032(ptr ptr) cryptsp.SystemFunction032
@ stdcall SystemFunction033(ptr ptr)
@ stdcall SystemFunction034(ptr ptr)
@ stdcall SystemFunction035(str) cryptsp.SystemFunction035
@ stdcall SystemFunction036(ptr long) cryptbase.SystemFunction036
@ stdcall SystemFunction040(ptr long long) cryptbase.SystemFunction040
@ stdcall SystemFunction041(ptr long long) cryptbase.SystemFunction041
@ stdcall TraceEvent(int64 ptr) ntdll.EtwLogTraceEvent
@ stdcall TraceEventInstance(int64 ptr ptr ptr)
@ varargs TraceMessage(int64 long ptr long) ntdll.EtwTraceMessage
@ stdcall TraceMessageVa(int64 long ptr long ptr) ntdll.EtwTraceMessageVa
# @ stub TraceQueryInformation
@ stdcall -import TraceSetInformation(int64 long ptr long)
# @ stub TreeResetNamedSecurityInfoA
@ stdcall TreeResetNamedSecurityInfoW(wstr long long ptr ptr ptr ptr long ptr long ptr)
# @ stub TreeSetNamedSecurityInfoA
@ stdcall TreeSetNamedSecurityInfoW(wstr long long ptr ptr ptr ptr long ptr long ptr)
# @ stub TrusteeAccessToObjectA
# @ stub TrusteeAccessToObjectW
# @ stub UninstallApplication
@ stdcall UnlockServiceDatabase (ptr)
# @ stub UnregisterIdleTask
@ stdcall UnregisterTraceGuids(int64) ntdll.EtwUnregisterTraceGuids
@ stdcall UpdateTraceA(int64 str ptr)
@ stdcall UpdateTraceW(int64 wstr ptr)
# @ stub UsePinForEncryptedFilesA
# @ stub UsePinForEncryptedFilesW
# @ stub WaitServiceState
@ stdcall WdmWmiServiceMain(long ptr)
@ stdcall WmiCloseBlock(long)
# @ stub WmiCloseTraceWithCursor
# @ stub WmiConvertTimestamp
# @ stub WmiDevInstToInstanceNameA
# @ stub WmiDevInstToInstanceNameW
# @ stub WmiEnumerateGuids
@ stdcall WmiExecuteMethodA(long str long long ptr ptr ptr)
@ stdcall WmiExecuteMethodW(long wstr long long ptr ptr ptr)
# @ stub WmiFileHandleToInstanceNameA
# @ stub WmiFileHandleToInstanceNameW
@ stdcall WmiFreeBuffer(ptr)
# @ stub WmiGetFirstTraceOffset
# @ stub WmiGetNextEvent
# @ stub WmiGetTraceHeader
@ stdcall WmiMofEnumerateResourcesA(long ptr ptr)
@ stdcall WmiMofEnumerateResourcesW(long ptr ptr)
@ stdcall WmiNotificationRegistrationA(ptr long ptr long long)
@ stdcall WmiNotificationRegistrationW(ptr long ptr long long)
@ stdcall WmiOpenBlock(ptr long ptr)
# @ stub WmiOpenTraceWithCursor
# @ stub WmiParseTraceEvent
@ stdcall WmiQueryAllDataA(long ptr ptr)
# @ stub WmiQueryAllDataMultipleA
# @ stub WmiQueryAllDataMultipleW
@ stdcall WmiQueryAllDataW(long ptr ptr)
@ stdcall WmiQueryGuidInformation(long ptr)
# @ stub WmiQuerySingleInstanceA
# @ stub WmiQuerySingleInstanceMultipleA
# @ stub WmiQuerySingleInstanceMultipleW
@ stdcall WmiQuerySingleInstanceW(ptr wstr ptr ptr)
# @ stub WmiReceiveNotificationsA
# @ stub WmiReceiveNotificationsW
@ stdcall WmiSetSingleInstanceA(long str long long ptr)
@ stdcall WmiSetSingleInstanceW(long wstr long long ptr)
@ stdcall WmiSetSingleItemA(long str long long long ptr)
@ stdcall WmiSetSingleItemW(long wstr long long long ptr)
# @ stub Wow64Win32ApiEntry
@ stdcall WriteEncryptedFileRaw(ptr ptr ptr)
@ stdcall AuditComputeEffectivePolicyBySid(ptr ptr long ptr) sechost.AuditComputeEffectivePolicyBySid
@ stdcall AuditEnumerateCategories(ptr ptr) sechost.AuditEnumerateCategories
@ stdcall AuditEnumeratePerUserPolicy(ptr) sechost.AuditEnumeratePerUserPolicy
@ stdcall AuditEnumerateSubCategories(ptr long ptr ptr) sechost.AuditEnumerateSubCategories
@ stdcall AuditFree(ptr) sechost.AuditFree
@ stdcall AuditLookupCategoryNameW(ptr ptr) sechost.AuditLookupCategoryNameW
@ stdcall AuditLookupSubCategoryNameW(ptr ptr) sechost.AuditLookupSubCategoryNameW
@ stdcall AuditQueryGlobalSaclW(wstr ptr) sechost.AuditQueryGlobalSaclW
@ stdcall AuditQueryPerUserPolicy(ptr ptr long ptr) sechost.AuditQueryPerUserPolicy
@ stdcall AuditQuerySecurity(long ptr) sechost.AuditQuerySecurity
@ stdcall AuditSetGlobalSaclW(wstr ptr) sechost.AuditSetGlobalSaclW
@ stdcall AuditSetPerUserPolicy(ptr ptr long) sechost.AuditSetPerUserPolicy
@ stdcall AuditSetSecurity(long ptr) sechost.AuditSetSecurity
@ stdcall AuditSetSystemPolicy(ptr long) sechost.AuditSetSystemPolicy
@ stdcall ControlServiceExA(long long long ptr) sechost.ControlServiceExA
@ stdcall ControlServiceExW(long long long ptr) sechost.ControlServiceExW
@ stdcall ConvertSDToStringSDRootDomainW(ptr ptr long long ptr ptr) sechost.ConvertSDToStringSDRootDomainW
@ stdcall ConvertStringSDToSDDomainA(ptr ptr str long ptr ptr) sechost.ConvertStringSDToSDDomainA
@ stdcall ConvertStringSDToSDDomainW(ptr ptr wstr long ptr ptr) sechost.ConvertStringSDToSDDomainW
@ stdcall ConvertStringSDToSDRootDomainW(ptr wstr long ptr ptr) sechost.ConvertStringSDToSDRootDomainW
@ stdcall CreateServiceEx(long wstr wstr long long long long wstr wstr ptr wstr wstr wstr ptr) sechost.CreateServiceEx
@ stdcall CredBackupCredentials(ptr wstr ptr long long) sechost.CredBackupCredentials
@ stdcall CredEncryptAndMarshalBinaryBlob(ptr ptr ptr) sechost.CredEncryptAndMarshalBinaryBlob
@ stdcall CredFindBestCredentialA(str long long ptr) sechost.CredFindBestCredentialA
@ stdcall CredFindBestCredentialW(wstr long long ptr) sechost.CredFindBestCredentialW
@ stdcall CredGetTargetInfoA(str long ptr) sechost.CredGetTargetInfoA
@ stdcall CredGetTargetInfoW(wstr long ptr) sechost.CredGetTargetInfoW
@ stdcall CredIsProtectedA(str ptr) sechost.CredIsProtectedA
@ stdcall CredIsProtectedW(wstr ptr) sechost.CredIsProtectedW
@ stdcall CredProfileLoadedEx(long) sechost.CredProfileLoadedEx
@ stdcall CredProfileUnloaded() sechost.CredProfileUnloaded
@ stdcall CredProtectA(long str long str ptr ptr) sechost.CredProtectA
@ stdcall CredProtectW(long wstr long wstr ptr ptr) sechost.CredProtectW
@ stdcall CredReadByTokenHandle(ptr wstr long long ptr) sechost.CredReadByTokenHandle
@ stdcall CredRestoreCredentials(wstr ptr long long) sechost.CredRestoreCredentials
@ stdcall CredUnprotectA(long str long str ptr) sechost.CredUnprotectA
@ stdcall CredUnprotectW(long wstr long wstr ptr) sechost.CredUnprotectW
@ stdcall CredWriteDomainCredentialsA(ptr ptr long) sechost.CredWriteDomainCredentialsA
@ stdcall CredWriteDomainCredentialsW(ptr ptr long) sechost.CredWriteDomainCredentialsW
@ stdcall CredpConvertCredential(long long ptr ptr) sechost.CredpConvertCredential
@ stdcall CredpConvertOneCredentialSize(ptr long) sechost.CredpConvertOneCredentialSize
@ stdcall CredpConvertTargetInfo(long ptr ptr ptr) sechost.CredpConvertTargetInfo
@ stdcall CredpDecodeCredential(ptr) sechost.CredpDecodeCredential
@ stdcall CredpEncodeCredential(ptr) sechost.CredpEncodeCredential
@ stdcall CredpEncodeSecret(ptr ptr long ptr ptr) sechost.CredpEncodeSecret
@ stdcall EventAccessControl(ptr long ptr long long) sechost.EventAccessControl
@ stdcall EventAccessQuery(ptr ptr ptr) sechost.EventAccessQuery
@ stdcall EventAccessRemove(ptr) sechost.EventAccessRemove
@ stdcall I_QueryTagInformation(wstr long ptr) sechost.I_QueryTagInformation
@ stdcall I_ScIsSecurityProcess() sechost.I_ScIsSecurityProcess
@ stdcall I_ScPnPGetServiceName(ptr ptr long) sechost.I_ScPnPGetServiceName
@ stdcall I_ScQueryServiceConfig(wstr long ptr) sechost.I_ScQueryServiceConfig
@ stdcall I_ScRegisterPreshutdownRestart(ptr long) sechost.I_ScRegisterPreshutdownRestart
@ stdcall I_ScReparseServiceDatabase(ptr) sechost.I_ScReparseServiceDatabase
@ stdcall I_ScSendPnPMessage(ptr long long ptr long ptr ptr) sechost.I_ScSendPnPMessage
@ stdcall I_ScSendTSMessage(long long long ptr) sechost.I_ScSendTSMessage
@ stdcall I_ScSetServiceBitsW(ptr long long long wstr) sechost.I_ScSetServiceBitsW
@ stdcall I_ScValidatePnPService(wstr wstr long ptr) sechost.I_ScValidatePnPService
@ stdcall LogonUserExExW(wstr wstr wstr long long ptr ptr ptr ptr ptr ptr) sspicli.LogonUserExExW
@ stdcall LsaICLookupNamesWithCreds(wstr wstr long ptr long long ptr ptr ptr long ptr long) sechost.LsaICLookupNamesWithCreds
@ stdcall LsaICLookupSidsWithCreds(wstr wstr long ptr long ptr ptr ptr long ptr long long) sechost.LsaICLookupSidsWithCreds
@ stdcall LsaLookupSids2(ptr long long ptr ptr ptr) sechost.LsaLookupSids2
@ stdcall NotifyServiceStatusChange(ptr long ptr) sechost.NotifyServiceStatusChange
@ stdcall NotifyServiceStatusChangeA(ptr long ptr) sechost.NotifyServiceStatusChangeA
@ stdcall QueryLocalUserServiceName(wstr ptr ptr) sechost.QueryLocalUserServiceName
@ stdcall QueryServiceDynamicInformation(ptr long ptr) sechost.QueryServiceDynamicInformation
@ stdcall QueryTraceProcessingHandle(int64 long ptr long ptr long ptr) sechost.QueryTraceProcessingHandle
@ stdcall QueryUserServiceName(wstr ptr ptr ptr long) sechost.QueryUserServiceName
@ stdcall QueryUserServiceNameForContext(wstr ptr ptr ptr long) sechost.QueryUserServiceNameForContext
@ stdcall RemoveTraceCallback(ptr) sechost.RemoveTraceCallback
@ stdcall SetTraceCallback(ptr ptr) sechost.SetTraceCallback
@ stdcall TraceQueryInformation(int64 long ptr long ptr) sechost.TraceQueryInformation
@ stdcall WaitServiceState(ptr long long ptr) sechost.WaitServiceState
@ stdcall AccessCheckByTypeAndAuditAlarmA(str ptr str str ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AccessCheckByTypeAndAuditAlarmW(wstr ptr wstr wstr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AccessCheckByTypeResultList(ptr ptr ptr long ptr long ptr ptr ptr ptr ptr)
@ stdcall AccessCheckByTypeResultListAndAuditAlarmA(str ptr str str ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AccessCheckByTypeResultListAndAuditAlarmByHandleA(str ptr ptr str str ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AccessCheckByTypeResultListAndAuditAlarmByHandleW(wstr ptr ptr wstr wstr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AccessCheckByTypeResultListAndAuditAlarmW(wstr ptr wstr wstr ptr ptr long long long ptr long ptr long ptr ptr ptr)
@ stdcall AddUsersToEncryptedFile(wstr ptr)
@ stdcall AddUsersToEncryptedFileEx(wstr ptr long ptr)
@ stdcall AuditComputeEffectivePolicyByToken(ptr ptr long ptr)
@ stdcall AuditLookupCategoryGuidFromCategoryId(long ptr)
@ stdcall AuditLookupCategoryIdFromCategoryGuid(ptr ptr)
@ stdcall AuditLookupCategoryNameA(ptr ptr)
@ stdcall AuditLookupSubCategoryNameA(ptr ptr)
@ stdcall AuditQueryGlobalSaclA(str ptr)
@ stdcall AuditSetGlobalSaclA(str ptr)
@ stdcall BuildImpersonateExplicitAccessWithNameA(ptr str ptr long long long)
@ stdcall BuildImpersonateExplicitAccessWithNameW(ptr wstr ptr long long long)
@ stdcall BuildImpersonateTrusteeA(ptr ptr)
@ stdcall BuildImpersonateTrusteeW(ptr ptr)
@ stdcall CancelOverlappedAccess(ptr)
@ stdcall CheckForHiberboot(ptr long)
@ stdcall CloseCodeAuthzLevel(ptr) SaferCloseLevel
@ stdcall CloseThreadWaitChainSession(ptr)
@ stdcall ComputeAccessTokenFromCodeAuthzLevel(ptr ptr ptr long ptr) SaferComputeTokenFromLevel
@ stdcall ConvertAccessToSecurityDescriptorA(ptr ptr str str ptr)
@ stdcall ConvertAccessToSecurityDescriptorW(ptr ptr wstr wstr ptr)
@ stdcall ConvertSDToStringSDDomainW(ptr ptr ptr long long ptr ptr)
@ stdcall ConvertSDToStringSDRootDomainA(ptr ptr long long ptr ptr)
@ stdcall ConvertSecurityDescriptorToAccessA(ptr long ptr ptr ptr ptr ptr)
@ stdcall ConvertSecurityDescriptorToAccessNamedA(str long ptr ptr ptr ptr ptr)
@ stdcall ConvertSecurityDescriptorToAccessNamedW(wstr long ptr ptr ptr ptr ptr)
@ stdcall ConvertSecurityDescriptorToAccessW(ptr long ptr ptr ptr ptr ptr)
@ stdcall ConvertStringSDToSDRootDomainA(ptr str long ptr ptr)
@ stdcall CreateCodeAuthzLevel(long long long ptr ptr) SaferCreateLevel
@ stdcall CreateTraceInstanceId(ptr ptr)
@ stdcall CredRenameA(str str long long)
@ stdcall CredRenameW(wstr wstr long long)
@ stdcall CveEventWrite(wstr wstr)
@ stdcall DuplicateEncryptionInfoFile(wstr wstr long long ptr)
@ stdcall EncryptedFileKeyInfo(wstr long ptr)
@ stdcall EncryptionDisable(wstr long)
@ stdcall EventWriteEndScenario(int64 ptr long ptr)
@ stdcall EventWriteStartScenario(int64 ptr long ptr)
@ stdcall FlushEfsCache(wstr)
@ stdcall FreeEncryptedFileKeyInfo(ptr)
@ stdcall FreeEncryptedFileMetadata(ptr)
@ stdcall FreeEncryptionCertificateHashList(ptr)
@ stdcall FreeInheritedFromArray(ptr long ptr)
@ stdcall GetAccessPermissionsForObjectA(str long str str ptr ptr ptr ptr ptr)
@ stdcall GetAccessPermissionsForObjectW(wstr long wstr wstr ptr ptr ptr ptr ptr)
@ stdcall GetEncryptedFileMetadata(wstr ptr ptr)
@ stdcall GetInformationCodeAuthzLevelW(ptr long ptr long ptr) SaferGetLevelInformation
@ stdcall GetInformationCodeAuthzPolicyW(long long long ptr ptr ptr) SaferGetPolicyInformation
@ stdcall GetInheritanceSourceA(str long long long ptr long ptr ptr ptr ptr)
@ stdcall GetInheritanceSourceW(wstr long long long ptr long ptr ptr ptr ptr)
@ stdcall GetLocalManagedApplicationData(wstr ptr ptr)
@ stdcall GetLocalManagedApplications(long ptr ptr)
@ stdcall GetManagedApplicationCategories(long ptr)
@ stdcall GetManagedApplications(ptr long long ptr ptr)
@ stdcall GetMultipleTrusteeA(ptr)
@ stdcall GetMultipleTrusteeOperationA(ptr)
@ stdcall GetMultipleTrusteeOperationW(ptr)
@ stdcall GetMultipleTrusteeW(ptr)
@ stdcall GetOverlappedAccessResults(ptr long ptr ptr)
@ stdcall GetSecurityDescriptorRMControl(ptr ptr)
@ stdcall GetStringConditionFromBinary(ptr long long ptr)
@ stdcall I_ScGetCurrentGroupStateW(ptr wstr ptr)
@ stdcall IdentifyCodeAuthzLevelW(long ptr ptr ptr ptr) SaferIdentifyLevel
@ stdcall IsTokenUntrusted(ptr)
@ stdcall IsValidRelativeSecurityDescriptor(ptr long long)
@ stdcall LogoffSecondaryUserFromSessionW(ptr)
@ stdcall LogonSecondaryUserIntoSessionW(wstr wstr wstr long ptr)
@ stdcall LogonUserExA(str str str long long ptr ptr ptr ptr ptr)
@ stdcall LogonUserExW(wstr wstr wstr long long ptr ptr ptr ptr ptr)
@ stdcall LsaClearAuditLog(ptr)
@ stdcall LsaConfigureAutoLogonCredentials()
@ stdcall LsaDisableUserArso(ptr)
@ stdcall LsaEnableUserArso(ptr)
@ stdcall LsaGetAppliedCAPIDs(ptr ptr ptr)
@ stdcall LsaGetDeviceRegistrationInfo(ptr)
@ stdcall LsaGetQuotasForAccount(ptr ptr)
@ stdcall LsaGetRemoteUserName(ptr ptr ptr)
@ stdcall LsaInvokeTrustScanner(ptr ptr ptr ptr)
@ stdcall LsaIsUserArsoAllowed(ptr)
@ stdcall LsaIsUserArsoEnabled(ptr ptr)
@ stdcall LsaLookupPrivilegeValue(ptr ptr ptr)
@ stdcall LsaManageSidNameMapping(long ptr ptr)
@ stdcall LsaOpenPolicySce(ptr ptr long ptr)
@ stdcall LsaProfileDeleted(ptr)
@ stdcall LsaPurgeLocalSystemAccessTable()
@ stdcall LsaQueryCAPs(ptr long ptr ptr)
@ stdcall LsaQueryDomainInformationPolicy(ptr long ptr)
@ stdcall LsaQueryForestTrustInformation(ptr ptr ptr)
@ stdcall LsaQueryForestTrustInformation2(ptr ptr long ptr)
@ stdcall LsaQueryLocalSystemAccess(ptr ptr)
@ stdcall LsaQueryLocalSystemAccessAll(ptr)
@ stdcall LsaQuerySecurityObject(ptr long ptr)
@ stdcall LsaSetCAPs(ptr long long)
@ stdcall LsaSetDomainInformationPolicy(ptr long ptr)
@ stdcall LsaSetForestTrustInformation(ptr ptr ptr long ptr)
@ stdcall LsaSetForestTrustInformation2(ptr ptr long ptr long ptr)
@ stdcall LsaSetLocalSystemAccess(ptr)
@ stdcall LsaSetQuotasForAccount(ptr ptr)
@ stdcall LsaSetSecurityObject(ptr long ptr)
@ stdcall LsaValidateProcUniqueLuid(ptr)
@ stdcall MIDL_user_free_Ext(ptr)
@ stdcall MSChapSrvChangePassword(wstr wstr long ptr ptr ptr ptr)
@ stdcall MSChapSrvChangePassword2(wstr wstr ptr ptr long ptr ptr)
@ stdcall MakeAbsoluteSD2(ptr ptr)
@ stdcall NpGetUserName(ptr wstr long)
@ stdcall ObjectDeleteAuditAlarmA(str ptr long)
@ stdcall OperationEnd(ptr)
@ stdcall OperationStart(ptr)
@ stdcall PerfDecrementULongCounterValue(ptr ptr long long)
@ stdcall PerfDecrementULongLongCounterValue(ptr ptr long int64)
@ stdcall PerfDeleteCounters(ptr ptr long)
@ stdcall PerfEnumerateCounterSet(wstr ptr long ptr)
@ stdcall PerfEnumerateCounterSetInstances(wstr ptr ptr long ptr)
@ stdcall PerfIncrementULongCounterValue(ptr ptr long long)
@ stdcall PerfIncrementULongLongCounterValue(ptr ptr long int64)
@ stdcall PerfQueryCounterInfo(ptr ptr long ptr)
@ stdcall PerfQueryCounterSetRegistrationInfo(wstr ptr long long ptr long ptr)
@ stdcall PerfQueryInstance(ptr ptr wstr long)
@ stdcall ProcessIdleTasks()
@ stdcall ProcessIdleTasksW(ptr ptr wstr long)
@ stdcall QueryRecoveryAgentsOnEncryptedFile(wstr ptr)
@ stdcall QuerySecurityAccessMask(long ptr)
@ stdcall QueryUsersOnEncryptedFile(wstr ptr)
@ stdcall RegConnectRegistryExA(str long long ptr)
@ stdcall RegConnectRegistryExW(wstr long long ptr)
@ stdcall RegDeleteKeyTransactedA(long str long long ptr ptr)
@ stdcall RegDeleteKeyTransactedW(long wstr long long ptr ptr)
@ stdcall RegDisablePredefinedCacheEx()
@ stdcall RegOpenKeyTransactedA(long str long long ptr ptr ptr)
@ stdcall RegOpenKeyTransactedW(long wstr long long ptr ptr ptr)
@ stdcall RegisterIdleTask(long ptr ptr ptr)
@ stdcall RemoveUsersFromEncryptedFile(wstr ptr)
@ stdcall SaferGetLevelInformation(ptr long ptr long ptr)
@ stdcall SaferRecordEventLogEntry(ptr wstr ptr)
@ stdcall SaferSetPolicyInformation(long long long ptr ptr)
@ stdcall SaferiChangeRegistryScope(ptr long)
@ stdcall SaferiCompareTokenLevels(ptr ptr ptr)
@ stdcall SaferiIsDllAllowed(ptr ptr)
@ stdcall SaferiPopulateDefaultsInRegistry(ptr long)
@ stdcall SaferiRecordEventLogEntry(ptr wstr ptr) SaferRecordEventLogEntry
@ stdcall SaferiSearchMatchingHashRules(long ptr long long ptr ptr)
@ stdcall SetEncryptedFileMetadata(wstr ptr ptr ptr long ptr)
@ stdcall SetEntriesInAccessListA(long ptr long str ptr ptr)
@ stdcall SetEntriesInAccessListW(long ptr long wstr ptr ptr)
@ stdcall SetEntriesInAuditListA(long ptr long str ptr ptr)
@ stdcall SetEntriesInAuditListW(long ptr long wstr ptr ptr)
@ stdcall SetInformationCodeAuthzLevelW(ptr long ptr long) SaferSetLevelInformation
@ stdcall SetInformationCodeAuthzPolicyW(long long long ptr ptr) SaferSetPolicyInformation
@ stdcall SetNamedSecurityInfoExA(str long long str ptr ptr str str ptr)
@ stdcall SetNamedSecurityInfoExW(wstr long long wstr ptr ptr wstr wstr ptr)
@ stdcall SetSecurityAccessMask(long ptr)
@ stdcall SetSecurityDescriptorRMControl(ptr ptr)
@ stdcall SetSecurityInfoExA(ptr long long str ptr ptr str str ptr)
@ stdcall SetSecurityInfoExW(ptr long long wstr ptr ptr wstr wstr ptr)
@ stdcall SetUserFileEncryptionKey(ptr)
@ stdcall SetUserFileEncryptionKeyEx(ptr long long ptr)
@ stdcall TreeResetNamedSecurityInfoA(str long long ptr ptr ptr ptr long ptr long ptr)
@ stdcall TreeSetNamedSecurityInfoA(str long long ptr ptr ptr ptr long ptr long ptr)
@ stdcall TrusteeAccessToObjectA(str long str long ptr ptr)
@ stdcall TrusteeAccessToObjectW(wstr long wstr long ptr ptr)
@ stdcall UninstallApplication(wstr long)
@ stdcall UnregisterIdleTask(ptr ptr ptr)
@ stdcall UsePinForEncryptedFilesA(ptr long ptr)
@ stdcall UsePinForEncryptedFilesW(ptr long ptr)
@ stdcall WmiDevInstToInstanceNameA(str long str long)
@ stdcall WmiDevInstToInstanceNameW(wstr long wstr long)
@ stdcall WmiEnumerateGuids(ptr ptr)
@ stdcall WmiFileHandleToInstanceNameA(ptr ptr ptr str)
@ stdcall WmiFileHandleToInstanceNameW(ptr ptr ptr wstr)
@ stdcall WmiQueryAllDataMultipleA(ptr long ptr ptr)
@ stdcall WmiQueryAllDataMultipleW(ptr long ptr ptr)
@ stdcall WmiQuerySingleInstanceA(ptr str ptr ptr)
@ stdcall WmiQuerySingleInstanceMultipleA(ptr ptr long ptr ptr)
@ stdcall WmiQuerySingleInstanceMultipleW(ptr ptr long ptr ptr)
@ stdcall WmiReceiveNotificationsA(long ptr ptr ptr)
@ stdcall WmiReceiveNotificationsW(long ptr ptr ptr)
@ stdcall BaseRegCloseKey(ptr)
@ stdcall BaseRegCreateKey(ptr ptr ptr long long ptr ptr ptr)
@ stdcall BaseRegDeleteKeyEx(ptr ptr long long)
@ stdcall BaseRegDeleteValue(ptr ptr)
@ stdcall BaseRegFlushKey(ptr)
@ stdcall BaseRegGetVersion(ptr ptr)
@ stdcall BaseRegLoadKey(ptr ptr ptr)
@ stdcall BaseRegOpenKey(ptr ptr long long ptr)
@ stdcall BaseRegRestoreKey(ptr ptr long)
@ stdcall BaseRegSaveKeyEx(ptr ptr ptr long)
@ stdcall BaseRegSetKeySecurity(ptr long ptr)
@ stdcall BaseRegSetValue(ptr ptr long ptr long)
@ stdcall BaseRegUnLoadKey(ptr ptr)
@ stdcall PerfRegCloseKey(ptr)
@ stdcall PerfRegEnumKey(ptr long ptr ptr ptr ptr)
@ stdcall PerfRegEnumValue(ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall PerfRegQueryInfoKey(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall PerfRegQueryValue(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall PerfRegSetValue(ptr wstr long long ptr long)
@ stdcall RemoteRegEnumKeyWrapper(ptr long ptr ptr ptr)
@ stdcall RemoteRegEnumValueWrapper(ptr long ptr ptr ptr ptr ptr)
@ stdcall RemoteRegQueryInfoKeyWrapper(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall RemoteRegQueryMultipleValues2Wrapper(ptr ptr long ptr ptr ptr)
@ stdcall RemoteRegQueryMultipleValuesWrapper(ptr ptr long ptr ptr)
@ stdcall RemoteRegQueryValueWrapper(ptr ptr ptr ptr ptr ptr)
@ stdcall SafeBaseRegGetKeySecurity(ptr long ptr ptr)
