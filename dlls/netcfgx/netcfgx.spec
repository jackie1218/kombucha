@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stub HrDiAddComponentToINetCfg
@ stdcall LanaCfgFromCommandArgs(ptr)
@ stub ModemClassCoInstaller
@ stdcall NetCfgDiagFromCommandArgs(ptr)
@ stdcall NetCfgDiagRepairRegistryBindings(ptr)
@ stdcall NetClassInstaller(long ptr ptr)
@ stdcall NetPropPageProvider(ptr ptr ptr)
@ stdcall OnMachineUILanguageInit(wstr wstr)
@ stdcall OnMachineUILanguageSwitch(wstr wstr ptr)
@ stub RasAddBindings
@ stub RasCountBindings
@ stub RasRemoveBindings
@ stub SvchostChangeSvchostGroup
@ stub UpdateLanaConfigUsingAnswerfile
