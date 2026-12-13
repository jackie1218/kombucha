@ stdcall DebugExtensionInitialize(ptr ptr)
@ stdcall DebugExtensionNotify(long int64)
@ stdcall DebugExtensionUninitialize()
@ stdcall DllRegisterServer()
@ stdcall JetAddColumn(ptr ptr ptr ptr ptr ptr ptr) JetAddColumnA
@ stdcall JetAddColumnA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetAddColumnW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetAttachDatabase(ptr ptr ptr) JetAttachDatabaseA
@ stdcall JetAttachDatabase2(ptr ptr ptr ptr) JetAttachDatabase2A
@ stdcall JetAttachDatabase2A(ptr ptr ptr ptr)
@ stdcall JetAttachDatabase2W(ptr ptr ptr ptr)
@ stdcall JetAttachDatabase3(ptr ptr ptr ptr ptr) JetAttachDatabase3A
@ stdcall JetAttachDatabase3A(ptr ptr ptr ptr ptr)
@ stdcall JetAttachDatabase3W(ptr ptr ptr ptr ptr)
@ stdcall JetAttachDatabaseA(ptr ptr ptr)
@ stdcall JetAttachDatabaseW(ptr ptr ptr)
@ stdcall JetAttachDatabaseWithStreaming(ptr ptr ptr ptr ptr ptr) JetAttachDatabaseWithStreamingA
@ stdcall JetAttachDatabaseWithStreamingA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetAttachDatabaseWithStreamingW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetBackup(ptr ptr ptr) JetBackupA
@ stdcall JetBackupA(ptr ptr ptr)
@ stdcall JetBackupInstance(ptr ptr ptr ptr) JetBackupInstanceA
@ stdcall JetBackupInstanceA(ptr ptr ptr ptr)
@ stdcall JetBackupInstanceW(ptr ptr ptr ptr)
@ stdcall JetBackupW(ptr ptr ptr)
@ stdcall JetBeginDatabaseIncrementalReseed(ptr ptr ptr ptr) JetBeginDatabaseIncrementalReseedA
@ stdcall JetBeginDatabaseIncrementalReseedA(ptr ptr ptr ptr)
@ stdcall JetBeginDatabaseIncrementalReseedW(ptr ptr ptr ptr)
@ stdcall JetBeginExternalBackup(ptr)
@ stdcall JetBeginExternalBackupInstance(ptr ptr)
@ stdcall JetBeginSession(ptr ptr ptr ptr) JetBeginSessionA
@ stdcall JetBeginSessionA(ptr ptr ptr ptr)
@ stdcall JetBeginSessionW(ptr ptr ptr ptr)
@ stdcall JetBeginSurrogateBackup(ptr ptr ptr ptr)
@ stdcall JetBeginTransaction(ptr)
@ stdcall JetBeginTransaction2(ptr ptr)
@ stdcall JetBeginTransaction3(ptr int64 long)
@ stdcall JetCloseDatabase(ptr ptr ptr)
@ stdcall JetCloseFile(ptr)
@ stdcall JetCloseFileInstance(ptr ptr)
@ stdcall JetCloseTable(ptr ptr)
@ stdcall JetCommitTransaction(ptr ptr)
@ stdcall JetCommitTransaction2(ptr ptr ptr ptr)
@ stdcall JetCompact(ptr ptr ptr ptr ptr ptr) JetCompactA
@ stdcall JetCompactA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetCompactW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetComputeStats(ptr ptr)
@ stdcall JetConfigureProcessForCrashDump(ptr)
@ stdcall JetConsumeLogData(ptr ptr ptr ptr ptr)
@ stdcall JetConvertDDL(ptr ptr ptr ptr ptr) JetConvertDDLA
@ stdcall JetConvertDDLA(ptr ptr ptr ptr ptr)
@ stdcall JetConvertDDLW(ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabase(ptr ptr ptr ptr ptr) JetCreateDatabaseA
@ stdcall JetCreateDatabase2(ptr ptr ptr ptr ptr) JetCreateDatabase2A
@ stdcall JetCreateDatabase2A(ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabase2W(ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabase3(ptr ptr ptr ptr ptr ptr) JetCreateDatabase3A
@ stdcall JetCreateDatabase3A(ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabase3W(ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabaseA(ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabaseW(ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabaseWithStreaming(ptr ptr ptr ptr ptr ptr ptr) JetCreateDatabaseWithStreamingA
@ stdcall JetCreateDatabaseWithStreamingA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateDatabaseWithStreamingW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateEncryptionKey(ptr ptr ptr ptr)
@ stdcall JetCreateIndex(ptr ptr ptr ptr ptr ptr ptr) JetCreateIndexA
@ stdcall JetCreateIndex2(ptr ptr ptr ptr) JetCreateIndex2A
@ stdcall JetCreateIndex2A(ptr ptr ptr ptr)
@ stdcall JetCreateIndex2W(ptr ptr ptr ptr)
@ stdcall JetCreateIndex3A(ptr ptr ptr ptr)
@ stdcall JetCreateIndex3W(ptr ptr ptr ptr)
@ stdcall JetCreateIndex4A(ptr ptr ptr ptr)
@ stdcall JetCreateIndex4W(ptr ptr ptr ptr)
@ stdcall JetCreateIndexA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateIndexW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateInstance(ptr ptr) JetCreateInstanceA
@ stdcall JetCreateInstance2(ptr ptr ptr ptr) JetCreateInstance2A
@ stdcall JetCreateInstance2A(ptr ptr ptr ptr)
@ stdcall JetCreateInstance2W(ptr ptr ptr ptr)
@ stdcall JetCreateInstanceA(ptr ptr)
@ stdcall JetCreateInstanceW(ptr ptr)
@ stdcall JetCreateTable(ptr ptr ptr ptr ptr ptr) JetCreateTableA
@ stdcall JetCreateTableA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex(ptr ptr ptr) JetCreateTableColumnIndexA
@ stdcall JetCreateTableColumnIndex2(ptr ptr ptr) JetCreateTableColumnIndex2A
@ stdcall JetCreateTableColumnIndex2A(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex2W(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex3A(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex3W(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex4A(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex4W(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex5A(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndex5W(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndexA(ptr ptr ptr)
@ stdcall JetCreateTableColumnIndexW(ptr ptr ptr)
@ stdcall JetCreateTableW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetDBUtilities(ptr) JetDBUtilitiesA
@ stdcall JetDBUtilitiesA(ptr)
@ stdcall JetDBUtilitiesW(ptr)
@ stdcall JetDatabaseScan(ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragment(ptr ptr ptr ptr ptr ptr) JetDefragmentA
@ stdcall JetDefragment2(ptr ptr ptr ptr ptr ptr ptr) JetDefragment2A
@ stdcall JetDefragment2A(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragment2W(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragment3(ptr ptr ptr ptr ptr ptr ptr ptr) JetDefragment3A
@ stdcall JetDefragment3A(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragment3W(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragmentA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetDefragmentW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetDelete(ptr ptr)
@ stdcall JetDeleteColumn(ptr ptr ptr) JetDeleteColumnA
@ stdcall JetDeleteColumn2(ptr ptr ptr ptr) JetDeleteColumn2A
@ stdcall JetDeleteColumn2A(ptr ptr ptr ptr)
@ stdcall JetDeleteColumn2W(ptr ptr ptr ptr)
@ stdcall JetDeleteColumnA(ptr ptr ptr)
@ stdcall JetDeleteColumnW(ptr ptr ptr)
@ stdcall JetDeleteIndex(ptr ptr ptr) JetDeleteIndexA
@ stdcall JetDeleteIndexA(ptr ptr ptr)
@ stdcall JetDeleteIndexW(ptr ptr ptr)
@ stdcall JetDeleteTable(ptr ptr ptr) JetDeleteTableA
@ stdcall JetDeleteTable2(ptr ptr ptr ptr) JetDeleteTable2A
@ stdcall JetDeleteTable2A(ptr ptr ptr ptr)
@ stdcall JetDeleteTable2W(ptr ptr ptr ptr)
@ stdcall JetDeleteTableA(ptr ptr ptr)
@ stdcall JetDeleteTableW(ptr ptr ptr)
@ stdcall JetDetachDatabase(ptr ptr) JetDetachDatabaseA
@ stdcall JetDetachDatabase2(ptr ptr ptr) JetDetachDatabase2A
@ stdcall JetDetachDatabase2A(ptr ptr ptr)
@ stdcall JetDetachDatabase2W(ptr ptr ptr)
@ stdcall JetDetachDatabaseA(ptr ptr)
@ stdcall JetDetachDatabaseW(ptr ptr)
@ stdcall JetDupCursor(ptr ptr ptr ptr)
@ stdcall JetDupSession(ptr ptr)
@ stdcall JetDupSession2(ptr ptr ptr)
@ stdcall JetEnableFaultInjection(ptr)
@ stdcall JetEnableMultiInstance(ptr ptr ptr) JetEnableMultiInstanceA
@ stdcall JetEnableMultiInstanceA(ptr ptr ptr)
@ stdcall JetEnableMultiInstanceW(ptr ptr ptr)
@ stdcall JetEndDatabaseIncrementalReseed(ptr ptr ptr ptr ptr ptr) JetEndDatabaseIncrementalReseedA
@ stdcall JetEndDatabaseIncrementalReseedA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetEndDatabaseIncrementalReseedW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetEndExternalBackup()
@ stdcall JetEndExternalBackupInstance(ptr)
@ stdcall JetEndExternalBackupInstance2(ptr ptr)
@ stdcall JetEndSession(ptr ptr)
@ stdcall JetEndSurrogateBackup(ptr ptr)
@ stdcall JetEnumerateColumns(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetEscrowUpdate(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetExternalRestore(ptr ptr ptr ptr ptr ptr ptr ptr) JetExternalRestoreA
@ stdcall JetExternalRestore2(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr) JetExternalRestore2A
@ stdcall JetExternalRestore2A(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetExternalRestore2W(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetExternalRestoreA(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetExternalRestoreW(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetFreeBuffer(ptr)
@ stdcall JetGetAttachInfo(ptr ptr ptr) JetGetAttachInfoA
@ stdcall JetGetAttachInfoA(ptr ptr ptr)
@ stdcall JetGetAttachInfoInstance(ptr ptr ptr ptr) JetGetAttachInfoInstanceA
@ stdcall JetGetAttachInfoInstanceA(ptr ptr ptr ptr)
@ stdcall JetGetAttachInfoInstanceW(ptr ptr ptr ptr)
@ stdcall JetGetAttachInfoW(ptr ptr ptr)
@ stdcall JetGetBookmark(ptr ptr ptr ptr ptr)
@ stdcall JetGetColumnInfo(ptr ptr ptr ptr ptr ptr ptr) JetGetColumnInfoA
@ stdcall JetGetColumnInfoA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetColumnInfoW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetCounter(ptr ptr ptr)
@ stdcall JetGetCurrentIndex(ptr ptr ptr ptr) JetGetCurrentIndexA
@ stdcall JetGetCurrentIndexA(ptr ptr ptr ptr)
@ stdcall JetGetCurrentIndexW(ptr ptr ptr ptr)
@ stdcall JetGetCursorInfo(ptr ptr ptr ptr ptr)
@ stdcall JetGetDatabaseFileInfo(ptr ptr ptr ptr) JetGetDatabaseFileInfoA
@ stdcall JetGetDatabaseFileInfoA(ptr ptr ptr ptr)
@ stdcall JetGetDatabaseFileInfoW(ptr ptr ptr ptr)
@ stdcall JetGetDatabaseInfo(ptr ptr ptr ptr ptr) JetGetDatabaseInfoA
@ stdcall JetGetDatabaseInfoA(ptr ptr ptr ptr ptr)
@ stdcall JetGetDatabaseInfoW(ptr ptr ptr ptr ptr)
@ stdcall JetGetDatabasePages(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetErrorInfoW(ptr ptr ptr ptr ptr)
@ stdcall JetGetIndexInfo(ptr ptr ptr ptr ptr ptr ptr) JetGetIndexInfoA
@ stdcall JetGetIndexInfoA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetIndexInfoW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetInstanceInfo(ptr ptr) JetGetInstanceInfoA
@ stdcall JetGetInstanceInfoA(ptr ptr)
@ stdcall JetGetInstanceInfoW(ptr ptr)
@ stdcall JetGetInstanceMiscInfo(ptr ptr ptr ptr)
@ stdcall JetGetLS(ptr ptr ptr ptr)
@ stdcall JetGetLock(ptr ptr ptr)
@ stdcall JetGetLogFileInfo(ptr ptr ptr ptr) JetGetLogFileInfoA
@ stdcall JetGetLogFileInfoA(ptr ptr ptr ptr)
@ stdcall JetGetLogFileInfoW(ptr ptr ptr ptr)
@ stdcall JetGetLogInfo(ptr ptr ptr) JetGetLogInfoA
@ stdcall JetGetLogInfoA(ptr ptr ptr)
@ stdcall JetGetLogInfoInstance(ptr ptr ptr ptr) JetGetLogInfoInstanceA
@ stdcall JetGetLogInfoInstance2(ptr ptr ptr ptr ptr) JetGetLogInfoInstance2A
@ stdcall JetGetLogInfoInstance2A(ptr ptr ptr ptr ptr)
@ stdcall JetGetLogInfoInstance2W(ptr ptr ptr ptr ptr)
@ stdcall JetGetLogInfoInstanceA(ptr ptr ptr ptr)
@ stdcall JetGetLogInfoInstanceW(ptr ptr ptr ptr)
@ stdcall JetGetLogInfoW(ptr ptr ptr)
@ stdcall JetGetMaxDatabaseSize(ptr ptr ptr ptr)
@ stdcall JetGetObjectInfo(ptr ptr ptr ptr ptr ptr ptr ptr) JetGetObjectInfoA
@ stdcall JetGetObjectInfoA(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetObjectInfoW(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetPageInfo(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetPageInfo2(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetRBSFileInfoA(ptr ptr ptr ptr)
@ stdcall JetGetRBSFileInfoW(ptr ptr ptr ptr)
@ stdcall JetGetRecordPosition(ptr ptr ptr ptr)
@ stdcall JetGetRecordSize(ptr ptr ptr ptr)
@ stdcall JetGetRecordSize2(ptr ptr ptr ptr)
@ stdcall JetGetRecordSize3(ptr ptr ptr ptr)
@ stdcall JetGetResourceParam(ptr ptr ptr ptr)
@ stdcall JetGetSecondaryIndexBookmark(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetSessionInfo(ptr ptr ptr ptr)
@ stdcall JetGetSessionParameter(ptr ptr ptr ptr ptr)
@ stdcall JetGetSystemParameter(ptr ptr ptr ptr ptr ptr) JetGetSystemParameterA
@ stdcall JetGetSystemParameterA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetSystemParameterW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetTableColumnInfo(ptr ptr ptr ptr ptr ptr) JetGetTableColumnInfoA
@ stdcall JetGetTableColumnInfoA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetTableColumnInfoW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetTableIndexInfo(ptr ptr ptr ptr ptr ptr) JetGetTableIndexInfoA
@ stdcall JetGetTableIndexInfoA(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetTableIndexInfoW(ptr ptr ptr ptr ptr ptr)
@ stdcall JetGetTableInfo(ptr ptr ptr ptr ptr) JetGetTableInfoA
@ stdcall JetGetTableInfoA(ptr ptr ptr ptr ptr)
@ stdcall JetGetTableInfoW(ptr ptr ptr ptr ptr)
@ stdcall JetGetThreadStats(ptr ptr)
@ stdcall JetGetTruncateLogInfoInstance(ptr ptr ptr ptr) JetGetTruncateLogInfoInstanceA
@ stdcall JetGetTruncateLogInfoInstanceA(ptr ptr ptr ptr)
@ stdcall JetGetTruncateLogInfoInstanceW(ptr ptr ptr ptr)
@ stdcall JetGetVersion(ptr ptr)
@ stdcall JetGotoBookmark(ptr ptr ptr ptr)
@ stdcall JetGotoPosition(ptr ptr ptr)
@ stdcall JetGotoSecondaryIndexBookmark(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetGrowDatabase(ptr ptr ptr ptr)
@ stdcall JetIdle(ptr ptr)
@ stdcall JetIndexRecordCount(ptr ptr ptr ptr)
@ stdcall JetIndexRecordCount2(ptr ptr ptr int64)
@ stdcall JetInit(ptr)
@ stdcall JetInit2(ptr ptr)
@ stdcall JetInit3(ptr ptr ptr) JetInit3A
@ stdcall JetInit3A(ptr ptr ptr)
@ stdcall JetInit3W(ptr ptr ptr)
@ stdcall JetInit4(ptr ptr ptr) JetInit4A
@ stdcall JetInit4A(ptr ptr ptr)
@ stdcall JetInit4W(ptr ptr ptr)
@ stdcall JetIntersectIndexes(ptr ptr ptr ptr ptr)
@ stdcall JetMakeKey(ptr ptr ptr ptr ptr)
@ stdcall JetMove(ptr ptr ptr ptr)
@ stdcall JetOSSnapshotAbort(ptr ptr)
@ stdcall JetOSSnapshotEnd(ptr ptr)
@ stdcall JetOSSnapshotFreeze(ptr ptr ptr ptr) JetOSSnapshotFreezeA
@ stdcall JetOSSnapshotFreezeA(ptr ptr ptr ptr)
@ stdcall JetOSSnapshotFreezeW(ptr ptr ptr ptr)
@ stdcall JetOSSnapshotGetFreezeInfo(ptr ptr ptr ptr) JetOSSnapshotGetFreezeInfoA
@ stdcall JetOSSnapshotGetFreezeInfoA(ptr ptr ptr ptr)
@ stdcall JetOSSnapshotGetFreezeInfoW(ptr ptr ptr ptr)
@ stdcall JetOSSnapshotPrepare(ptr ptr)
@ stdcall JetOSSnapshotPrepareInstance(ptr ptr ptr)
@ stdcall JetOSSnapshotThaw(ptr ptr)
@ stdcall JetOSSnapshotTruncateLog(ptr ptr)
@ stdcall JetOSSnapshotTruncateLogInstance(ptr ptr ptr)
@ stdcall JetOnlinePatchDatabasePage(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenDatabase(ptr ptr ptr ptr ptr) JetOpenDatabaseA
@ stdcall JetOpenDatabaseA(ptr ptr ptr ptr ptr)
@ stdcall JetOpenDatabaseW(ptr ptr ptr ptr ptr)
@ stdcall JetOpenFile(ptr ptr ptr ptr) JetOpenFileA
@ stdcall JetOpenFileA(ptr ptr ptr ptr)
@ stdcall JetOpenFileInstance(ptr ptr ptr ptr ptr) JetOpenFileInstanceA
@ stdcall JetOpenFileInstanceA(ptr ptr ptr ptr ptr)
@ stdcall JetOpenFileInstanceW(ptr ptr ptr ptr ptr)
@ stdcall JetOpenFileSectionInstance(ptr ptr ptr ptr ptr ptr ptr ptr ptr) JetOpenFileSectionInstanceA
@ stdcall JetOpenFileSectionInstanceA(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenFileSectionInstanceW(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenFileW(ptr ptr ptr ptr)
@ stdcall JetOpenTable(ptr ptr ptr ptr ptr ptr ptr) JetOpenTableA
@ stdcall JetOpenTableA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenTableW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenTempTable(ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenTempTable2(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenTempTable3(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetOpenTemporaryTable(ptr ptr)
@ stdcall JetOpenTemporaryTable2(ptr ptr)
@ stdcall JetPatchDatabasePages(ptr ptr ptr ptr ptr ptr ptr) JetPatchDatabasePagesA
@ stdcall JetPatchDatabasePagesA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPatchDatabasePagesW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPrepareToCommitTransaction(ptr ptr ptr ptr)
@ stdcall JetPrepareUpdate(ptr ptr ptr)
@ stdcall JetPrereadColumnsByReference(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPrereadIndexRange(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPrereadIndexRanges(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPrereadKeys(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetPrereadTablesW(ptr ptr ptr ptr ptr)
@ stdcall JetRBSCancelRevert(ptr)
@ stdcall JetRBSExecuteRevert(ptr ptr ptr)
@ stdcall JetRBSPrepareRevert(ptr ptr ptr ptr ptr ptr)
@ stdcall JetReadFile(ptr ptr ptr ptr)
@ stdcall JetReadFileInstance(ptr ptr ptr ptr ptr)
@ stdcall JetRegisterCallback(ptr ptr ptr ptr ptr ptr)
@ stdcall JetRemoveLogfileA(ptr ptr ptr)
@ stdcall JetRemoveLogfileW(ptr ptr ptr)
@ stdcall JetRenameColumn(ptr ptr ptr ptr ptr) JetRenameColumnA
@ stdcall JetRenameColumnA(ptr ptr ptr ptr ptr)
@ stdcall JetRenameColumnW(ptr ptr ptr ptr ptr)
@ stdcall JetRenameTable(ptr ptr ptr ptr) JetRenameTableA
@ stdcall JetRenameTableA(ptr ptr ptr ptr)
@ stdcall JetRenameTableW(ptr ptr ptr ptr)
@ stdcall JetResetCounter(ptr ptr)
@ stdcall JetResetSessionContext(ptr)
@ stdcall JetResetTableSequential(ptr ptr ptr)
@ stdcall JetResizeDatabase(ptr ptr ptr ptr ptr)
@ stdcall JetRestore(ptr ptr) JetRestoreA
@ stdcall JetRestore2(ptr ptr ptr) JetRestore2A
@ stdcall JetRestore2A(ptr ptr ptr)
@ stdcall JetRestore2W(ptr ptr ptr)
@ stdcall JetRestoreA(ptr ptr)
@ stdcall JetRestoreInstance(ptr ptr ptr ptr) JetRestoreInstanceA
@ stdcall JetRestoreInstanceA(ptr ptr ptr ptr)
@ stdcall JetRestoreInstanceW(ptr ptr ptr ptr)
@ stdcall JetRestoreW(ptr ptr)
@ stdcall JetRetrieveColumn(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetRetrieveColumnByReference(ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetRetrieveColumnFromRecordStream(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetRetrieveColumns(ptr ptr ptr ptr)
@ stdcall JetRetrieveKey(ptr ptr ptr ptr ptr ptr)
@ stdcall JetRetrieveTaggedColumnList(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetRollback(ptr ptr)
@ stdcall JetSeek(ptr ptr ptr)
@ stdcall JetSetColumn(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetSetColumnDefaultValue(ptr ptr ptr ptr ptr ptr ptr) JetSetColumnDefaultValueA
@ stdcall JetSetColumnDefaultValueA(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetSetColumnDefaultValueW(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetSetColumns(ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex(ptr ptr ptr) JetSetCurrentIndexA
@ stdcall JetSetCurrentIndex2(ptr ptr ptr ptr) JetSetCurrentIndex2A
@ stdcall JetSetCurrentIndex2A(ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex2W(ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex3(ptr ptr ptr ptr ptr) JetSetCurrentIndex3A
@ stdcall JetSetCurrentIndex3A(ptr ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex3W(ptr ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex4(ptr ptr ptr ptr ptr ptr) JetSetCurrentIndex4A
@ stdcall JetSetCurrentIndex4A(ptr ptr ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndex4W(ptr ptr ptr ptr ptr ptr)
@ stdcall JetSetCurrentIndexA(ptr ptr ptr)
@ stdcall JetSetCurrentIndexW(ptr ptr ptr)
@ stdcall JetSetCursorFilter(ptr ptr ptr ptr ptr)
@ stdcall JetSetDatabaseSize(ptr ptr ptr ptr) JetSetDatabaseSizeA
@ stdcall JetSetDatabaseSizeA(ptr ptr ptr ptr)
@ stdcall JetSetDatabaseSizeW(ptr ptr ptr ptr)
@ stdcall JetSetIndexRange(ptr ptr ptr)
@ stdcall JetSetLS(ptr ptr ptr ptr)
@ stdcall JetSetMaxDatabaseSize(ptr ptr ptr ptr)
@ stdcall JetSetResourceParam(ptr ptr ptr ptr)
@ stdcall JetSetSessionContext(ptr ptr)
@ stdcall JetSetSessionParameter(ptr ptr ptr ptr)
@ stdcall JetSetSystemParameter(ptr ptr ptr ptr ptr) JetSetSystemParameterA
@ stdcall JetSetSystemParameterA(ptr ptr ptr ptr ptr)
@ stdcall JetSetSystemParameterW(ptr ptr ptr ptr ptr)
@ stdcall JetSetTableInfo(ptr ptr ptr ptr ptr) JetSetTableInfoA
@ stdcall JetSetTableInfoA(ptr ptr ptr ptr ptr)
@ stdcall JetSetTableInfoW(ptr ptr ptr ptr ptr) JetSetTableInfoA
@ stdcall JetSetTableSequential(ptr ptr ptr)
@ stdcall JetSnapshotStart(ptr ptr ptr) JetSnapshotStartA
@ stdcall JetSnapshotStartA(ptr ptr ptr)
@ stdcall JetSnapshotStartW(ptr ptr ptr)
@ stdcall JetSnapshotStop(ptr ptr)
@ stdcall JetStopBackup()
@ stdcall JetStopBackupInstance(ptr)
@ stdcall JetStopService()
@ stdcall JetStopServiceInstance(ptr)
@ stdcall JetStopServiceInstance2(ptr ptr)
@ stdcall JetStreamRecords(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall JetTerm(ptr)
@ stdcall JetTerm2(ptr ptr)
@ stdcall JetTest(ptr ptr ptr)
@ stdcall JetTestHook(ptr ptr)
@ stdcall JetTracing(ptr ptr ptr)
@ stdcall JetTruncateLog()
@ stdcall JetTruncateLogInstance(ptr)
@ stdcall JetUnregisterCallback(ptr ptr ptr ptr)
@ stdcall JetUpdate(ptr ptr ptr ptr ptr)
@ stdcall JetUpdate2(ptr ptr ptr ptr ptr ptr)
@ stdcall JetUpgradeDatabase(ptr ptr ptr ptr) JetUpgradeDatabaseA
@ stdcall JetUpgradeDatabaseA(ptr ptr ptr ptr)
@ stdcall JetUpgradeDatabaseW(ptr ptr ptr ptr)
@ stdcall ese(ptr ptr)
@ extern rgEDBGGlobals
