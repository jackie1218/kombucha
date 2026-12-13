@ stub _AbortMerges@16
@ stub BeginCacheTransaction
@ stdcall BindIFilterFromStorage(ptr ptr ptr)
@ stdcall BindIFilterFromStream(ptr ptr ptr)
@ stub CIBuildQueryNode
@ stub CIBuildQueryTree
@ stub CICreateCommand
@ stub CIGetGlobalPropertyList
@ stub CIMakeICommand
@ stub CIRestrictionToFullTree
@ stdcall CIState(wstr wstr ptr)
@ stub CITextToFullTree
@ stub CITextToFullTreeEx
@ stub CITextToSelectTree
@ stub CITextToSelectTreeEx
@ stub CiSvcMain
@ stub CollectCIISAPIPerformanceData
@ stub CollectCIPerformanceData
@ stub CollectFILTERPerformanceData
@ stub CreateSecurityStore
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stub DoneCIISAPIPerformanceData
@ stub DoneCIPerformanceData
@ stub DoneFILTERPerformanceData
@ stub EndCacheTransaction
@ stub _ForceMasterMerge@16
@ stub FsCiShutdown
@ stub InitializeCIISAPIPerformanceData
@ stub InitializeCIPerformanceData
@ stub InitializeFILTERPerformanceData
@ stub _LoadBHIFilter@16
@ stdcall LoadBinaryFilter(wstr ptr)
@ stdcall LoadIFilter(wstr ptr ptr)
@ stdcall LoadIFilterEx(wstr long ptr ptr)
@ stdcall LoadTextFilter(wstr ptr)
@ stub LocateCatalogs
@ stdcall LocateCatalogsA(str long ptr ptr ptr ptr)
@ stdcall LocateCatalogsW(wstr long ptr ptr ptr ptr)
@ stub SetCatalogState
@ stub SetupCache
@ stub SetupCacheEx
@ stub _StartFWCiSvcWork@12
@ stub _StopFWCiSvcWork@16
@ stub SvcEntry_CiSvc
