@ stdcall BCryptAddContextFunction(long wstr long wstr long) bcrypt.BCryptAddContextFunction
@ stdcall BCryptAddContextFunctionProvider(long wstr long wstr wstr long) bcrypt.BCryptAddContextFunctionProvider
@ stdcall BCryptCloseAlgorithmProvider(ptr long) bcrypt.BCryptCloseAlgorithmProvider
@ stdcall BCryptConfigureContext(long wstr ptr) bcrypt.BCryptConfigureContext
@ stdcall BCryptConfigureContextFunction(long wstr long wstr ptr) bcrypt.BCryptConfigureContextFunction
@ stdcall BCryptCreateContext(long wstr ptr) bcrypt.BCryptCreateContext
@ stdcall BCryptCreateHash(ptr ptr ptr long ptr long long) bcrypt.BCryptCreateHash
@ stdcall BCryptCreateMultiHash(ptr ptr long ptr long ptr long long) bcrypt.BCryptCreateMultiHash
@ stdcall BCryptDecapsulate(ptr ptr long ptr long ptr long) bcrypt.BCryptDecapsulate
@ stdcall BCryptDecrypt(ptr ptr long ptr ptr long ptr long ptr long) bcrypt.BCryptDecrypt
@ stdcall BCryptDeleteContext(long wstr) bcrypt.BCryptDeleteContext
@ stdcall BCryptDeriveKey(ptr wstr ptr ptr long ptr long) bcrypt.BCryptDeriveKey
@ stdcall BCryptDeriveKeyCapi(ptr ptr ptr long long) bcrypt.BCryptDeriveKeyCapi
@ stdcall BCryptDeriveKeyPBKDF2(ptr ptr long ptr long int64 ptr long long) bcrypt.BCryptDeriveKeyPBKDF2
@ stdcall BCryptDestroyHash(ptr) bcrypt.BCryptDestroyHash
@ stdcall BCryptDestroyKey(ptr) bcrypt.BCryptDestroyKey
@ stdcall BCryptDestroySecret(ptr) bcrypt.BCryptDestroySecret
@ stdcall BCryptDuplicateHash(ptr ptr ptr long long) bcrypt.BCryptDuplicateHash
@ stdcall BCryptDuplicateKey(ptr ptr ptr long long) bcrypt.BCryptDuplicateKey
@ stdcall BCryptEncapsulate(ptr ptr long ptr ptr long ptr long) bcrypt.BCryptEncapsulate
@ stdcall BCryptEncrypt(ptr ptr long ptr ptr long ptr long ptr long) bcrypt.BCryptEncrypt
@ stdcall BCryptEnumAlgorithms(long ptr ptr long) bcrypt.BCryptEnumAlgorithms
@ stdcall BCryptEnumContextFunctionProviders(long wstr long wstr ptr ptr) bcrypt.BCryptEnumContextFunctionProviders
@ stdcall BCryptEnumContextFunctions(long wstr long ptr ptr) bcrypt.BCryptEnumContextFunctions
@ stdcall BCryptEnumContexts(long ptr ptr) bcrypt.BCryptEnumContexts
@ stdcall BCryptEnumProviders(wstr ptr ptr long) bcrypt.BCryptEnumProviders
@ stdcall BCryptEnumRegisteredProviders(ptr ptr) bcrypt.BCryptEnumRegisteredProviders
@ stdcall BCryptExportKey(ptr ptr wstr ptr long ptr long) bcrypt.BCryptExportKey
@ stdcall BCryptFinalizeKeyPair(ptr long) bcrypt.BCryptFinalizeKeyPair
@ stdcall BCryptFinishHash(ptr ptr long long) bcrypt.BCryptFinishHash
@ stdcall BCryptFreeBuffer(ptr) bcrypt.BCryptFreeBuffer
@ stdcall BCryptGenRandom(ptr ptr long long) bcrypt.BCryptGenRandom
@ stdcall BCryptGenerateKeyPair(ptr ptr long long) bcrypt.BCryptGenerateKeyPair
@ stdcall BCryptGenerateSymmetricKey(ptr ptr ptr long ptr long long) bcrypt.BCryptGenerateSymmetricKey
@ stdcall BCryptGetFipsAlgorithmMode(ptr) bcrypt.BCryptGetFipsAlgorithmMode
@ stdcall BCryptGetProperty(ptr wstr ptr long ptr long) bcrypt.BCryptGetProperty
@ stdcall BCryptHash(ptr ptr long ptr long ptr long) bcrypt.BCryptHash
@ stdcall BCryptHashData(ptr ptr long long) bcrypt.BCryptHashData
@ stdcall BCryptImportKey(ptr ptr wstr ptr ptr long ptr long long) bcrypt.BCryptImportKey
@ stdcall BCryptImportKeyPair(ptr ptr wstr ptr ptr long long) bcrypt.BCryptImportKeyPair
@ stdcall BCryptKeyDerivation(ptr ptr ptr long ptr long) bcrypt.BCryptKeyDerivation
@ stdcall BCryptOpenAlgorithmProvider(ptr wstr wstr long) bcrypt.BCryptOpenAlgorithmProvider
@ stdcall BCryptProcessMultiOperations(ptr long ptr long long) bcrypt.BCryptProcessMultiOperations
@ stdcall BCryptQueryContextConfiguration(long wstr ptr ptr) bcrypt.BCryptQueryContextConfiguration
@ stdcall BCryptQueryContextFunctionConfiguration(long wstr long wstr ptr ptr) bcrypt.BCryptQueryContextFunctionConfiguration
@ stdcall BCryptQueryContextFunctionProperty(long wstr long wstr wstr ptr ptr) bcrypt.BCryptQueryContextFunctionProperty
@ stdcall BCryptQueryProviderRegistration(wstr long long ptr ptr) bcrypt.BCryptQueryProviderRegistration
@ stdcall BCryptRegisterConfigChangeNotify(ptr) bcrypt.BCryptRegisterConfigChangeNotify
@ stdcall BCryptRegisterProvider(wstr long ptr) bcrypt.BCryptRegisterProvider
@ stdcall BCryptRemoveContextFunction(long wstr long wstr) bcrypt.BCryptRemoveContextFunction
@ stdcall BCryptRemoveContextFunctionProvider(long wstr long wstr wstr) bcrypt.BCryptRemoveContextFunctionProvider
@ stdcall BCryptResolveProviders(wstr long wstr wstr long long ptr ptr) bcrypt.BCryptResolveProviders
@ stdcall BCryptSecretAgreement(ptr ptr ptr long) bcrypt.BCryptSecretAgreement
@ stdcall BCryptSetAuditingInterface(ptr) bcrypt.BCryptSetAuditingInterface
@ stdcall BCryptSetContextFunctionProperty(long wstr long wstr wstr long ptr) bcrypt.BCryptSetContextFunctionProperty
@ stdcall BCryptSetProperty(ptr wstr ptr long long) bcrypt.BCryptSetProperty
@ stdcall BCryptSignHash(ptr ptr ptr long ptr long ptr long) bcrypt.BCryptSignHash
@ stdcall BCryptUnregisterConfigChangeNotify(ptr) bcrypt.BCryptUnregisterConfigChangeNotify
@ stdcall BCryptUnregisterProvider(wstr) bcrypt.BCryptUnregisterProvider
@ stdcall BCryptVerifySignature(ptr ptr ptr long ptr long long) bcrypt.BCryptVerifySignature
@ stdcall GetIsolationServerInterface(wstr ptr long)
@ stdcall GetKeyStorageInterface(wstr ptr long)
@ stdcall GetSChannelInterface(wstr ptr long)
@ stdcall NCryptCloseKeyProtector(ptr)
@ stdcall NCryptCloseProtectionDescriptor(ptr)
@ stdcall NCryptCreateClaim(ptr ptr long ptr ptr long ptr long)
@ stdcall NCryptCreatePersistedKey(ptr ptr wstr wstr long long)
@ stdcall NCryptCreateProtectionDescriptor(wstr long ptr)
@ stdcall NCryptDecapsulate(ptr ptr long ptr long ptr long)
@ stdcall NCryptDecrypt(ptr ptr long ptr ptr long ptr long)
@ stdcall NCryptDeleteKey(ptr long)
@ stdcall NCryptDeriveKey(ptr wstr ptr ptr long ptr long)
@ stdcall NCryptDuplicateKeyProtectorHandle(ptr ptr long)
@ stdcall NCryptEncapsulate(ptr ptr long ptr ptr long ptr long)
@ stdcall NCryptEncrypt(ptr ptr long ptr ptr long ptr long)
@ stdcall NCryptEnumAlgorithms(ptr long ptr ptr long)
@ stdcall NCryptEnumKeys(ptr wstr ptr ptr long)
@ stdcall NCryptEnumStorageProviders(ptr ptr long)
@ stdcall NCryptExportKey(ptr ptr wstr ptr ptr long ptr long)
@ stdcall NCryptFinalizeKey(ptr long)
@ stdcall NCryptFreeBuffer(ptr)
@ stdcall NCryptFreeObject(ptr)
@ stdcall NCryptGetProperty(ptr wstr ptr long ptr long)
@ stdcall NCryptGetProtectionDescriptorInfo(ptr ptr long ptr)
@ stdcall NCryptImportKey(ptr ptr wstr ptr ptr ptr long long)
@ stdcall NCryptIsAlgSupported(ptr wstr long)
@ stdcall NCryptIsKeyHandle(ptr)
@ stdcall NCryptKeyDerivation(ptr ptr ptr long ptr long)
@ stdcall NCryptNotifyChangeKey(ptr ptr long)
@ stdcall NCryptOpenKey(ptr ptr wstr long long)
@ stdcall NCryptOpenKeyProtector(ptr wstr long)
@ stdcall NCryptOpenStorageProvider(ptr wstr long)
@ stdcall NCryptProtectKey(ptr ptr ptr long ptr long ptr long)
@ stdcall NCryptProtectSecret(ptr long ptr long ptr ptr ptr ptr)
@ stdcall NCryptQueryProtectionDescriptorName(wstr ptr ptr long)
@ stdcall NCryptRegisterProtectionDescriptorName(wstr wstr long)
@ stdcall NCryptSecretAgreement(ptr ptr ptr long)
@ stdcall NCryptSetAuditingInterface(ptr)
@ stdcall NCryptSetProperty(ptr wstr ptr long long)
@ stdcall NCryptSignHash(ptr ptr ptr long ptr long ptr long)
@ stdcall NCryptStreamClose(ptr)
@ stdcall NCryptStreamOpenToProtect(ptr long ptr ptr ptr)
@ stdcall NCryptStreamOpenToUnprotect(ptr long ptr ptr)
@ stdcall NCryptStreamOpenToUnprotectEx(ptr long ptr ptr)
@ stdcall NCryptStreamUpdate(ptr ptr ptr long)
@ stdcall NCryptTranslateHandle(ptr ptr ptr ptr long long)
@ stdcall NCryptUnprotectKey(ptr ptr long ptr long ptr long)
@ stdcall NCryptUnprotectSecret(ptr long ptr long ptr ptr ptr ptr)
@ stdcall NCryptVerifyClaim(ptr ptr long ptr ptr long ptr long)
@ stdcall NCryptVerifySignature(ptr ptr ptr long ptr long long)
@ stdcall SslChangeNotify(ptr long)
@ stdcall SslCombineKeys(ptr ptr ptr ptr wstr long)
@ stdcall SslComputeClientAuthHash(ptr ptr ptr wstr ptr long ptr long)
@ stdcall SslComputeEapKeyBlock(ptr ptr ptr long ptr long ptr long)
@ stdcall SslComputeFinishedHash(ptr ptr ptr ptr long long)
@ stdcall SslComputeSessionHash(ptr long long ptr ptr long long)
@ stdcall SslCreateClientAuthHash(ptr ptr long long wstr long)
@ stdcall SslCreateEphemeralKey(ptr ptr long long long long ptr long long)
@ stdcall SslCreateHandshakeHash(ptr ptr long long long)
@ stdcall SslDecrementProviderReferenceCount(ptr)
@ stdcall SslDecryptPacket(ptr ptr ptr long ptr long ptr int64 long)
@ stdcall SslDeriveSessionTicketKey(ptr ptr ptr long ptr wstr ptr long)
@ stdcall SslDuplicateTranscriptHash(ptr ptr ptr long)
@ stdcall SslEncryptPacket(ptr ptr ptr long ptr long ptr int64 long long)
@ stdcall SslEnumCipherSuites(ptr ptr ptr ptr long)
@ stdcall SslEnumCipherSuitesEx(ptr ptr ptr ptr long)
@ stdcall SslEnumEccCurves(ptr ptr ptr long)
@ stdcall SslEnumGroups(ptr ptr ptr long)
@ stdcall SslEnumProtocolProviders(ptr ptr long)
@ stdcall SslExpandBinderKey(ptr ptr ptr wstr long)
@ stdcall SslExpandExporterMasterKey(ptr ptr ptr ptr wstr long)
@ stdcall SslExpandNextGenTrafficKey(ptr ptr ptr ptr long)
@ stdcall SslExpandPreSharedKey(ptr ptr ptr long ptr ptr long)
@ stdcall SslExpandResumptionMasterKey(ptr ptr ptr ptr ptr long)
@ stdcall SslExpandTrafficKeys(ptr ptr ptr ptr ptr ptr long)
@ stdcall SslExpandWriteKey(ptr ptr ptr ptr long)
@ stdcall SslExportKey(ptr ptr wstr ptr long ptr long)
@ stdcall SslExportKeyingMaterial(ptr ptr str ptr long ptr long ptr long long)
@ stdcall SslExtractEarlyKey(ptr ptr ptr long long ptr long)
@ stdcall SslExtractHandshakeKey(ptr ptr ptr ptr long long long)
@ stdcall SslExtractMasterKey(ptr ptr ptr ptr long)
@ stdcall SslFreeBuffer(ptr)
@ stdcall SslFreeObject(ptr long)
@ stdcall SslGenerateMasterKey(ptr ptr ptr ptr long long ptr ptr long ptr long)
@ stdcall SslGeneratePreMasterKey(ptr ptr ptr ptr long long ptr ptr long ptr)
@ stdcall SslGenerateSessionKeys(ptr ptr ptr ptr ptr long)
@ stdcall SslGetCipherSuitePRFHashAlgorithm(ptr long long long ptr long)
@ stdcall SslGetKeyProperty(ptr wstr ptr ptr long)
@ stdcall SslGetProviderProperty(ptr wstr ptr ptr ptr long)
@ stdcall SslGetSessionTicketProtectionHeaderSize(ptr ptr ptr long)
@ stdcall SslHashHandshake(ptr ptr ptr long long)
@ stdcall SslImportKey(ptr ptr wstr ptr long long)
@ stdcall SslImportMasterKey(ptr ptr ptr long long ptr ptr long long)
@ stdcall SslIncrementProviderReferenceCount(ptr)
@ stdcall SslLookupCipherLengths(ptr long long long ptr long long)
@ stdcall SslLookupCipherSuiteInfo(ptr long long long ptr long)
@ stdcall SslOpenPrivateKey(ptr ptr ptr long)
@ stdcall SslOpenProvider(ptr wstr long)
@ stdcall SslProtectSessionTicket(ptr ptr ptr long ptr long ptr)
@ stdcall SslSignHash(ptr ptr ptr long ptr long ptr long)
@ stdcall SslUnprotectSessionTicket(ptr ptr ptr long ptr long ptr)
@ stdcall SslVerifySignature(ptr ptr ptr long ptr long long)
