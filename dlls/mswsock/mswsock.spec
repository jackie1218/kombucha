@ stdcall AcceptEx(long long ptr long long long ptr ptr)
@ stdcall EnumProtocolsA(ptr ptr ptr) ws2_32.WSAEnumProtocolsA
@ stdcall EnumProtocolsW(ptr ptr ptr) ws2_32.WSAEnumProtocolsW
@ stdcall GetAcceptExSockaddrs(ptr long long long ptr ptr ptr ptr)
@ stdcall GetAddressByNameA(long ptr str ptr long ptr ptr ptr ptr ptr)
@ stdcall GetAddressByNameW(long ptr wstr ptr long ptr ptr ptr ptr ptr)
@ stdcall GetNameByTypeA(ptr ptr long)
@ stdcall GetNameByTypeW(ptr ptr long)
@ stdcall GetServiceA(long ptr str long ptr ptr ptr)
@ stdcall GetServiceW(long ptr wstr long ptr ptr ptr)
@ stdcall GetSocketErrorMessageW(long)
@ stdcall GetTypeByNameA(str ptr)
@ stdcall GetTypeByNameW(wstr ptr)
@ stdcall MigrateWinsockConfiguration(ptr long long)
@ stub NPLoadNameSpaces
@ stub NSPStartup
@ stdcall ProcessSocketNotifications(long long ptr long long ptr ptr) MSWSOCK_ProcessSocketNotifications
@ stub ServiceMain
@ stdcall SetServiceA(long long long ptr ptr ptr)
@ stdcall SetServiceW(long long long ptr ptr ptr)
@ stub StartWsdpService
@ stub StopWsdpService
@ stub SvchostPushServiceGlobals
@ stdcall TransmitFile(long long long long ptr ptr long)
@ stdcall WSARecvEx(long ptr long ptr)
@ stub WSPStartup
@ stdcall dn_expand(ptr ptr ptr ptr long)
@ stdcall getnetbyname(str)
@ stdcall inet_network(str)
@ stdcall rcmd(ptr long str str str ptr)
@ stdcall rexec(ptr long str str str ptr)
@ stdcall rresvport(ptr)
@ stdcall s_perror(str long)
@ stdcall sethostname(str long)
