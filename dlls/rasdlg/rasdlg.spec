@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall DwTerminalDlg(wstr long long wstr long)
@ stdcall GetRasDialOutProtocols()
@ stub RasAutodialDisableDlgA
@ stub RasAutodialDisableDlgW
@ stdcall RasAutodialQueryDlgA(long str str long ptr)
@ stdcall RasAutodialQueryDlgW(long wstr wstr long ptr)
@ stdcall RasDialDlgA(str str str ptr)
@ stdcall RasDialDlgW(wstr wstr wstr ptr)
@ stdcall RasEntryDlgA(str str ptr)
@ stdcall RasEntryDlgW(wstr wstr ptr)
@ stdcall RasHandleDiagnostics(long wstr long ptr)
@ stub RasMonitorDlgA
@ stub RasMonitorDlgW
@ stdcall RasPhonebookDlgA(str str ptr)
@ stdcall RasPhonebookDlgW(wstr wstr ptr)
@ stdcall RasSrvAddPropPages(ptr ptr long ptr ptr)
@ stub RasSrvAddWizPages
@ stdcall RasSrvAllowConnectionsConfig(ptr)
@ stdcall RasSrvCleanupService()
@ stdcall RasSrvEnumConnections(ptr ptr ptr)
@ stdcall RasSrvHangupConnection(ptr)
@ stdcall RasSrvInitializeService()
@ stdcall RasSrvIsConnectionConnected(ptr ptr)
@ stdcall RasSrvIsICConfigured(ptr)
@ stdcall RasSrvIsServiceRunning(ptr)
@ stub RasSrvQueryShowIcon
@ stdcall RasUserEnableManualDial(long long long)
@ stdcall RasUserGetManualDial(long long ptr)
@ stdcall RasUserPrefsDlg(long)
@ stub RasWizCreateNewEntry
@ stub RasWizGetNCCFlags
@ stub RasWizGetSuggestedEntryName
@ stub RasWizGetUserInputConnectionName
@ stub RasWizIsEntryRenamable
@ stub RasWizQueryMaxPageCount
@ stub RasWizSetEntryName
@ stdcall RouterEntryDlgA(str str str ptr)
@ stdcall RouterEntryDlgW(wstr wstr wstr ptr)
