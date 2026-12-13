@ stdcall AcceptSecurityContext(ptr ptr ptr long long ptr ptr ptr ptr) secur32.AcceptSecurityContext
@ stdcall AcquireCredentialsHandleA(str str long ptr ptr ptr ptr ptr ptr) secur32.AcquireCredentialsHandleA
@ stdcall AcquireCredentialsHandleW(wstr wstr long ptr ptr ptr ptr ptr ptr) secur32.AcquireCredentialsHandleW
@ stdcall AddCredentialsA(ptr str str long ptr ptr ptr ptr) secur32.AddCredentialsA
@ stdcall AddCredentialsW(ptr wstr wstr long ptr ptr ptr ptr) secur32.AddCredentialsW
@ stdcall AddSecurityPackageA(str ptr) secur32.AddSecurityPackageA
@ stdcall AddSecurityPackageW(wstr ptr) secur32.AddSecurityPackageW
@ stdcall ApplyControlToken(ptr ptr) secur32.ApplyControlToken
@ stdcall ChangeAccountPasswordA(str str str str str long long ptr)
@ stdcall ChangeAccountPasswordW(wstr wstr wstr wstr wstr long long ptr)
@ stdcall CompleteAuthToken(ptr ptr) secur32.CompleteAuthToken
@ stdcall CredMarshalTargetInfo(ptr ptr ptr)
@ stdcall CredUnmarshalTargetInfo(ptr long ptr ptr)
@ stdcall DecryptMessage(ptr ptr long ptr) secur32.DecryptMessage
@ stdcall DeleteSecurityContext(ptr) secur32.DeleteSecurityContext
@ stdcall DeleteSecurityPackageA(str) secur32.DeleteSecurityPackageA
@ stdcall DeleteSecurityPackageW(wstr) secur32.DeleteSecurityPackageW
@ stdcall EncryptMessage(ptr long ptr long) secur32.EncryptMessage
@ stdcall EnumerateSecurityPackagesA(ptr ptr) secur32.EnumerateSecurityPackagesA
@ stdcall EnumerateSecurityPackagesW(ptr ptr) secur32.EnumerateSecurityPackagesW
@ stdcall ExportSecurityContext(ptr long ptr ptr) secur32.ExportSecurityContext
@ stdcall FreeContextBuffer(ptr) secur32.FreeContextBuffer
@ stdcall FreeCredentialsHandle(ptr) secur32.FreeCredentialsHandle
@ stdcall GetSecurityUserInfo(ptr long ptr)
@ stdcall GetUserNameExA(long ptr ptr) secur32.GetUserNameExA
@ stdcall GetUserNameExW(long ptr ptr) secur32.GetUserNameExW
@ stdcall ImpersonateSecurityContext(ptr) secur32.ImpersonateSecurityContext
@ stdcall ImportSecurityContextA(str ptr ptr ptr) secur32.ImportSecurityContextA
@ stdcall ImportSecurityContextW(wstr ptr ptr ptr) secur32.ImportSecurityContextW
@ stdcall InitializeSecurityContextA(ptr ptr str long long long ptr long ptr ptr ptr ptr) secur32.InitializeSecurityContextA
@ stdcall InitializeSecurityContextW(ptr ptr wstr long long long ptr long ptr ptr ptr ptr) secur32.InitializeSecurityContextW
@ stdcall InitSecurityInterfaceA() secur32.InitSecurityInterfaceA
@ stdcall InitSecurityInterfaceW() secur32.InitSecurityInterfaceW
@ stdcall LogonUserExExW(wstr wstr wstr long long ptr ptr ptr ptr ptr ptr)
@ stdcall LsaCallAuthenticationPackage(long long ptr long ptr ptr ptr) secur32.LsaCallAuthenticationPackage
@ stdcall LsaConnectLocalUser(ptr ptr ptr ptr ptr ptr)
@ stdcall LsaConnectUntrusted(ptr) secur32.LsaConnectUntrusted
@ stdcall LsaDeregisterLogonProcess(long) secur32.LsaDeregisterLogonProcess
@ stdcall LsaEnumerateLogonSessions(ptr ptr) secur32.LsaEnumerateLogonSessions
@ stdcall LsaFreeReturnBuffer(ptr) secur32.LsaFreeReturnBuffer
@ stdcall LsaGetLogonSessionData(ptr ptr) secur32.LsaGetLogonSessionData
@ stdcall LsaLogonUser(ptr ptr long long ptr long ptr ptr ptr ptr ptr ptr ptr ptr) secur32.LsaLogonUser
@ stdcall LsaLookupAuthenticationPackage(ptr ptr ptr) secur32.LsaLookupAuthenticationPackage
@ stdcall LsaRegisterLogonProcess(ptr ptr ptr) secur32.LsaRegisterLogonProcess
@ stdcall LsaRegisterPolicyChangeNotification(long ptr)
@ stdcall LsaSetMachineCertificate(ptr long ptr long)
@ stdcall LsaUnregisterPolicyChangeNotification(long ptr)
@ stdcall MakeSignature(ptr long ptr long) secur32.MakeSignature
@ stdcall QueryContextAttributesA(ptr long ptr) secur32.QueryContextAttributesA
@ stdcall QueryContextAttributesExA(ptr long ptr long)
@ stdcall QueryContextAttributesExW(ptr long ptr long)
@ stdcall QueryContextAttributesW(ptr long ptr) secur32.QueryContextAttributesW
@ stdcall QueryCredentialsAttributesA(ptr long ptr) secur32.QueryCredentialsAttributesA
@ stdcall QueryCredentialsAttributesExA(ptr long ptr long)
@ stdcall QueryCredentialsAttributesExW(ptr long ptr long)
@ stdcall QueryCredentialsAttributesW(ptr long ptr) secur32.QueryCredentialsAttributesW
@ stdcall QuerySecurityContextToken(ptr ptr) secur32.QuerySecurityContextToken
@ stdcall QuerySecurityPackageInfoA(str ptr) secur32.QuerySecurityPackageInfoA
@ stdcall QuerySecurityPackageInfoW(wstr ptr) secur32.QuerySecurityPackageInfoW
@ stdcall RevertSecurityContext(ptr) secur32.RevertSecurityContext
@ stdcall SaslAcceptSecurityContext(ptr ptr ptr long long ptr ptr ptr ptr)
@ stdcall SaslEnumerateProfilesA(ptr ptr)
@ stdcall SaslEnumerateProfilesW(ptr ptr)
@ stdcall SaslGetContextOption(ptr long ptr long ptr)
@ stdcall SaslGetProfilePackageA(str ptr)
@ stdcall SaslGetProfilePackageW(wstr ptr)
@ stdcall SaslIdentifyPackageA(ptr ptr)
@ stdcall SaslIdentifyPackageW(ptr ptr)
@ stdcall SaslInitializeSecurityContextA(ptr ptr str long long long ptr long ptr ptr ptr ptr)
@ stdcall SaslInitializeSecurityContextW(ptr ptr wstr long long long ptr long ptr ptr ptr ptr)
@ stdcall SaslSetContextOption(ptr long ptr long)
@ stdcall SealMessage(ptr long ptr long) secur32.SealMessage
@ stdcall SecAllocateAndSetCallTarget(ptr long wstr ptr) SeciAllocateAndSetCallTarget
@ stdcall SecAllocateAndSetIPAddress(ptr long ptr) SeciAllocateAndSetIPAddress
@ stdcall SecCacheSspiPackages()
@ stdcall SecDeleteUserModeContext(ptr)
@ stdcall SecFreeCallContext() SeciFreeCallContext
@ stdcall SeciAllocateAndSetCallFlags(long ptr)
@ stdcall SeciAllocateAndSetCallTarget(ptr long wstr ptr)
@ stdcall SeciAllocateAndSetIPAddress(ptr long ptr)
@ stdcall SeciFreeCallContext()
@ stdcall SeciIsProtectedUser(ptr)
@ stdcall SecInitUserModeContext(ptr ptr)
@ stdcall SetContextAttributesA(ptr long ptr long) secur32.SetContextAttributesA
@ stdcall SetContextAttributesW(ptr long ptr long) secur32.SetContextAttributesW
@ stdcall SetCredentialsAttributesA(ptr long ptr long)
@ stdcall SetCredentialsAttributesW(ptr long ptr long)
@ stdcall SspiCompareAuthIdentities(ptr ptr ptr ptr)
@ stdcall SspiCopyAuthIdentity(ptr ptr)
@ stdcall SspiDecryptAuthIdentity(ptr)
@ stdcall SspiDecryptAuthIdentityEx(long ptr)
@ stdcall SspiEncodeAuthIdentityAsStrings(ptr ptr ptr ptr)
@ stdcall SspiEncodeStringsAsAuthIdentity(wstr wstr wstr ptr)
@ stdcall SspiEncryptAuthIdentity(ptr)
@ stdcall SspiEncryptAuthIdentityEx(long ptr)
@ stdcall SspiExcludePackage(ptr wstr ptr)
@ stdcall SspiFreeAuthIdentity(ptr)
@ stdcall SspiGetComputerNameForSPN(wstr ptr)
@ stdcall SspiGetTargetHostName(wstr ptr)
@ stdcall SspiIsAuthIdentityEncrypted(ptr)
@ stdcall SspiLocalFree(ptr)
@ stdcall SspiMarshalAuthIdentity(ptr ptr ptr)
@ stdcall SspiPrepareForCredRead(ptr wstr ptr ptr)
@ stdcall SspiPrepareForCredWrite(ptr wstr ptr ptr ptr ptr ptr)
@ stdcall SspiSetChannelBindingFlags(ptr long)
@ stdcall SspiUnmarshalAuthIdentity(long ptr ptr)
@ stdcall SspiUnmarshalAuthIdentityInternal(long long ptr ptr)
@ stdcall SspiValidateAuthIdentity(ptr)
@ stdcall SspiZeroAuthIdentity(ptr)
@ stdcall UnsealMessage(ptr ptr long ptr) secur32.UnsealMessage
@ stdcall VerifySignature(ptr ptr long ptr) secur32.VerifySignature
