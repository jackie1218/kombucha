1 stdcall SpInitialize(ptr ptr ptr)
2 stdcall KerbDomainChangeCallback(ptr)
3 stdcall SpLsaModeInitialize(long ptr ptr ptr)
4 stdcall SpUserModeInitialize(long ptr ptr ptr)
32 stdcall SpInstanceInit(long ptr ptr)

@ stdcall -private DllMain(long long ptr)
@ stub KerbCreateTokenFromTicket
@ stdcall KerbCreateTokenFromTicketForKdc(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall KerbIsInitialized()
@ stdcall KerbKdcCallBack(ptr)
@ stdcall KerbMakeKdcCall(ptr ptr ptr ptr ptr long long ptr ptr)
@ stdcall Kerberos()
