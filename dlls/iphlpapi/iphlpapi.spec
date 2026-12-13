@ stdcall AddIPAddress( long long long ptr ptr )
@ stub AllocateAndGetArpEntTableFromStack
@ stdcall AllocateAndGetIfTableFromStack( ptr long long long )
#@ stub AllocateAndGetInterfaceInfoFromStack
@ stdcall AllocateAndGetIpAddrTableFromStack( ptr long long long )
@ stdcall AllocateAndGetIpForwardTableFromStack( ptr long long long )
@ stdcall AllocateAndGetIpNetTableFromStack( ptr long long long )
@ stdcall AllocateAndGetTcpExTableFromStack( ptr long long long long )
@ stdcall AllocateAndGetTcpTableFromStack( ptr long long long )
@ stdcall AllocateAndGetUdpTableFromStack( ptr long long long )
@ stdcall CancelIPChangeNotify( ptr )
@ stdcall CancelMibChangeNotify2( ptr )
@ stdcall ConvertCompartmentGuidToId( ptr ptr )
@ stdcall ConvertCompartmentIdToGuid( long ptr )
@ stdcall ConvertGuidToStringA( ptr ptr long )
@ stdcall ConvertGuidToStringW( ptr ptr long )
@ stdcall ConvertInterfaceAliasToLuid( wstr ptr )
@ stdcall ConvertInterfaceGuidToLuid( ptr ptr )
@ stdcall ConvertInterfaceIndexToLuid( long ptr )
@ stdcall ConvertInterfaceLuidToAlias( ptr ptr long )
@ stdcall ConvertInterfaceLuidToGuid( ptr ptr )
@ stdcall ConvertInterfaceLuidToIndex( ptr ptr )
@ stdcall ConvertInterfaceLuidToNameA( ptr ptr long )
@ stdcall ConvertInterfaceLuidToNameW( ptr ptr long )
@ stdcall ConvertInterfaceNameToLuidA( str ptr )
@ stdcall ConvertInterfaceNameToLuidW( wstr ptr )
@ stdcall ConvertInterfacePhysicalAddressToLuid( ptr long ptr )
@ stdcall ConvertIpv4MaskToLength( long ptr )
@ stdcall ConvertLengthToIpv4Mask( long ptr )
#@ stub ConvertRemoteInterfaceAliasToLuid
#@ stub ConvertRemoteInterfaceGuidToLuid
#@ stub ConvertRemoteInterfaceIndexToLuid
#@ stub ConvertRemoteInterfaceLuidToAlias
#@ stub ConvertRemoteInterfaceLuidToGuid
#@ stub ConvertRemoteInterfaceLuidToIndex
@ stdcall ConvertStringToGuidA( str ptr )
@ stdcall ConvertStringToGuidW( wstr ptr )
#@ stub ConvertStringToInterfacePhysicalAddress
#@ stub CPNatfwtCreateProviderInstance
#@ stub CPNatfwtDeregisterProviderInstance
#@ stub CPNatfwtDestroyProviderInstance
#@ stub CPNatfwtIndicateReceivedBuffers
#@ stub CPNatfwtRegisterProviderInstance
@ stdcall CreateAnycastIpAddressEntry( ptr )
@ stdcall CreateIpForwardEntry2( ptr )
@ stdcall CreateIpForwardEntry( ptr )
@ stdcall CreateIpNetEntry2( ptr )
@ stdcall CreateIpNetEntry( ptr )
#@ stub CreatePersistentTcpPortReservation
#@ stub CreatePersistentUdpPortReservation
@ stdcall CreateProxyArpEntry( long long long )
@ stdcall CreateSortedAddressPairs( ptr long ptr long long ptr ptr )
@ stdcall CreateUnicastIpAddressEntry( ptr )
@ stdcall DeleteAnycastIpAddressEntry( ptr )
@ stdcall DeleteIPAddress( long )
@ stdcall DeleteIpForwardEntry2( ptr )
@ stdcall DeleteIpForwardEntry( ptr )
@ stdcall DeleteIpNetEntry2( ptr )
@ stdcall DeleteIpNetEntry( ptr )
#@ stub DeletePersistentTcpPortReservation
#@ stub DeletePersistentUdpPortReservation
@ stdcall DeleteProxyArpEntry( long long long )
@ stdcall DeleteUnicastIpAddressEntry( ptr )
#@ stub DisableMediaSense
#@ stub do_echo_rep
#@ stub do_echo_req
@ stdcall EnableRouter( ptr ptr )
@ stdcall FlushIpNetTable( long )
@ stdcall FlushIpNetTable2( long long )
@ stub FlushIpNetTableFromStack
@ stdcall FlushIpPathTable( long )
@ stdcall FreeDnsSettings( ptr )
@ stdcall FreeInterfaceDnsSettings( ptr )
@ stdcall FreeMibTable( ptr )
@ stdcall GetAdapterIndex( wstr ptr )
@ stdcall GetAdapterOrderMap()
@ stdcall GetAdaptersAddresses( long long ptr ptr ptr )
@ stdcall GetAdaptersInfo( ptr ptr )
@ stdcall GetAnycastIpAddressEntry( ptr )
@ stdcall GetAnycastIpAddressTable( long ptr )
@ stdcall GetBestInterface( long ptr )
@ stdcall GetBestInterfaceEx( ptr ptr )
@ stub GetBestInterfaceFromStack
@ stdcall GetBestRoute( long long ptr )
@ stdcall GetBestRoute2( ptr long ptr ptr long ptr ptr )
@ stub GetBestRouteFromStack
@ stdcall GetCurrentThreadCompartmentId()
@ stdcall GetCurrentThreadCompartmentScope( ptr ptr )
@ stdcall GetDefaultCompartmentId()
@ stdcall GetDnsSettings( ptr )
@ stdcall GetExtendedTcpTable( ptr ptr long long long long )
@ stdcall GetExtendedUdpTable( ptr ptr long long long long )
@ stdcall GetFriendlyIfIndex( long )
@ stdcall GetIcmpStatisticsEx( ptr long )
@ stdcall GetIcmpStatistics( ptr )
@ stub GetIcmpStatsFromStack
@ stdcall GetIfEntry( ptr )
@ stdcall GetIfEntry2( ptr )
@ stdcall GetIfEntry2Ex( long ptr )
@ stub GetIfEntryFromStack
@ stdcall GetIfStackTable( ptr )
@ stdcall GetIfTable( ptr ptr long )
@ stdcall GetIfTable2( ptr )
@ stdcall GetIfTable2Ex( long ptr )
@ stub GetIfTableFromStack
@ stub GetIgmpList
@ stdcall GetInterfaceCompartmentId( ptr )
@ stdcall GetInterfaceDnsSettings( int128 ptr )
@ stdcall GetInterfaceInfo( ptr ptr )
@ stdcall GetInvertedIfStackTable( ptr )
@ stdcall GetIpAddrTable( ptr ptr long )
@ stub GetIpAddrTableFromStack
@ stdcall GetIpErrorString( long ptr ptr )
@ stdcall GetIpForwardEntry2( ptr )
@ stdcall GetIpForwardTable( ptr ptr long )
@ stdcall GetIpForwardTable2( long ptr )
@ stub GetIpForwardTableFromStack
@ stdcall GetIpInterfaceEntry( ptr )
@ stdcall GetIpInterfaceTable( long ptr )
@ stdcall GetIpNetEntry2( ptr )
@ stdcall GetIpNetTable( ptr ptr long )
@ stdcall GetIpNetTable2( long ptr )
@ stub GetIpNetTableFromStack
@ stdcall GetIpNetworkConnectionBandwidthEstimates( long long ptr )
@ stdcall GetIpPathEntry( ptr )
@ stdcall GetIpPathTable( long ptr )
@ stdcall GetIpStatisticsEx( ptr long )
@ stdcall GetIpStatistics( ptr )
@ stub GetIpStatsFromStack
@ stdcall GetJobCompartmentId( ptr )
@ stdcall GetMulticastIpAddressEntry( ptr )
@ stdcall GetMulticastIpAddressTable( long ptr )
@ stdcall GetNetworkConnectivityHint( ptr )
@ stdcall GetNetworkConnectivityHintForInterface( long ptr )
#@ stub GetNetworkInformation
@ stdcall GetNetworkParams( ptr ptr )
@ stdcall GetNumberOfInterfaces( ptr )
@ stdcall GetOwnerModuleFromPidAndInfo( long ptr long ptr ptr )
@ stdcall GetOwnerModuleFromTcp6Entry( ptr long ptr ptr )
@ stdcall GetOwnerModuleFromTcpEntry( ptr long ptr ptr )
@ stdcall GetOwnerModuleFromUdp6Entry( ptr long ptr ptr )
@ stdcall GetOwnerModuleFromUdpEntry( ptr long ptr ptr )
@ stdcall GetPerAdapterInfo( long ptr ptr )
@ stdcall GetPerTcp6ConnectionEStats( ptr long ptr long long ptr long long ptr long long )
#@ stub GetPerTcp6ConnectionStats
@ stdcall GetPerTcpConnectionEStats( ptr long ptr long long ptr long long ptr long long )
#@ stub GetPerTcpConnectionStats
@ stdcall GetRTTAndHopCount( long ptr long ptr )
@ stdcall GetSessionCompartmentId( long )
@ stdcall GetTcp6Table( ptr ptr long )
@ stdcall GetTcp6Table2( ptr ptr long )
@ stdcall GetTcpStatisticsEx( ptr long )
@ stdcall GetTcpStatisticsEx2( ptr long )
@ stdcall GetTcpStatistics( ptr )
@ stub GetTcpStatsFromStack
@ stdcall GetTcpTable( ptr ptr long )
@ stdcall GetTcpTable2( ptr ptr long )
@ stub GetTcpTableFromStack
@ stdcall GetTeredoPort( ptr )
@ stdcall GetUdp6Table( ptr ptr long )
@ stdcall GetUdpStatisticsEx( ptr long )
@ stdcall GetUdpStatisticsEx2( ptr long )
@ stdcall GetUdpStatistics( ptr )
@ stub GetUdpStatsFromStack
@ stdcall GetUdpTable( ptr ptr long )
@ stub GetUdpTableFromStack
@ stdcall GetUnicastIpAddressEntry( ptr )
@ stdcall GetUnicastIpAddressTable(long ptr)
@ stdcall GetUniDirectionalAdapterInfo( ptr ptr )
@ stdcall GetWPAOACSupportLevel()
@ stdcall Icmp6CreateFile()
@ stdcall Icmp6ParseReplies( ptr long )
@ stdcall Icmp6SendEcho2(ptr ptr ptr ptr ptr ptr ptr long ptr ptr long long)
@ stdcall IcmpCloseHandle(ptr)
@ stdcall IcmpCreateFile()
@ stdcall IcmpParseReplies(ptr long)
@ stdcall IcmpSendEcho2Ex(ptr ptr ptr ptr long long ptr long ptr ptr long long)
@ stdcall IcmpSendEcho2(ptr ptr ptr ptr long ptr long ptr ptr long long)
@ stdcall IcmpSendEcho(ptr long ptr long ptr ptr long long)
@ stdcall if_indextoname(long ptr) IPHLP_if_indextoname
@ stdcall if_nametoindex(str) IPHLP_if_nametoindex
@ stdcall InitializeIpForwardEntry( ptr )
@ stdcall InitializeIpInterfaceEntry( ptr )
@ stdcall InitializeUnicastIpAddressEntry( ptr )
#@ stub InternalCleanupPersistentStore
#@ stub InternalCreateAnycastIpAddressEntry
@ stdcall InternalCreateIpForwardEntry(ptr)
#@ stub InternalCreateIpForwardEntry2
@ stdcall InternalCreateIpNetEntry(ptr)
#@ stub InternalCreateIpNetEntry2
#@ stub InternalCreateUnicastIpAddressEntry
#@ stub InternalDeleteAnycastIpAddressEntry
@ stdcall InternalDeleteIpForwardEntry(ptr)
#@ stub InternalDeleteIpForwardEntry2
@ stdcall InternalDeleteIpNetEntry(ptr)
#@ stub InternalDeleteIpNetEntry2
#@ stub InternalDeleteUnicastIpAddressEntry
#@ stub InternalFindInterfaceByAddress
#@ stub InternalGetAnycastIpAddressEntry
#@ stub InternalGetAnycastIpAddressTable
#@ stub InternalGetForwardIpTable2
#@ stub InternalGetIfEntry2
@ stdcall InternalGetIfTable(ptr ptr long)
#@ stub InternalGetIfTable2
@ stdcall InternalGetIpAddrTable(ptr ptr long)
#@ stub InternalGetIpForwardEntry2
@ stdcall InternalGetIpForwardTable(ptr ptr long)
#@ stub InternalGetIpInterfaceEntry
#@ stub InternalGetIpInterfaceTable
#@ stub InternalGetIpNetEntry2
@ stdcall InternalGetIpNetTable(ptr ptr long)
#@ stub InternalGetIpNetTable2
#@ stub InternalGetMulticastIpAddressEntry
#@ stub InternalGetMulticastIpAddressTable
#@ stub InternalGetTcp6Table2
#@ stub InternalGetTcp6TableWithOwnerModule
#@ stub InternalGetTcp6TableWithOwnerPid
@ stdcall InternalGetTcpTable(ptr ptr long)
#@ stub InternalGetTcpTable2
#@ stub InternalGetTcpTableEx
#@ stub InternalGetTcpTableWithOwnerModule
#@ stub InternalGetTcpTableWithOwnerPid
#@ stub InternalGetTunnelPhysicalAdapter
#@ stub InternalGetUdp6TableWithOwnerModule
#@ stub InternalGetUdp6TableWithOwnerPid
@ stdcall InternalGetUdpTable(ptr ptr long)
#@ stub InternalGetUdpTableEx
#@ stub InternalGetUdpTableWithOwnerModule
#@ stub InternalGetUdpTableWithOwnerPid
#@ stub InternalGetUnicastIpAddressEntry
#@ stub InternalGetUnicastIpAddressTable
@ stdcall InternalSetIfEntry(ptr)
@ stdcall InternalSetIpForwardEntry(ptr)
#@ stub InternalSetIpForwardEntry2
#@ stub InternalSetIpInterfaceEntry
@ stdcall InternalSetIpNetEntry(ptr)
#@ stub InternalSetIpNetEntry2
@ stdcall InternalSetIpStats(ptr)
@ stdcall InternalSetTcpEntry(ptr)
#@ stub InternalSetTeredoPort
#@ stub InternalSetUnicastIpAddressEntry
@ stdcall IpReleaseAddress( ptr )
@ stdcall IpRenewAddress( ptr )
@ stdcall IsLocalAddress( long )
#@ stub LookupPersistentTcpPortReservation
#@ stub LookupPersistentUdpPortReservation
@ stdcall NhGetGuidFromInterfaceName( wstr ptr long long )
@ stdcall NhGetInterfaceDescriptionFromGuid( ptr ptr ptr long long )
@ stdcall NhGetInterfaceNameFromDeviceGuid( ptr ptr ptr long long )
@ stdcall NhGetInterfaceNameFromGuid( ptr ptr ptr long long )
@ stdcall NhpAllocateAndGetInterfaceInfoFromStack(ptr ptr long ptr long)
@ stub NhpGetInterfaceIndexFromStack
@ stdcall NotifyAddrChange( ptr ptr )
@ stdcall NotifyIpInterfaceChange( long ptr ptr long ptr )
@ stdcall NotifyNetworkConnectivityHintChange( ptr ptr long ptr )
@ stdcall NotifyRouteChange( ptr ptr )
@ stdcall NotifyRouteChange2( long ptr ptr long ptr )
@ stub NotifyRouteChangeEx
@ stdcall NotifyStableUnicastIpAddressTable( long ptr ptr ptr ptr )
@ stdcall NotifyTeredoPortChange( ptr ptr long ptr )
@ stdcall NotifyUnicastIpAddressChange(long ptr ptr long ptr)
@ stdcall NTPTimeToNTFileTime( ptr ptr long )
@ stdcall NTTimeToNTPTime( ptr ptr )
@ stdcall ParseNetworkString(wstr long ptr ptr ptr)
@ stdcall _PfAddFiltersToInterface@24(ptr long ptr long ptr ptr) PfAddFiltersToInterface
@ stdcall _PfAddGlobalFilterToInterface@8(ptr long) PfAddGlobalFilterToInterface
@ stdcall _PfBindInterfaceToIPAddress@12(long long ptr) PfBindInterfaceToIPAddress
@ stdcall _PfBindInterfaceToIndex@16(ptr long long ptr) PfBindInterfaceToIndex
@ stdcall _PfCreateInterface@24(long long long long long ptr) PfCreateInterface
@ stdcall _PfDeleteInterface@4(long) PfDeleteInterface
@ stdcall _PfDeleteLog@0() PfDeleteLog
@ stdcall _PfGetInterfaceStatistics@16(ptr ptr ptr long) PfGetInterfaceStatistics
@ stdcall _PfMakeLog@4(ptr) PfMakeLog
@ stdcall _PfRebindFilters@8(ptr ptr) PfRebindFilters
@ stdcall _PfRemoveFilterHandles@12(ptr long ptr) PfRemoveFilterHandles
@ stdcall _PfRemoveFiltersFromInterface@20(ptr long ptr long ptr) PfRemoveFiltersFromInterface
@ stdcall _PfRemoveGlobalFilterFromInterface@8(ptr long) PfRemoveGlobalFilterFromInterface
@ stdcall _PfSetLogBuffer@28(ptr long long long ptr ptr ptr) PfSetLogBuffer
@ stdcall _PfTestPacket@20(ptr ptr long ptr ptr) PfTestPacket
@ stdcall _PfUnBindInterface@4(long) PfUnBindInterface
#@ stub register_icmp
@ stdcall ResolveIpNetEntry2( ptr ptr )
#@ stub ResolveNeighbor
#@ stub RestoreMediaSense
@ stdcall SendARP( long long ptr ptr )
@ stdcall SetAdapterIpAddress(str long long long long)
@ stub SetBlockRoutes
@ stdcall SetCurrentThreadCompartmentId( long )
@ stdcall SetCurrentThreadCompartmentScope( long )
@ stdcall SetDnsSettings( ptr )
@ stdcall SetIfEntry( ptr )
@ stub SetIfEntryToStack
@ stdcall SetInterfaceDnsSettings( int128 ptr )
@ stdcall SetIpForwardEntry2( ptr )
@ stdcall SetIpForwardEntry( ptr )
@ stub SetIpForwardEntryToStack
@ stdcall SetIpInterfaceEntry( ptr )
@ stub SetIpMultihopRouteEntryToStack
@ stdcall SetIpNetEntry2( ptr )
@ stdcall SetIpNetEntry( ptr )
@ stub SetIpNetEntryToStack
@ stub SetIpRouteEntryToStack
@ stdcall SetIpStatisticsEx( ptr long )
@ stdcall SetIpStatistics( ptr )
@ stub SetIpStatsToStack
@ stdcall SetIpTTL( long )
@ stdcall SetJobCompartmentId( ptr long )
#@ stub SetNetworkInformation
@ stdcall SetPerTcp6ConnectionEStats( ptr long ptr long long long )
#@ stub SetPerTcp6ConnectionStats
@ stdcall SetPerTcpConnectionEStats( ptr long ptr long long long )
#@ stub SetPerTcpConnectionStats
@ stub SetProxyArpEntryToStack
@ stub SetRouteWithRef
@ stdcall SetSessionCompartmentId( long long )
@ stdcall SetTcpEntry( ptr )
@ stub SetTcpEntryToStack
@ stdcall SetUnicastIpAddressEntry( ptr )
@ stdcall UnenableRouter( ptr ptr )
@ stdcall AllocateAndGetInterfaceInfoFromStack(ptr ptr long ptr long)
@ stdcall CancelIfTimestampConfigChange(ptr)
@ stdcall CaptureInterfaceHardwareCrossTimestamp(ptr ptr)
@ stdcall CloseCompartment(ptr)
@ stdcall CloseGetIPPhysicalInterfaceForDestination(ptr)
@ stdcall ConvertRemoteInterfaceAliasToLuid(ptr wstr ptr)
@ stdcall ConvertRemoteInterfaceGuidToLuid(ptr ptr ptr)
@ stdcall ConvertRemoteInterfaceIndexToLuid(ptr long ptr)
@ stdcall ConvertRemoteInterfaceLuidToAlias(ptr ptr ptr long)
@ stdcall ConvertRemoteInterfaceLuidToGuid(ptr ptr ptr)
@ stdcall ConvertRemoteInterfaceLuidToIndex(ptr ptr ptr)
@ stdcall ConvertStringToInterfacePhysicalAddress(wstr ptr)
@ stdcall CreateCompartment(ptr)
@ stdcall CreateFlVirtualInterface(ptr)
@ stdcall CreatePersistentTcpPortReservation(long long ptr)
@ stdcall CreatePersistentUdpPortReservation(long long ptr)
@ stdcall DeleteCompartment(ptr)
@ stdcall DeleteFlVirtualInterface(ptr)
@ stdcall DeletePersistentTcpPortReservation(long long)
@ stdcall DeletePersistentUdpPortReservation(long long)
@ stdcall DisableMediaSense(ptr ptr)
@ stdcall GetFlVirtualInterface(ptr)
@ stdcall GetFlVirtualInterfaceTable(long ptr)
@ stdcall GetInterfaceActiveTimestampCapabilities(ptr ptr)
@ stdcall GetInterfaceCurrentTimestampCapabilities(ptr ptr)
@ stdcall GetInterfaceHardwareTimestampCapabilities(ptr ptr)
@ stdcall GetInterfaceSupportedTimestampCapabilities(ptr ptr)
@ stdcall GetNetworkInformation(ptr ptr ptr ptr long)
@ stdcall GetPerTcp6ConnectionStats(ptr long ptr long ptr long ptr long)
@ stdcall GetPerTcpConnectionStats(ptr long ptr long ptr long ptr long)
@ stdcall InitializeCompartmentEntry(ptr)
@ stdcall InitializeFlVirtualInterfaceEntry(ptr)
@ stdcall InternalCleanupPersistentStore(long ptr)
@ stdcall InternalCreateAnycastIpAddressEntry(ptr ptr)
@ stdcall InternalCreateIpForwardEntry2(ptr ptr)
@ stdcall InternalCreateIpNetEntry2(ptr ptr)
@ stdcall InternalCreateOrRefIpForwardEntry2(ptr ptr)
@ stdcall InternalCreateUnicastIpAddressEntry(ptr ptr)
@ stdcall InternalDeleteAnycastIpAddressEntry(ptr ptr)
@ stdcall InternalDeleteIpForwardEntry2(ptr ptr)
@ stdcall InternalDeleteIpNetEntry2(ptr ptr)
@ stdcall InternalDeleteUnicastIpAddressEntry(ptr ptr)
@ stdcall InternalFindInterfaceByAddress(ptr ptr)
@ stdcall InternalGetAnycastIpAddressEntry(ptr ptr)
@ stdcall InternalGetAnycastIpAddressTable(ptr long ptr)
@ stdcall InternalGetBoundTcp6EndpointTable(ptr ptr long)
@ stdcall InternalGetBoundTcpEndpointTable(ptr ptr long)
@ stdcall InternalGetForwardIpTable2(ptr long ptr)
@ stdcall InternalGetIPPhysicalInterfaceForDestination(ptr long ptr ptr ptr ptr ptr)
@ stdcall InternalGetIfEntry2(ptr ptr)
@ stdcall InternalGetIfTable2(ptr ptr)
@ stdcall InternalGetIpForwardEntry2(ptr ptr)
@ stdcall InternalGetIpInterfaceEntry(ptr ptr)
@ stdcall InternalGetIpInterfaceTable(ptr long ptr)
@ stdcall InternalGetIpNetEntry2(ptr ptr)
@ stdcall InternalGetIpNetTable2(ptr long ptr)
@ stdcall InternalGetMulticastIpAddressEntry(ptr ptr)
@ stdcall InternalGetMulticastIpAddressTable(ptr long ptr)
@ stdcall InternalGetRtcSlotInformation(ptr ptr ptr)
@ stdcall InternalGetTcp6Table2(ptr ptr long)
@ stdcall InternalGetTcp6TableWithOwnerModule(ptr ptr long)
@ stdcall InternalGetTcp6TableWithOwnerPid(ptr ptr long)
@ stdcall InternalGetTcpDynamicPortRange(ptr ptr)
@ stdcall InternalGetTcpTable2(ptr ptr long)
@ stdcall InternalGetTcpTableEx(ptr ptr long)
@ stdcall InternalGetTcpTableWithOwnerModule(ptr ptr long)
@ stdcall InternalGetTcpTableWithOwnerPid(ptr ptr long)
@ stdcall InternalGetTunnelPhysicalAdapter(ptr ptr)
@ stdcall InternalGetUdp6Table2(ptr ptr long)
@ stdcall InternalGetUdp6TableWithOwnerModule(ptr ptr long)
@ stdcall InternalGetUdp6TableWithOwnerPid(ptr ptr long)
@ stdcall InternalGetUdpDynamicPortRange(ptr ptr)
@ stdcall InternalGetUdpTable2(ptr ptr long)
@ stdcall InternalGetUdpTableEx(ptr ptr long)
@ stdcall InternalGetUdpTableWithOwnerModule(ptr ptr long)
@ stdcall InternalGetUdpTableWithOwnerPid(ptr ptr long)
@ stdcall InternalGetUnicastIpAddressEntry(ptr ptr)
@ stdcall InternalGetUnicastIpAddressTable(ptr long ptr)
@ stdcall InternalIcmpCreateFileEx(long)
@ stdcall InternalSetIpForwardEntry2(ptr ptr)
@ stdcall InternalSetIpInterfaceEntry(ptr ptr)
@ stdcall InternalSetIpNetEntry2(ptr ptr)
@ stdcall InternalSetTcpDynamicPortRange(long long)
@ stdcall InternalSetTeredoPort(long)
@ stdcall InternalSetUdpDynamicPortRange(long long)
@ stdcall InternalSetUnicastIpAddressEntry(ptr ptr)
@ stdcall LookupPersistentTcpPortReservation(long long ptr)
@ stdcall LookupPersistentUdpPortReservation(long long ptr)
@ stdcall NotifyCompartmentChange(ptr ptr long ptr)
@ stdcall NotifyIfTimestampConfigChange(ptr ptr ptr)
@ stdcall OpenCompartment(long ptr)
@ stdcall -arch=win64 PfAddFiltersToInterface(ptr long ptr long ptr ptr)
@ stdcall -arch=win64 PfAddGlobalFilterToInterface(ptr long)
@ stdcall -arch=win64 PfBindInterfaceToIPAddress(long long ptr)
@ stdcall -arch=win64 PfBindInterfaceToIndex(ptr long long ptr)
@ stdcall -arch=win64 PfCreateInterface(long long long long long ptr)
@ stdcall -arch=win64 PfDeleteInterface(long)
@ stdcall -arch=win64 PfDeleteLog()
@ stdcall -arch=win64 PfGetInterfaceStatistics(ptr ptr ptr long)
@ stdcall -arch=win64 PfMakeLog(ptr)
@ stdcall -arch=win64 PfRebindFilters(ptr ptr)
@ stdcall -arch=win64 PfRemoveFilterHandles(ptr long ptr)
@ stdcall -arch=win64 PfRemoveFiltersFromInterface(ptr long ptr long ptr)
@ stdcall -arch=win64 PfRemoveGlobalFilterFromInterface(ptr long)
@ stdcall -arch=win64 PfSetLogBuffer(ptr long long long ptr ptr ptr)
@ stdcall -arch=win64 PfTestPacket(ptr ptr long ptr ptr)
@ stdcall -arch=win64 PfUnBindInterface(long)
@ stdcall RegisterInterfaceTimestampConfigChange(ptr ptr ptr)
@ stdcall ResolveNeighbor(ptr ptr ptr)
@ stdcall RestoreMediaSense(ptr ptr)
@ stdcall SetFlVirtualInterface(ptr)
@ stdcall SetNetworkInformation(ptr long wstr)
@ stdcall SetPerTcp6ConnectionStats(ptr long ptr long long)
@ stdcall SetPerTcpConnectionStats(ptr long ptr long long)
@ stdcall UnregisterInterfaceTimestampConfigChange(ptr)
@ stdcall do_echo_rep(ptr long ptr long ptr ptr long long ptr ptr)
@ stdcall do_echo_req(ptr long ptr long ptr ptr long long ptr ptr)
@ stdcall register_icmp()
