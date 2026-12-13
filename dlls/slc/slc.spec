@ stub SLpAuthenticateGenuineTicketResponse
@ stub SLpBeginGenuineTicketTransaction
@ stdcall SLpCheckProductKey(wstr ptr)
@ stub SLpGetGenuineBlob
@ stdcall SLpGetGenuineLocal(ptr ptr ptr)
@ stub SLpGetLicenseAcquisitionInfo
@ stub SLpGetMachineUGUID
@ stdcall SLpUpdateComponentTokens(wstr long)
@ stub SLpVLActivateProduct
@ stdcall SLClose(ptr) sppc.SLClose
@ stdcall SLConsumeRight(ptr ptr ptr wstr ptr)
@ stdcall SLConsumeWindowsRight(long)
@ stdcall SLDepositOfflineConfirmationId(ptr ptr wstr wstr)
@ stdcall SLDepositOfflineConfirmationIdEx(ptr ptr wstr wstr long)
@ stdcall SLFireEvent(ptr wstr ptr)
@ stdcall SLGenerateOfflineInstallationId(ptr ptr ptr)
@ stdcall SLGenerateOfflineInstallationIdEx(ptr ptr ptr ptr)
@ stdcall SLGetApplicationInformation(ptr ptr wstr ptr ptr ptr)
@ stdcall SLGetGenuineInformation(ptr wstr ptr ptr ptr)
@ stdcall SLGetInstalledProductKeyIds(ptr ptr ptr ptr)
@ stub SLGetInstalledSAMLicenseApplications
@ stdcall SLGetLicense(ptr ptr ptr ptr)
@ stdcall SLGetLicenseFileId(ptr long ptr ptr)
@ stdcall SLGetLicenseInformation(ptr ptr wstr ptr ptr ptr)
@ stdcall SLGetLicensingStatusInformation(ptr ptr ptr wstr ptr ptr) sppc.SLGetLicensingStatusInformation
@ stdcall SLGetPKeyId(ptr wstr wstr long ptr ptr)
@ stdcall SLGetPKeyInformation(ptr ptr wstr ptr ptr ptr)
@ stdcall SLGetPolicyInformation(ptr wstr ptr ptr ptr)
@ stdcall SLGetPolicyInformationDWORD(ptr wstr ptr)
@ stdcall SLGetProductSkuInformation(ptr ptr wstr ptr ptr ptr)
@ stub SLGetSAMLicense
@ stdcall SLGetSLIDList(ptr long ptr long ptr ptr)
@ stdcall SLGetServiceInformation(ptr wstr ptr ptr ptr)
@ stdcall SLGetWindowsInformation(wstr ptr ptr ptr)
@ stdcall SLGetWindowsInformationDWORD(wstr ptr)
@ stdcall SLInstallLicense(ptr long ptr ptr)
@ stdcall SLInstallProofOfPurchase(ptr wstr wstr long ptr ptr)
@ stub SLInstallSAMLicense
@ stdcall SLIsWindowsGenuineLocal(ptr)
@ stdcall SLOpen(ptr) sppc.SLOpen
@ stdcall SLReArmWindows()
@ stdcall SLRegisterEvent(ptr wstr ptr ptr)
@ stdcall SLRegisterWindowsEvent(ptr long)
@ stdcall SLSetCurrentProductKey(ptr ptr ptr)
@ stdcall SLSetGenuineInformation(ptr wstr long long ptr)
@ stdcall SLUninstallLicense(ptr ptr)
@ stdcall SLUninstallProofOfPurchase(ptr ptr)
@ stub SLUninstallSAMLicense
@ stdcall SLUnregisterEvent(ptr wstr ptr ptr)
@ stdcall SLUnregisterWindowsEvent(ptr long)
