@ stdcall DnsAcquireContextHandle_A(long ptr ptr)
@ stdcall DnsAcquireContextHandle_UTF8(long ptr ptr)
@ stdcall DnsAcquireContextHandle_W(long ptr ptr)
@ stub DnsAddRecordSet_A
@ stub DnsAddRecordSet_UTF8
@ stub DnsAddRecordSet_W
@ stdcall DnsAllocateRecord(long)
@ stdcall DnsApiAlloc(long)
@ stdcall DnsApiAllocZero(long)
@ stdcall DnsApiFree(ptr)
@ stdcall DnsApiHeapReset(ptr ptr ptr)
@ stdcall DnsApiRealloc(ptr long)
@ stub DnsAsyncRegisterHostAddrs_A
@ stub DnsAsyncRegisterHostAddrs_UTF8
@ stub DnsAsyncRegisterHostAddrs_W
@ stub DnsAsyncRegisterInit
@ stub DnsAsyncRegisterTerm
@ stdcall DnsCancelQuery(ptr)
@ stdcall DnsCancelQueryRaw(ptr)
@ stub DnsCheckNameCollision_A
@ stub DnsCheckNameCollision_UTF8
@ stub DnsCheckNameCollision_W
@ stdcall DnsConnectionFreeNameList(ptr)
@ stdcall DnsConnectionFreeProxyInfo(ptr)
@ stdcall DnsConnectionFreeProxyInfoEx(ptr)
@ stdcall DnsConnectionFreeProxyList(ptr)
@ stdcall DnsConnectionGetNameList(ptr)
@ stdcall DnsConnectionGetProxyInfoForHostUrl(wstr ptr long long ptr)
@ stdcall DnsConnectionGetProxyInfoForHostUrlEx(wstr ptr long long wstr ptr)
@ stdcall DnsConnectionGetProxyList(wstr ptr)
@ stdcall DnsCopyStringEx(ptr str long long long)
@ stdcall DnsCreateReverseNameStringForIpAddress(long)
@ stdcall DnsCreateStandardDnsNameCopy(ptr long long)
@ stdcall DnsCreateStringCopy(str long)
@ stub DnsDhcpSrvRegisterHostName_W
@ stub DnsDhcpSrvRegisterInit
@ stub DnsDhcpSrvRegisterTerm
@ stub DnsDisableAdapterDomainNameRegistration
@ stub DnsDisableBNodeResolverThread
@ stub DnsDisableDynamicRegistration
@ stdcall DnsDowncaseDnsNameLabel(ptr long ptr long)
@ stub DnsEnableAdapterDomainNameRegistration
@ stub DnsEnableBNodeResolverThread
@ stub DnsEnableDynamicRegistration
@ stdcall DnsExtractRecordsFromMessage_UTF8(ptr long ptr)
@ stdcall DnsExtractRecordsFromMessage_W(ptr long ptr)
@ stub DnsFindAuthoritativeZone
@ stdcall DnsFlushResolverCache()
@ stdcall DnsFlushResolverCacheEntry_A(str)
@ stdcall DnsFlushResolverCacheEntry_UTF8(str)
@ stdcall DnsFlushResolverCacheEntry_W(wstr)
@ stdcall DnsFree(ptr long)
@ stub DnsFreeAdapterInformation
@ stdcall DnsFreeCustomServers(ptr ptr)
@ stub DnsFreeNetworkInformation
@ stdcall DnsFreeProxyName(wstr)
@ stub DnsFreeSearchInformation
@ stdcall DnsGetApplicationSettings(ptr ptr ptr)
@ stdcall DnsGetBufferLengthForStringCopy(ptr long long long)
@ stdcall DnsGetCacheDataTable(ptr)
@ stdcall DnsGetDnsServerList(ptr)
@ stdcall DnsGetDomainName()
@ stub DnsGetHostName_A
@ stub DnsGetHostName_UTF8
@ stub DnsGetHostName_W
@ stub DnsGetIpAddressInfoList
@ stub DnsGetIpAddressList
@ stub DnsGetLastServerUpdateIP
@ stub DnsGetMaxNumberOfAddressesToRegister
@ stub DnsGetNetworkInformation
@ stdcall DnsGetPrimaryDomainName_A()
@ stub DnsGetPrimaryDomainName_UTF8
@ stub DnsGetPrimaryDomainName_W
@ stdcall DnsGetProxyInformation(wstr ptr ptr ptr ptr)
@ stub DnsGetSearchInformation
@ stdcall DnsIp6AddressToReverseNameW(ptr int128)
@ stdcall DnsIp6ReverseNameToAddressW(ptr wstr)
@ stdcall DnsIpv6AddressToString(ptr ptr)
@ stdcall DnsIpv6StringToAddress(ptr str long)
@ stub DnsIsAdapterDomainNameRegistrationEnabled
@ stdcall -fastcall DnsIsAMailboxType(long)
@ stub DnsIsDynamicRegistrationEnabled
@ stdcall DnsIsFlatRecord(ptr long long long)
@ stdcall -fastcall DnsIsNSECType(long)
@ stdcall -fastcall DnsIsStatusRcode(long)
@ stdcall DnsIsStringCountValidForTextType(long long)
@ stdcall -fastcall DnsMapRcodeToStatus(long)
@ stub DnsModifyRecordSet_A
@ stub DnsModifyRecordSet_UTF8
@ stub DnsModifyRecordSet_W
@ stdcall DnsModifyRecordsInSet_A(ptr ptr long ptr ptr ptr)
@ stdcall DnsModifyRecordsInSet_UTF8(ptr ptr long ptr ptr ptr)
@ stdcall DnsModifyRecordsInSet_W(ptr ptr long ptr ptr ptr)
@ stdcall DnsNameCompare_A(str str)
@ stdcall DnsNameCompareEx_A(str str long)
@ stdcall DnsNameCompareEx_UTF8(str str long)
@ stdcall DnsNameCompareEx_W(wstr wstr long)
@ stdcall DnsNameCompare_UTF8(str str)
@ stdcall DnsNameCompare_W(wstr wstr)
@ stdcall DnsNameCopy(ptr ptr ptr long long long)
@ stdcall DnsNameCopyAllocate(ptr long long long)
@ stub DnsNotifyResolver
@ stdcall DnsQuery_A(str long long ptr ptr ptr)
@ stdcall DnsQueryConfig(long long wstr ptr ptr ptr)
@ stdcall DnsQueryEx(ptr ptr ptr)
@ stdcall DnsQueryRaw(ptr ptr)
@ stdcall DnsQueryRawResultFree(ptr)
@ stdcall DnsQuery_UTF8(str long long ptr ptr ptr)
@ stdcall DnsQuery_W(wstr long long ptr ptr ptr)
@ stub DnsRecordBuild_UTF8
@ stub DnsRecordBuild_W
@ stdcall DnsRecordCompare(ptr ptr)
@ stdcall DnsRecordCopyEx(ptr long long)
@ stdcall DnsRecordListFree(ptr long)
@ stdcall DnsRecordListUnmapV4MappedAAAAInPlace(ptr)
@ stdcall DnsRecordSetCompare(ptr ptr ptr ptr)
@ stdcall DnsRecordSetCopyEx(ptr long long)
@ stdcall DnsRecordSetDetach(ptr)
@ stdcall DnsRecordStringForType(long)
@ stdcall DnsRecordStringForWritableType(long)
@ stdcall DnsRecordTypeForName(str long)
@ stub DnsRelationalCompare_UTF8
@ stub DnsRelationalCompare_W
@ stdcall DnsReleaseContextHandle(ptr)
@ stub DnsRemoveRegistrations
@ stdcall DnsReplaceRecordSetA(ptr long ptr ptr ptr)
@ stub DnsReplaceRecordSet_A
@ stdcall DnsReplaceRecordSetUTF8(ptr long ptr ptr ptr)
@ stub DnsReplaceRecordSet_UTF8
@ stdcall DnsReplaceRecordSetW(ptr long ptr ptr ptr)
@ stub DnsReplaceRecordSet_W
@ stdcall DnsServiceBrowse(ptr ptr)
@ stdcall DnsServiceBrowseCancel(ptr)
@ stdcall DnsServiceConstructInstance(wstr wstr ptr ptr long long long long ptr ptr)
@ stdcall DnsServiceCopyInstance(ptr)
@ stdcall DnsServiceDeRegister(ptr ptr)
@ stdcall DnsServiceFreeInstance(ptr)
@ stub DnsServiceNotificationDeregister_A
@ stub DnsServiceNotificationDeregister_UTF8
@ stub DnsServiceNotificationDeregister_W
@ stub DnsServiceNotificationRegister_A
@ stub DnsServiceNotificationRegister_UTF8
@ stub DnsServiceNotificationRegister_W
@ stdcall DnsServiceRegister(ptr ptr)
@ stdcall DnsServiceRegisterCancel(ptr)
@ stdcall DnsServiceResolve(ptr ptr)
@ stdcall DnsServiceResolveCancel(ptr)
@ stdcall DnsSetApplicationSettings(long ptr ptr)
@ stub DnsSetMaxNumberOfAddressesToRegister
@ stdcall -fastcall DnsStatusString(long)
@ stdcall DnsStartMulticastQuery(ptr ptr)
@ stdcall DnsStopMulticastQuery(ptr)
@ stdcall DnsStringCopyAllocateEx(ptr long long long)
@ stub DnsUnicodeToUtf8
@ stub DnsUpdate
@ stdcall DnsUpdateTest_A(ptr str long ptr)
@ stdcall DnsUpdateTest_UTF8(ptr str long ptr)
@ stdcall DnsUpdateTest_W(ptr wstr long ptr)
@ stub DnsUtf8ToUnicode
@ stdcall DnsValidateName_A(str long)
@ stdcall DnsValidateName_UTF8(str long)
@ stdcall DnsValidateName_W(wstr long)
@ stdcall DnsValidateServer_A(ptr str ptr)
@ stdcall DnsValidateServerArray_A(ptr str ptr)
@ stdcall DnsValidateServerArray_W(ptr wstr ptr)
@ stdcall DnsValidateServerStatus(ptr wstr ptr)
@ stdcall DnsValidateServer_W(ptr wstr ptr)
@ stub DnsValidateUtf8Byte
@ stub DnsWinsRecordFlagForString
@ stub DnsWinsRecordFlagString
@ stdcall DnsWriteQuestionToBuffer_UTF8(ptr ptr str long long long)
@ stdcall DnsWriteQuestionToBuffer_W(ptr ptr wstr long long long)
@ stdcall DnsWriteReverseNameStringForIpAddress(ptr long)
@ stdcall DnsWriteReverseNameStringForIpAddressW(ptr long)
@ stdcall GetCurrentTimeInSeconds()
