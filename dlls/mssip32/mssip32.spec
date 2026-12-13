@ stdcall CryptSIPGetInfo(ptr)
@ stdcall CryptSIPGetRegWorkingFlags(ptr)
@ stdcall CryptSIPCreateIndirectData(ptr ptr ptr) wintrust.CryptSIPCreateIndirectData
@ stdcall CryptSIPGetSignedDataMsg(ptr ptr long ptr ptr) wintrust.CryptSIPGetSignedDataMsg
@ stdcall CryptSIPPutSignedDataMsg(ptr long ptr long ptr) wintrust.CryptSIPPutSignedDataMsg
@ stdcall CryptSIPRemoveSignedDataMsg(ptr long) wintrust.CryptSIPRemoveSignedDataMsg
@ stdcall CryptSIPVerifyIndirectData(ptr ptr) wintrust.CryptSIPVerifyIndirectData
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
