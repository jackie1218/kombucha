# ordinal exports
 1 stub @
 2 stub @
 3 stub @
 4 stub @
 5 stub @
 6 stub @
 7 stub @
 8 stub @
 9 stub @
12 stub @
13 stub @
14 stub @
15 stub @
16 stub @
17 stub @
18 stub @
19 stub @
20 stub @
21 stub @
22 stdcall @(long) MPR_Alloc
23 stdcall @(ptr long) MPR_ReAlloc
24 stdcall @(ptr) MPR_Free
25 stdcall @(ptr long) _MPR_25

@ stdcall DoBroadcastSystemMessage(wstr long long long)
@ stdcall DoCommandLinePrompt(wstr wstr long wstr long long long)
@ stdcall DoPasswordDialog(ptr wstr wstr wstr long ptr long)
@ stdcall DoProfileErrorDialog(ptr wstr wstr long ptr)
@ stdcall I_MprSaveConn(ptr wstr long wstr wstr wstr long long long)
@ stdcall MultinetGetConnectionPerformanceA(ptr ptr)
@ stdcall MultinetGetConnectionPerformanceW(ptr ptr)
@ stdcall MultinetGetErrorTextA(ptr ptr ptr ptr)
@ stdcall MultinetGetErrorTextW(ptr ptr ptr ptr)
@ stdcall NPSAuthenticationDialogA(ptr)
@ stdcall NPSCopyStringA(str ptr ptr)
@ stdcall NPSDeviceGetNumberA(str ptr ptr)
@ stdcall NPSDeviceGetStringA(long long ptr ptr)
@ stdcall NPSGetProviderHandleA(ptr)
@ stdcall NPSGetProviderNameA(ptr ptr)
@ stdcall NPSGetSectionNameA(ptr ptr)
@ stdcall NPSNotifyGetContextA(ptr)
@ stdcall NPSNotifyRegisterA(long ptr)
@ stdcall NPSSetCustomTextA(str)
@ stdcall NPSSetExtendedErrorA(long str)
@ stdcall PwdChangePasswordA(str ptr long ptr)
@ stdcall PwdChangePasswordW(wstr ptr long ptr)
@ stdcall PwdGetPasswordStatusA(str long ptr)
@ stdcall PwdGetPasswordStatusW(wstr long ptr)
@ stdcall PwdSetPasswordStatusA(str long long)
@ stdcall PwdSetPasswordStatusW(wstr long long)
@ stdcall ShowReconnectDialog(ptr ptr)
@ stdcall ShowReconnectDialogEnd(ptr)
@ stdcall ShowReconnectDialogUI(ptr wstr)
@ stdcall WNetAddConnection2A(ptr str str long)
@ stdcall WNetAddConnection2W(ptr wstr wstr long)
@ stdcall WNetAddConnection3A(long ptr str str long)
@ stdcall WNetAddConnection3W(long ptr wstr wstr long)
@ stdcall WNetAddConnection4A(ptr ptr ptr long long ptr long)
@ stdcall WNetAddConnection4W(ptr ptr ptr long long ptr long)
@ stdcall WNetAddConnectionA(str str str)
@ stdcall WNetAddConnectionW(wstr wstr wstr)
@ stdcall WNetCachePassword(str long str long long long)
@ stdcall WNetCancelConnection2A(str long long)
@ stdcall WNetCancelConnection2W(wstr long long)
@ stdcall WNetCancelConnectionA(str long)
@ stdcall WNetCancelConnectionW(wstr long)
@ stdcall WNetClearConnections(long)
@ stdcall WNetCloseEnum(long)
@ stdcall WNetConnectionDialog1A(ptr)
@ stdcall WNetConnectionDialog1W(ptr)
@ stdcall WNetConnectionDialog2(ptr long wstr long)
@ stdcall WNetConnectionDialog(long long)
@ stdcall WNetDirectoryNotifyA(ptr str long)
@ stdcall WNetDirectoryNotifyW(ptr wstr long)
@ stdcall WNetDisconnectDialog1A(ptr)
@ stdcall WNetDisconnectDialog1W(ptr)
@ stdcall WNetDisconnectDialog2(ptr long wstr long)
@ stdcall WNetDisconnectDialog(long long)
@ stdcall WNetEnumCachedPasswords(str long long ptr long)
@ stdcall WNetEnumResourceA(long ptr ptr ptr)
@ stdcall WNetEnumResourceW(long ptr ptr ptr)
@ stub WNetFMXEditPerm
@ stub WNetFMXGetPermCaps
@ stub WNetFMXGetPermHelp
@ stdcall WNetFormatNetworkNameA(str str ptr ptr long long)
@ stdcall WNetFormatNetworkNameW(wstr wstr ptr ptr long long)
@ stdcall WNetGetCachedPassword(ptr long ptr ptr long)
@ stdcall WNetGetConnection2A(str ptr ptr)
@ stdcall WNetGetConnection2W(wstr ptr ptr)
@ stdcall WNetGetConnection3A(str str long ptr ptr)
@ stdcall WNetGetConnection3W(wstr wstr long ptr ptr)
@ stdcall WNetGetConnectionA(str ptr ptr)
@ stdcall WNetGetConnectionW(wstr ptr ptr)
@ stdcall WNetGetDirectoryTypeA(str ptr long)
@ stdcall WNetGetDirectoryTypeW(wstr ptr long)
@ stub WNetGetHomeDirectoryA
@ stdcall WNetGetHomeDirectoryW(wstr ptr ptr)
@ stdcall WNetGetLastErrorA(ptr ptr long ptr long)
@ stdcall WNetGetLastErrorW(ptr ptr long ptr long)
@ stdcall WNetGetNetworkInformationA(str ptr)
@ stdcall WNetGetNetworkInformationW(wstr ptr)
@ stdcall WNetGetPropertyTextA(long long str ptr long long)
@ stdcall WNetGetPropertyTextW(long long wstr ptr long long)
@ stdcall WNetGetProviderNameA(long ptr ptr)
@ stdcall WNetGetProviderNameW(long ptr ptr)
@ stdcall WNetGetProviderTypeA(str ptr)
@ stdcall WNetGetProviderTypeW(wstr ptr)
@ stdcall WNetGetResourceInformationA(ptr ptr ptr ptr)
@ stdcall WNetGetResourceInformationW(ptr ptr ptr ptr)
@ stdcall WNetGetResourceParentA(ptr ptr ptr)
@ stdcall WNetGetResourceParentW(ptr ptr ptr)
@ stdcall WNetGetSearchDialog(wstr)
@ stdcall WNetGetUniversalNameA (str long ptr ptr)
@ stdcall WNetGetUniversalNameW (wstr long ptr ptr)
@ stdcall WNetGetUserA(str ptr ptr)
@ stdcall WNetGetUserW(wstr wstr ptr)
@ stdcall WNetLogoffA(str long)
@ stdcall WNetLogoffW(wstr long)
@ stdcall WNetLogonA(str long)
@ stdcall WNetLogonNotify(wstr ptr wstr ptr wstr ptr wstr ptr ptr)
@ stdcall WNetLogonW(wstr long)
@ stdcall WNetOpenEnumA(long long long ptr ptr)
@ stdcall WNetOpenEnumW(long long long ptr ptr)
@ stdcall WNetPasswordChangeNotify(wstr wstr ptr wstr ptr wstr ptr long)
@ stdcall WNetPropertyDialogA(ptr long long str long)
@ stdcall WNetPropertyDialogW(ptr long long wstr long)
@ stdcall WNetRemoveCachedPassword(ptr long long)
@ stdcall WNetRestoreAllConnectionsW(ptr wstr long)
@ stub WNetRestoreConnection
@ stdcall WNetRestoreConnectionA(long str)
@ stdcall WNetRestoreConnectionW(long wstr)
@ stdcall WNetRestoreSingleConnectionW(ptr wstr long)
@ stdcall WNetSetConnectionA(str long ptr)
@ stdcall WNetSetConnectionW(wstr long ptr)
@ stdcall WNetSetLastErrorA(long str str)
@ stdcall WNetSetLastErrorW(long wstr wstr)
@ stdcall WNetSupportGlobalEnum(wstr)
@ stdcall WNetUseConnection4A(ptr ptr ptr long long ptr long ptr ptr ptr)
@ stdcall WNetUseConnection4W(ptr ptr ptr long long ptr long ptr ptr ptr)
@ stdcall WNetUseConnectionA(long ptr str str long str ptr ptr)
@ stdcall WNetUseConnectionW(long ptr wstr wstr long wstr ptr ptr)
@ stdcall WNetVerifyPasswordA(str ptr)
@ stdcall WNetVerifyPasswordW(wstr ptr)
