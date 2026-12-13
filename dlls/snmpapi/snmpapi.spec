@ stdcall SnmpSvcAddrIsIpx(str ptr ptr)
@ stdcall SnmpSvcAddrToSocket(str ptr)
@ stub SnmpSvcBufRevAndCpy
@ stub SnmpSvcBufRevInPlace
@ stub SnmpSvcDecodeMessage
@ stub SnmpSvcEncodeMessage
@ stub SnmpSvcGenerateAuthFailTrap
@ stub SnmpSvcGenerateColdStartTrap
@ stub SnmpSvcGenerateLinkDownTrap
@ stub SnmpSvcGenerateLinkUpTrap
@ stub SnmpSvcGenerateTrap
@ stub SnmpSvcGenerateWarmStartTrap
@ stdcall SnmpSvcGetEnterpriseOID()
@ stdcall SnmpSvcGetUptime()
@ stdcall SnmpSvcGetUptimeFromTime(long)
@ stdcall SnmpSvcInitUptime()
@ stub SnmpSvcReleaseMessage
@ stub SnmpSvcReportEvent
@ stdcall SnmpSvcSetLogLevel(long)
@ stdcall SnmpSvcSetLogType(long)
@ stdcall SnmpTfxClose(ptr)
@ stdcall SnmpTfxOpen(long ptr)
@ stdcall SnmpTfxQuery(ptr long ptr ptr ptr)
@ stdcall SnmpUtilAnsiToUnicode(ptr long str long)
@ stdcall SnmpUtilAsnAnyCpy(ptr ptr)
@ stdcall SnmpUtilAsnAnyFree(ptr)
@ varargs SnmpUtilDbgPrint(long str)
@ stdcall SnmpUtilIdsToA(ptr long)
@ stdcall SnmpUtilMemAlloc(long)
@ stdcall SnmpUtilMemFree(ptr)
@ stdcall SnmpUtilMemReAlloc(ptr long)
@ stdcall SnmpUtilOctetsCmp(ptr ptr)
@ stdcall SnmpUtilOctetsCpy(ptr ptr)
@ stdcall SnmpUtilOctetsFree(ptr)
@ stdcall SnmpUtilOctetsNCmp(ptr ptr long)
@ stdcall SnmpUtilOidAppend(ptr ptr)
@ stdcall SnmpUtilOidCmp(ptr ptr)
@ stdcall SnmpUtilOidCpy(ptr ptr)
@ stdcall SnmpUtilOidFree(ptr)
@ stdcall SnmpUtilOidNCmp(ptr ptr long)
@ stdcall SnmpUtilOidToA(ptr)
@ stdcall SnmpUtilPrintAsnAny(ptr)
@ stdcall SnmpUtilPrintOid(ptr)
@ stub SnmpUtilStrlenW
@ stdcall SnmpUtilUTF8ToUnicode(ptr long str long)
@ stdcall SnmpUtilUnicodeToAnsi(ptr long wstr long)
@ stdcall SnmpUtilUnicodeToUTF8(ptr long wstr long)
@ stdcall SnmpUtilVarBindCpy(ptr ptr)
@ stdcall SnmpUtilVarBindFree(ptr)
@ stdcall SnmpUtilVarBindListCpy(ptr ptr)
@ stdcall SnmpUtilVarBindListFree(ptr)
