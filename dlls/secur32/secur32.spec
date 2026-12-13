1 stdcall SecDeleteUserModeContext(ptr) sspicli.SecDeleteUserModeContext
2 stdcall SecInitUserModeContext(ptr ptr) sspicli.SecInitUserModeContext

@ stdcall AcceptSecurityContext(ptr ptr ptr long long ptr ptr ptr ptr)
@ stdcall AcquireCredentialsHandleA(str str long ptr ptr ptr ptr ptr ptr)
@ stdcall AcquireCredentialsHandleW(wstr wstr long ptr ptr ptr ptr ptr ptr)
@ stdcall AddCredentialsA(ptr str str long ptr ptr ptr ptr)
@ stdcall AddCredentialsW(ptr wstr wstr long ptr ptr ptr ptr)
@ stdcall AddSecurityPackageA(str ptr)
@ stdcall AddSecurityPackageW(wstr ptr)
@ stdcall ApplyControlToken(ptr ptr)
@ stdcall ChangeAccountPasswordA(str str str str str long long ptr) sspicli.ChangeAccountPasswordA
@ stdcall ChangeAccountPasswordW(wstr wstr wstr wstr wstr long long ptr) sspicli.ChangeAccountPasswordW
@ stdcall CompleteAuthToken(ptr ptr)
@ stdcall CredMarshalTargetInfo(ptr ptr ptr) sspicli.CredMarshalTargetInfo
@ stdcall CredUnmarshalTargetInfo(ptr long ptr ptr) sspicli.CredUnmarshalTargetInfo
@ stdcall DecryptMessage(ptr ptr long ptr)
@ stdcall DeleteSecurityContext(ptr)
@ stdcall DeleteSecurityPackageA(str)
@ stdcall DeleteSecurityPackageW(wstr)
@ stdcall EncryptMessage(ptr long ptr long)
@ stdcall EnumerateSecurityPackagesA(ptr ptr)
@ stdcall EnumerateSecurityPackagesW(ptr ptr)
@ stdcall ExportSecurityContext(ptr long ptr ptr)
@ stdcall FreeContextBuffer(ptr)
@ stdcall FreeCredentialsHandle(ptr)
@ stdcall GetComputerObjectNameA(long ptr ptr)
@ stdcall GetComputerObjectNameW(long ptr ptr)
@ stdcall GetSecurityUserInfo(ptr long ptr) sspicli.GetSecurityUserInfo
@ stdcall GetUserNameExA(long ptr ptr)
@ stdcall GetUserNameExW(long ptr ptr)
@ stdcall ImpersonateSecurityContext(ptr)
@ stdcall ImportSecurityContextA(str ptr ptr ptr)
@ stdcall ImportSecurityContextW(wstr ptr ptr ptr)
@ stdcall InitSecurityInterfaceA()
@ stdcall InitSecurityInterfaceW()
@ stdcall InitializeSecurityContextA(ptr ptr str long long long ptr long ptr ptr ptr ptr)
@ stdcall InitializeSecurityContextW(ptr ptr wstr long long long ptr long ptr ptr ptr ptr)
@ stdcall LsaCallAuthenticationPackage(long long ptr long ptr ptr ptr)
@ stdcall LsaConnectUntrusted(ptr)
@ stdcall LsaDeregisterLogonProcess(long)
@ stdcall LsaEnumerateLogonSessions(ptr ptr)
@ stdcall LsaFreeReturnBuffer(ptr)
@ stdcall LsaGetLogonSessionData(ptr ptr)
@ stdcall LsaLogonUser(ptr ptr long long ptr long ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall LsaLookupAuthenticationPackage(ptr ptr ptr)
@ stdcall LsaRegisterLogonProcess(ptr ptr ptr)
@ stdcall LsaRegisterPolicyChangeNotification(long ptr) sspicli.LsaRegisterPolicyChangeNotification
@ stdcall LsaUnregisterPolicyChangeNotification(long ptr) sspicli.LsaUnregisterPolicyChangeNotification
@ stdcall MakeSignature(ptr long ptr long)
@ stdcall QueryContextAttributesA(ptr long ptr)
@ stdcall QueryContextAttributesW(ptr long ptr)
@ stdcall QueryCredentialsAttributesA(ptr long ptr)
@ stdcall QueryCredentialsAttributesW(ptr long ptr)
@ stdcall QuerySecurityContextToken(ptr ptr)
@ stdcall QuerySecurityPackageInfoA(str ptr)
@ stdcall QuerySecurityPackageInfoW(wstr ptr)
@ stdcall RevertSecurityContext(ptr)
@ stdcall SaslAcceptSecurityContext(ptr ptr ptr long long ptr ptr ptr ptr) sspicli.SaslAcceptSecurityContext
@ stdcall SaslEnumerateProfilesA(ptr ptr) sspicli.SaslEnumerateProfilesA
@ stdcall SaslEnumerateProfilesW(ptr ptr) sspicli.SaslEnumerateProfilesW
@ stdcall SaslGetContextOption(ptr long ptr long ptr) sspicli.SaslGetContextOption
@ stdcall SaslGetProfilePackageA(str ptr) sspicli.SaslGetProfilePackageA
@ stdcall SaslGetProfilePackageW(wstr ptr) sspicli.SaslGetProfilePackageW
@ stdcall SaslIdentifyPackageA(ptr ptr) sspicli.SaslIdentifyPackageA
@ stdcall SaslIdentifyPackageW(ptr ptr) sspicli.SaslIdentifyPackageW
@ stdcall SaslInitializeSecurityContextA(ptr ptr str long long long ptr long ptr ptr ptr ptr) sspicli.SaslInitializeSecurityContextA
@ stdcall SaslInitializeSecurityContextW(ptr ptr wstr long long long ptr long ptr ptr ptr ptr) sspicli.SaslInitializeSecurityContextW
@ stdcall SaslSetContextOption(ptr long ptr long) sspicli.SaslSetContextOption
@ stdcall SealMessage(ptr long ptr long) EncryptMessage
@ stdcall SecCacheSspiPackages() sspicli.SecCacheSspiPackages
@ stdcall SecGetLocaleSpecificEncryptionRules(ptr)
@ stdcall SeciAllocateAndSetCallFlags(long ptr) sspicli.SeciAllocateAndSetCallFlags
@ stdcall SeciAllocateAndSetIPAddress(ptr long ptr) sspicli.SeciAllocateAndSetIPAddress
@ stdcall SeciFreeCallContext() sspicli.SeciFreeCallContext
@ stdcall SecpFreeMemory(ptr)
@ stdcall SecpTranslateName(wstr wstr long long ptr ptr)
@ stdcall SecpTranslateNameEx(wstr wstr long ptr long ptr)
@ stdcall SetContextAttributesA(ptr long ptr long)
@ stdcall SetContextAttributesW(ptr long ptr long)
@ stdcall SetCredentialsAttributesA(ptr long ptr long) sspicli.SetCredentialsAttributesA
@ stdcall SetCredentialsAttributesW(ptr long ptr long) sspicli.SetCredentialsAttributesW
@ stdcall SspiCompareAuthIdentities(ptr ptr ptr ptr) sspicli.SspiCompareAuthIdentities
@ stdcall SspiCopyAuthIdentity(ptr ptr) sspicli.SspiCopyAuthIdentity
@ stdcall SspiDecryptAuthIdentity(ptr) sspicli.SspiDecryptAuthIdentity
@ stdcall SspiEncodeAuthIdentityAsStrings(ptr ptr ptr ptr) sspicli.SspiEncodeAuthIdentityAsStrings
@ stdcall SspiEncodeStringsAsAuthIdentity(wstr wstr wstr ptr) sspicli.SspiEncodeStringsAsAuthIdentity
@ stdcall SspiEncryptAuthIdentity(ptr) sspicli.SspiEncryptAuthIdentity
@ stdcall SspiExcludePackage(ptr wstr ptr) sspicli.SspiExcludePackage
@ stdcall SspiFreeAuthIdentity(ptr) sspicli.SspiFreeAuthIdentity
@ stdcall SspiGetTargetHostName(wstr ptr) sspicli.SspiGetTargetHostName
@ stdcall SspiIsAuthIdentityEncrypted(ptr) sspicli.SspiIsAuthIdentityEncrypted
@ stdcall SspiLocalFree(ptr) sspicli.SspiLocalFree
@ stdcall SspiMarshalAuthIdentity(ptr ptr ptr) sspicli.SspiMarshalAuthIdentity
@ stdcall SspiPrepareForCredRead(ptr wstr ptr ptr) sspicli.SspiPrepareForCredRead
@ stdcall SspiPrepareForCredWrite(ptr wstr ptr ptr ptr ptr ptr) sspicli.SspiPrepareForCredWrite
@ stdcall SspiUnmarshalAuthIdentity(long ptr ptr) sspicli.SspiUnmarshalAuthIdentity
@ stdcall SspiValidateAuthIdentity(ptr) sspicli.SspiValidateAuthIdentity
@ stdcall SspiZeroAuthIdentity(ptr) sspicli.SspiZeroAuthIdentity
@ stdcall TranslateNameA(str long long ptr ptr)
@ stdcall TranslateNameW(wstr long long ptr ptr)
@ stdcall UnsealMessage(ptr ptr long ptr) DecryptMessage
@ stdcall VerifySignature(ptr ptr long ptr)
