/*
 * Extensible Storage Engine (ESENT / JET) definitions
 *
 * Copyright 2026 Wine contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#ifndef _ESENT_H_
#define _ESENT_H_

#include <windef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JET_API WINAPI

typedef ULONG_PTR JET_API_PTR;
typedef LONG      JET_ERR;

typedef JET_API_PTR   JET_HANDLE;
typedef JET_API_PTR   JET_INSTANCE;
typedef JET_API_PTR   JET_SESID;
typedef JET_API_PTR   JET_TABLEID;
typedef JET_API_PTR   JET_LS;
typedef JET_API_PTR   JET_OSSNAPID;
typedef unsigned long JET_DBID;
typedef unsigned long JET_COLUMNID;
typedef unsigned long JET_GRBIT;
typedef unsigned long JET_OBJTYP;
typedef unsigned long JET_COLTYP;
typedef unsigned long JET_CBTYP;
typedef unsigned long JET_SNP;
typedef unsigned long JET_SNT;
typedef unsigned long JET_TABLEID_UNUSED;

typedef char       *JET_PSTR;
typedef const char *JET_PCSTR;
typedef WCHAR      *JET_PWSTR;
typedef const WCHAR *JET_PCWSTR;

typedef JET_ERR (JET_API *JET_PFNSTATUS)(JET_SESID sesid, JET_SNP snp, JET_SNT snt, void *pv);
typedef JET_ERR (JET_API *JET_CALLBACK)(JET_SESID sesid, JET_DBID dbid, JET_TABLEID tableid,
                                        JET_CBTYP cbtyp, void *pvArg1, void *pvArg2,
                                        void *pvContext, JET_API_PTR ulUnused);
typedef void *(JET_API *JET_PFNREALLOC)(void *pvContext, void *pv, unsigned long cb);

#define JET_instanceNil    (~(JET_INSTANCE)0)
#define JET_sesidNil       (~(JET_SESID)0)
#define JET_tableidNil     (~(JET_TABLEID)0)
#define JET_dbidNil        ((JET_DBID)0xffffffff)
#define JET_bitNil         0

/* Version / limits */
#define JET_cbNameMost           64
#define JET_cbFullNameMost       255
#define JET_cbColumnLVPageOverhead 82
#define JET_cbKeyMost            255
#define JET_cbKeyMostMin         255
#define JET_cbBookmarkMost       256
#define JET_cbSecondaryKeyMost   255
#define JET_ccolKeyMost          12
#define JET_ccolMost             0x0000fee0
#define JET_ccolFixedMost        0x0000007f
#define JET_ccolVarMost          0x00000080
#define JET_ccolTaggedMost       (JET_ccolMost - 0x000000ff)

/* Error and warning codes */
#define JET_errSuccess                          0
#define JET_wrnNyi                              (-1)
#define JET_errRfsFailure                       (-100)
#define JET_errRfsNotArmed                      (-101)
#define JET_errFileClose                        (-102)
#define JET_errOutOfThreads                     (-103)
#define JET_errTooManyIO                        (-105)
#define JET_errTaskDropped                      (-106)
#define JET_errInternalError                    (-107)

#define JET_errCallbackFailed                   (-400)
#define JET_errCallbackNotResolved              (-401)
#define JET_errOSSnapshotInvalidSequence        (-402)
#define JET_errOSSnapshotTimeOut                (-403)
#define JET_errOSSnapshotNotAllowed             (-404)
#define JET_errOSSnapshotInvalidSnapId          (-405)

#define JET_errOutOfMemory                      (-1011)
#define JET_errOutOfCursors                     (-1012)
#define JET_errOutOfBuffers                     (-1013)
#define JET_errTooManyIndexes                   (-1014)
#define JET_errTooManyKeys                      (-1015)
#define JET_errRecordDeleted                    (-1016)
#define JET_errReadVerifyFailure                (-1018)
#define JET_errOutOfFileHandles                 (-1020)
#define JET_errDiskIO                           (-1022)
#define JET_errInvalidPath                      (-1023)
#define JET_errInvalidSystemPath                (-1024)
#define JET_errInvalidLogDirectory              (-1025)
#define JET_errRecordTooBig                     (-1026)
#define JET_errTooManyOpenDatabases             (-1027)
#define JET_errInvalidDatabase                  (-1028)
#define JET_errNotInitialized                   (-1029)
#define JET_errAlreadyInitialized               (-1030)
#define JET_errInitInProgress                   (-1031)
#define JET_errFileAccessDenied                 (-1032)
#define JET_errBufferTooSmall                   (-1038)
#define JET_wrnSeekNotEqual                     1039
#define JET_errTooManyColumns                   (-1040)
#define JET_errContainerNotEmpty                (-1043)
#define JET_errInvalidFilename                  (-1044)
#define JET_errInvalidBookmark                  (-1045)
#define JET_errColumnInUse                      (-1046)
#define JET_errInvalidBufferSize                (-1047)
#define JET_errColumnNotUpdatable               (-1048)
#define JET_errIndexInUse                       (-1051)
#define JET_errLinkNotSupported                 (-1052)
#define JET_errNullKeyDisallowed                (-1053)
#define JET_errNotInTransaction                 (-1054)
#define JET_wrnNoErrorInfo                      1055
#define JET_errMustRollback                     (-1057)
#define JET_wrnNoIdleActivity                   1058
#define JET_errTooManyActiveUsers               (-1059)
#define JET_errInvalidCountry                   (-1061)
#define JET_errInvalidLanguageId                (-1062)
#define JET_errInvalidCodePage                  (-1063)
#define JET_errInvalidLCMapStringFlags          (-1064)
#define JET_errVersionStoreEntryTooBig          (-1065)
#define JET_errVersionStoreOutOfMemoryAndCleanupTimedOut (-1066)
#define JET_wrnNoWriteLock                      1067
#define JET_wrnColumnSetNull                    1068
#define JET_errVersionStoreOutOfMemory          (-1069)
#define JET_errCannotIndex                      (-1071)
#define JET_errRecordNotDeleted                 (-1072)
#define JET_errTooManyMempoolEntries            (-1073)
#define JET_errOutOfObjectIDs                   (-1074)
#define JET_errOutOfLongValueIDs                (-1075)
#define JET_errOutOfAutoincrementValues         (-1076)
#define JET_errOutOfDbtimeValues                (-1077)
#define JET_errOutOfSequentialIndexValues       (-1078)
#define JET_errRunningInOneInstanceMode         (-1080)
#define JET_errRunningInMultiInstanceMode       (-1081)
#define JET_errSystemParamsAlreadySet           (-1082)
#define JET_errSystemPathInUse                  (-1083)
#define JET_errLogFilePathInUse                 (-1084)
#define JET_errTempPathInUse                    (-1085)
#define JET_errInstanceNameInUse                (-1086)
#define JET_errInstanceUnavailable              (-1090)
#define JET_errDatabaseUnavailable              (-1091)
#define JET_errInstanceUnavailableDueToFatalLogDiskFull (-1092)

#define JET_errOutOfSessions                    (-1101)
#define JET_errWriteConflict                    (-1102)
#define JET_errTransTooDeep                     (-1103)
#define JET_errInvalidSesid                     (-1104)
#define JET_errWriteConflictPrimaryIndex        (-1105)
#define JET_errInTransaction                    (-1108)
#define JET_errRollbackRequired                 (-1109)
#define JET_errTransReadOnly                    (-1110)
#define JET_errSessionWriteConflict             (-1111)
#define JET_errRecordTooBigForBackwardCompatibility (-1112)
#define JET_errCannotMaterializeForwardOnlySort (-1113)
#define JET_errSesidTableIdMismatch             (-1114)
#define JET_errInvalidInstance                  (-1115)

#define JET_errDatabaseDuplicate                (-1201)
#define JET_errDatabaseInUse                    (-1202)
#define JET_errDatabaseNotFound                 (-1203)
#define JET_errDatabaseInvalidName              (-1204)
#define JET_errDatabaseInvalidPages             (-1205)
#define JET_errDatabaseCorrupted                (-1206)
#define JET_errDatabaseLocked                   (-1207)
#define JET_errCannotDisableVersioning          (-1208)
#define JET_errInvalidDatabaseVersion           (-1209)
#define JET_errDatabase200Format                (-1210)
#define JET_errDatabase400Format                (-1211)
#define JET_errDatabase500Format                (-1212)
#define JET_errPageSizeMismatch                 (-1213)
#define JET_errTooManyInstances                 (-1214)
#define JET_errDatabaseSharingViolation         (-1215)
#define JET_errAttachedDatabaseMismatch         (-1216)
#define JET_errDatabaseInvalidPath              (-1217)
#define JET_errDatabaseIdInUse                  (-1218)
#define JET_errForceDetachNotAllowed            (-1219)
#define JET_errCatalogCorrupted                 (-1220)
#define JET_errPartiallyAttachedDB              (-1221)
#define JET_errDatabaseSignInUse                (-1222)

#define JET_wrnTableEmpty                       1301
#define JET_errTableLocked                      (-1302)
#define JET_errTableDuplicate                   (-1303)
#define JET_errTableInUse                       (-1304)
#define JET_errObjectNotFound                   (-1305)
#define JET_errDensityInvalid                   (-1307)
#define JET_errTableNotEmpty                    (-1308)
#define JET_errInvalidTableId                   (-1310)
#define JET_errTooManyOpenTables                (-1311)
#define JET_errIllegalOperation                 (-1312)
#define JET_errTooManyOpenTablesAndCleanupTimedOut (-1313)
#define JET_errObjectDuplicate                  (-1314)
#define JET_errInvalidObject                    (-1316)
#define JET_errCannotDeleteTempTable            (-1317)
#define JET_errCannotDeleteSystemTable          (-1318)
#define JET_errCannotDeleteTemplateTable        (-1319)
#define JET_errExclusiveTableLockRequired       (-1322)
#define JET_errFixedDDL                         (-1323)
#define JET_errFixedInheritedDDL                (-1324)
#define JET_errCannotNestDDL                    (-1325)
#define JET_errDDLNotInheritable                (-1326)
#define JET_wrnTableInUseBySystem               1327
#define JET_errInvalidSettings                  (-1328)
#define JET_errClientRequestToStopJetService    (-1329)
#define JET_errCannotAddFixedVarColumnToDerivedTable (-1330)

#define JET_errIndexCantBuild                   (-1401)
#define JET_errIndexHasPrimary                  (-1402)
#define JET_errIndexDuplicate                   (-1403)
#define JET_errIndexNotFound                    (-1404)
#define JET_errIndexMustStay                    (-1405)
#define JET_errIndexInvalidDef                  (-1406)
#define JET_errInvalidCreateIndex               (-1409)
#define JET_errTooManyOpenIndexes               (-1410)
#define JET_errMultiValuedIndexViolation        (-1411)
#define JET_errIndexBuildCorrupted              (-1412)
#define JET_errPrimaryIndexCorrupted            (-1413)
#define JET_errSecondaryIndexCorrupted          (-1414)
#define JET_wrnCorruptIndexDeleted              1415
#define JET_errInvalidIndexId                   (-1416)

#define JET_errColumnLong                       (-1501)
#define JET_errColumnNoChunk                    (-1502)
#define JET_errColumnDoesNotFit                 (-1503)
#define JET_errNullInvalid                      (-1504)
#define JET_errColumnIndexed                    (-1505)
#define JET_errColumnTooBig                     (-1506)
#define JET_errColumnNotFound                   (-1507)
#define JET_errColumnDuplicate                  (-1508)
#define JET_errMultiValuedColumnMustBeTagged    (-1509)
#define JET_errColumnRedundant                  (-1510)
#define JET_errInvalidColumnType                (-1511)
#define JET_wrnColumnMaxTruncated               1512
#define JET_errTaggedNotNULL                    (-1514)
#define JET_errNoCurrentIndex                   (-1515)
#define JET_errKeyIsMade                        (-1516)
#define JET_errBadColumnId                      (-1517)
#define JET_errBadItagSequence                  (-1518)
#define JET_errColumnInRelationship             (-1519)
#define JET_wrnCopyLongValue                    1520
#define JET_errCannotBeTagged                   (-1521)
#define JET_errDefaultValueTooBig               (-1524)
#define JET_errMultiValuedDuplicate             (-1525)
#define JET_errCorruptionInColumn               (-1526)
#define JET_errMultiValuedDuplicateAfterTruncation (-1528)
#define JET_errDerivedColumnCorruption          (-1529)
#define JET_errInvalidPlaceholderColumn         (-1530)

#define JET_errRecordNotFound                   (-1601)
#define JET_errRecordNoCopy                     (-1602)
#define JET_errNoCurrentRecord                  (-1603)
#define JET_errRecordPrimaryChanged             (-1604)
#define JET_errKeyDuplicate                     (-1605)
#define JET_errAlreadyPrepared                  (-1607)
#define JET_errKeyNotMade                       (-1608)
#define JET_errUpdateNotPrepared                (-1609)
#define JET_wrnDataHasChanged                   1610
#define JET_errDataHasChanged                   (-1611)
#define JET_wrnKeyChanged                       1618
#define JET_errMovedPastRangelimit              (-1619)

#define JET_errTooManySorts                     (-1701)
#define JET_errInvalidOnSort                    (-1702)
#define JET_errTempFileOpenError                (-1803)
#define JET_errTooManyAttachedDatabases         (-1805)
#define JET_errDiskFull                         (-1808)
#define JET_errPermissionDenied                 (-1809)
#define JET_errFileNotFound                     (-1811)
#define JET_errFileInvalidType                  (-1812)
#define JET_wrnFileOpenReadOnly                 1813
#define JET_errAfterInitialization              (-1850)
#define JET_errLogCorrupted                     (-1852)
#define JET_errInvalidOperation                 (-1906)
#define JET_errAccessDenied                     (-1907)
#define JET_wrnIdleFull                         1908
#define JET_errTooManySplits                    (-1909)
#define JET_errSessionSharingViolation          (-1910)
#define JET_errEntryPointNotFound               (-1911)
#define JET_errSessionContextAlreadySet         (-1912)
#define JET_errSessionContextNotSetByThisThread (-1913)
#define JET_errSessionInUse                     (-1914)
#define JET_errRecordFormatConversionFailed     (-1915)
#define JET_errOneDatabasePerSession            (-1916)
#define JET_errRollbackError                    (-1917)

#define JET_wrnDefragAlreadyRunning             2000
#define JET_wrnDefragNotRunning                 2001
#define JET_wrnCallbackNotRegistered            2100
#define JET_errPreviousVersion                  (-32201)
#define JET_errPageBoundary                     (-32202)
#define JET_errKeyBoundary                      (-32203)
#define JET_errBadPageLink                      (-32767)
#define JET_errBadBookmark                      (-32766)
#define JET_errNTSystemCallFailed               (-32765)
#define JET_errBadParentPageLink                (-32764)
#define JET_errSPAvailExtCacheOutOfSync         (-32763)
#define JET_errSPAvailExtCorrupted              (-32762)
#define JET_errSPAvailExtCacheOutOfMemory       (-32761)
#define JET_errSPOwnExtCorrupted                (-32760)
#define JET_errDbTimeCorrupted                  (-32759)
#define JET_errKeyTruncated                     (-32758)

#define JET_errInvalidParameter                 (-1003)
#define JET_errInvalidName                      (-1002)
#define JET_errInvalidGrbit                     (-900)
#define JET_errTermInProgress                   (-1000)
#define JET_errFeatureNotAvailable              (-1001)
#define JET_errInvalidDatabaseId                (-1010)
#define JET_errOutOfDatabaseSpace               (-1100)
#define JET_errLSNotSet                         (-1076)
#define JET_errLSAlreadySet                     (-1077)
#define JET_errInvalidColumn                    (-1507)
#define JET_errNoBackup                         (-500)
#define JET_errBackupInProgress                 (-505)
#define JET_errRestoreInProgress                (-506)
#define JET_errNoBackupDirectory                (-503)
#define JET_errBackupDirectoryNotEmpty          (-504)

#define JET_wrnBufferTruncated                  1006
#define JET_wrnDatabaseAttached                 1007
#define JET_wrnColumnNull                       1004
#define JET_wrnSortOverflow                     1009
#define JET_wrnUniqueKey                        1010
#define JET_wrnSeparateLongValue                406

/* System parameters */
#define JET_paramSystemPath                     0
#define JET_paramTempPath                       1
#define JET_paramLogFilePath                    2
#define JET_paramBaseName                       3
#define JET_paramEventSource                    4
#define JET_paramMaxSessions                    5
#define JET_paramMaxOpenTables                  6
#define JET_paramPreferredMaxOpenTables         7
#define JET_paramCachedClosedTables             125
#define JET_paramMaxCursors                     8
#define JET_paramMaxVerPages                    9
#define JET_paramPreferredVerPages              63
#define JET_paramGlobalMinVerPages              81
#define JET_paramVersionStoreTaskQueueMax       105
#define JET_paramMaxTemporaryTables             10
#define JET_paramLogFileSize                    11
#define JET_paramLogBuffers                     12
#define JET_paramWaitLogFlush                   13
#define JET_paramLogCheckpointPeriod            14
#define JET_paramLogWaitingUserMax              15
#define JET_paramCommitDefault                  16
#define JET_paramCircularLog                    17
#define JET_paramDbExtensionSize                18
#define JET_paramPageTempDBMin                  19
#define JET_paramPageFragment                   20
#define JET_paramBatchIOBufferMax               22
#define JET_paramCacheSize                      41
#define JET_paramCacheSizeMin                   60
#define JET_paramCacheSizeMax                   23
#define JET_paramCheckpointDepthMax             24
#define JET_paramLRUKCorrInterval               25
#define JET_paramLRUKHistoryMax                 26
#define JET_paramLRUKPolicy                     27
#define JET_paramLRUKTimeout                    28
#define JET_paramLRUKTrxMax                     29
#define JET_paramOutstandingIOMax               30
#define JET_paramStartFlushThreshold            31
#define JET_paramStopFlushThreshold             32
#define JET_paramRecovery                       34
#define JET_paramEnableOnlineDefrag             35
#define JET_paramCheckFormatWhenOpenFail        44
#define JET_paramEnableTempTableVersioning      46
#define JET_paramIgnoreLogVersion               47
#define JET_paramDeleteOldLogs                  48
#define JET_paramEventSourceKey                 49
#define JET_paramNoInformationEvent             50
#define JET_paramEventLoggingLevel              51
#define JET_paramDeleteOutOfRangeLogs           52
#define JET_paramAccessDeniedRetryPeriod        53
#define JET_paramEnableIndexChecking            45
#define JET_paramEnableIndexCleanup             54
#define JET_paramDatabasePageSize               64
#define JET_paramDisableCallbacks               65
#define JET_paramLogFileCreateAsynch            69
#define JET_paramErrorToString                  70
#define JET_paramZeroDatabaseDuringBackup       71
#define JET_paramUnicodeIndexDefault            72
#define JET_paramRuntimeCallback                73
#define JET_paramCleanupMismatchedLogFiles      77
#define JET_paramRecordUpgradeDirtyLevel        78
#define JET_paramOSSnapshotTimeout              82
#define JET_paramExceptionAction                98
#define JET_paramEventLogCache                  99
#define JET_paramCreatePathIfNotExist           100
#define JET_paramPageHintCacheSize              101
#define JET_paramOneDatabasePerSession          102
#define JET_paramMaxInstances                   104
#define JET_paramDisablePerfmon                 107
#define JET_paramIndexTuplesLengthMin           110
#define JET_paramIndexTuplesLengthMax           111
#define JET_paramIndexTuplesToIndexMax          112
#define JET_paramAlternateDatabaseRecoveryPath  113
#define JET_paramIndexTupleIncrement            132
#define JET_paramIndexTupleStart                133
#define JET_paramKeyMost                        134
#define JET_paramLegacyFileNames                136
#define JET_paramWaypointLatency                153
#define JET_paramDefragmentSequentialBTrees     160
#define JET_paramDefragmentSequentialBTreesDensityCheckFrequency 161
#define JET_paramIOThrottlingTimeQuanta         162
#define JET_paramLVChunkSizeMost                163
#define JET_paramMaxCoalesceReadSize            164
#define JET_paramMaxCoalesceWriteSize           165
#define JET_paramMaxCoalesceReadGapSize         166
#define JET_paramMaxCoalesceWriteGapSize        167
#define JET_paramEnableDbScanInRecovery         169
#define JET_paramDbScanThrottle                 170
#define JET_paramDbScanIntervalMinSec           171
#define JET_paramDbScanIntervalMaxSec           172
#define JET_paramCachePriority                  177
#define JET_paramMaxTransactionSize             178
#define JET_paramPrereadIOMax                   179
#define JET_paramEnableDBScanSerialization      180
#define JET_paramHungIOThreshold                181
#define JET_paramHungIOActions                  182
#define JET_paramMinDataForXpress               183
#define JET_paramProcessFriendlyName            186
#define JET_paramDurableCommitCallback          187
#define JET_paramEnableShrinkDatabase           184

/* Column types */
#define JET_coltypNil                           0
#define JET_coltypBit                           1
#define JET_coltypUnsignedByte                  2
#define JET_coltypShort                         3
#define JET_coltypLong                          4
#define JET_coltypCurrency                      5
#define JET_coltypIEEESingle                    6
#define JET_coltypIEEEDouble                    7
#define JET_coltypDateTime                      8
#define JET_coltypBinary                        9
#define JET_coltypText                          10
#define JET_coltypLongBinary                    11
#define JET_coltypLongText                      12
#define JET_coltypSLV                           13
#define JET_coltypUnsignedLong                  14
#define JET_coltypLongLong                      15
#define JET_coltypGUID                          16
#define JET_coltypUnsignedShort                 17
#define JET_coltypMax                           18

/* Common flags (grbit) */
#define JET_bitDbReadOnly                       0x00000001
#define JET_bitDbExclusive                      0x00000002
#define JET_bitDbDeleteCorruptIndexes           0x00000010
#define JET_bitDbUpgrade                        0x00000200
#define JET_bitDbOverwriteExisting              0x00000200
#define JET_bitDbRecoveryOff                    0x00000008

#define JET_bitTableDenyWrite                   0x00000001
#define JET_bitTableDenyRead                    0x00000002
#define JET_bitTableReadOnly                    0x00000004
#define JET_bitTableUpdatable                   0x00000008
#define JET_bitTablePermitDDL                   0x00000010
#define JET_bitTableNoCache                     0x00000020
#define JET_bitTablePreread                     0x00000040
#define JET_bitTableSequential                  0x00008000

#define JET_bitColumnFixed                      0x00000001
#define JET_bitColumnTagged                     0x00000002
#define JET_bitColumnNotNULL                    0x00000004
#define JET_bitColumnVersion                    0x00000008
#define JET_bitColumnAutoincrement              0x00000010
#define JET_bitColumnUpdatable                  0x00000020
#define JET_bitColumnTTKey                      0x00000040
#define JET_bitColumnTTDescending               0x00000080
#define JET_bitColumnMultiValued                0x00000400
#define JET_bitColumnEscrowUpdate               0x00000800
#define JET_bitColumnUnversioned                0x00001000
#define JET_bitColumnMaybeNull                  0x00002000
#define JET_bitColumnFinalize                   0x00004000
#define JET_bitColumnUserDefinedDefault         0x00008000
#define JET_bitColumnDeleteOnZero               0x00020000

#define JET_bitIndexUnique                      0x00000001
#define JET_bitIndexPrimary                     0x00000002
#define JET_bitIndexDisallowNull                0x00000004
#define JET_bitIndexIgnoreNull                  0x00000008
#define JET_bitIndexIgnoreAnyNull               0x00000020
#define JET_bitIndexIgnoreFirstNull             0x00000040
#define JET_bitIndexLazyFlush                   0x00000080
#define JET_bitIndexEmpty                       0x00000100
#define JET_bitIndexUnversioned                 0x00000200
#define JET_bitIndexSortNullsHigh               0x00000400
#define JET_bitIndexUnicode                     0x00000800
#define JET_bitIndexTuples                      0x00001000
#define JET_bitIndexTupleLimits                 0x00002000
#define JET_bitIndexCrossProduct                0x00004000
#define JET_bitIndexKeyMost                     0x00008000
#define JET_bitIndexDisallowTruncation          0x00010000

/* PrepareUpdate modes */
#define JET_prepInsert                          0
#define JET_prepReplace                         2
#define JET_prepCancel                          3
#define JET_prepReplaceNoLock                   4
#define JET_prepInsertCopy                      5
#define JET_prepInsertCopyDeleteOriginal        7

/* Move constants */
#define JET_MoveFirst                           ((long)0x80000000)
#define JET_MovePrevious                        ((long)-1)
#define JET_MoveNext                            ((long)1)
#define JET_MoveLast                            ((long)0x7fffffff)

/* MakeKey / Seek / IndexRange flags */
#define JET_bitNewKey                           0x00000001
#define JET_bitStrLimit                         0x00000002
#define JET_bitSubStrLimit                      0x00000004
#define JET_bitNormalizedKey                    0x00000008
#define JET_bitKeyDataZeroLength                0x00000010
#define JET_bitFullColumnStartLimit             0x00000100
#define JET_bitFullColumnEndLimit               0x00000200
#define JET_bitPartialColumnStartLimit          0x00000400
#define JET_bitPartialColumnEndLimit            0x00000800

#define JET_bitSeekEQ                           0x00000001
#define JET_bitSeekLT                           0x00000002
#define JET_bitSeekLE                           0x00000004
#define JET_bitSeekGE                           0x00000008
#define JET_bitSeekGT                           0x00000010
#define JET_bitSetIndexRange                    0x00000020

#define JET_bitRangeInclusive                   0x00000001
#define JET_bitRangeUpperLimit                  0x00000002
#define JET_bitRangeInstantDuration             0x00000004
#define JET_bitRangeRemove                      0x00000008

/* SetColumn / RetrieveColumn flags */
#define JET_bitSetAppendLV                      0x00000001
#define JET_bitSetOverwriteLV                   0x00000004
#define JET_bitSetSizeLV                        0x00000008
#define JET_bitSetZeroLength                    0x00000020
#define JET_bitSetSeparateLV                    0x00000040
#define JET_bitSetUniqueMultiValues             0x00000080
#define JET_bitSetUniqueNormalizedMultiValues   0x00000100
#define JET_bitSetRevertToDefaultValue          0x00000200

#define JET_bitRetrieveCopy                     0x00000001
#define JET_bitRetrieveFromIndex                0x00000002
#define JET_bitRetrieveFromPrimaryBookmark      0x00000004
#define JET_bitRetrieveTag                      0x00000008
#define JET_bitRetrieveNull                     0x00000010
#define JET_bitRetrieveIgnoreDefault            0x00000020
#define JET_bitRetrieveLongId                   0x00000040

/* Transaction flags */
#define JET_bitTransactionReadOnly              0x00000001
#define JET_bitCommitLazyFlush                  0x00000001
#define JET_bitWaitLastLevel0Commit             0x00000002
#define JET_bitWaitAllLevel0Commit              0x00000008
#define JET_bitRollbackAll                      0x00000001

/* Term flags */
#define JET_bitTermComplete                     0x00000001
#define JET_bitTermAbrupt                       0x00000002
#define JET_bitTermStopBackup                   0x00000004
#define JET_bitTermDirty                        0x00000008

/* Info level constants */
#define JET_ColInfo                             0
#define JET_ColInfoList                         1
#define JET_ColInfoBase                         4
#define JET_ColInfoListCompact                  5
#define JET_ColInfoByColid                      6
#define JET_ColInfoListSortColumnid             7

#define JET_IdxInfo                             0
#define JET_IdxInfoList                         1
#define JET_IdxInfoSysTabCursor                 2
#define JET_IdxInfoOLC                          3
#define JET_IdxInfoResetOLC                     4
#define JET_IdxInfoSpaceAlloc                   5
#define JET_IdxInfoLCID                         6
#define JET_IdxInfoLangid                       6
#define JET_IdxInfoCount                        7
#define JET_IdxInfoVarSegMac                    8
#define JET_IdxInfoIndexId                      9
#define JET_IdxInfoKeyMost                      10

#define JET_TblInfo                             0
#define JET_TblInfoName                         1
#define JET_TblInfoDbid                         2
#define JET_TblInfoMostMany                     3
#define JET_TblInfoRvt                          4
#define JET_TblInfoOLC                          5
#define JET_TblInfoResetOLC                     6
#define JET_TblInfoSpaceUsage                   7
#define JET_TblInfoDumpTable                    8
#define JET_TblInfoSpaceAlloc                   9
#define JET_TblInfoSpaceOwned                   10
#define JET_TblInfoSpaceAvailable               11
#define JET_TblInfoTemplateTableName            12

#define JET_DbInfoFilename                      0
#define JET_DbInfoConnect                       1
#define JET_DbInfoCountry                       2
#define JET_DbInfoLCID                          3
#define JET_DbInfoLangid                        3
#define JET_DbInfoCp                            4
#define JET_DbInfoCollate                       5
#define JET_DbInfoOptions                       6
#define JET_DbInfoTransactions                  7
#define JET_DbInfoVersion                       8
#define JET_DbInfoIsam                          9
#define JET_DbInfoFilesize                      10
#define JET_DbInfoSpaceOwned                    11
#define JET_DbInfoSpaceAvailable                12
#define JET_DbInfoUpgrade                       13
#define JET_DbInfoMisc                          14
#define JET_DbInfoDBInUse                       15
#define JET_DbInfoPageSize                      17

#define JET_ObjInfo                             0
#define JET_ObjInfoListNoStats                  1
#define JET_ObjInfoList                         2
#define JET_ObjInfoSysTabCursor                 3
#define JET_ObjInfoListACM                      4
#define JET_ObjInfoNoStats                      5
#define JET_ObjInfoSysTabReadOnly               6
#define JET_ObjInfoRulesLoaded                  7
#define JET_ObjInfoMax                          8

#define JET_objtypNil                           0
#define JET_objtypTable                         1

#define JET_ErrorInfoSpecificErr                0x00000001

/* Structs */
typedef struct tagJET_INSTANCE_INFO_A
{
    JET_INSTANCE   hInstanceId;
    char          *szInstanceName;
    JET_API_PTR    cDatabases;
    char         **szDatabaseFileName;
    char         **szDatabaseDisplayName;
    char         **szDatabaseSLVFileName;
} JET_INSTANCE_INFO_A;

typedef struct tagJET_INSTANCE_INFO_W
{
    JET_INSTANCE   hInstanceId;
    WCHAR         *szInstanceName;
    JET_API_PTR    cDatabases;
    WCHAR        **szDatabaseFileName;
    WCHAR        **szDatabaseDisplayName;
    WCHAR        **szDatabaseSLVFileName;
} JET_INSTANCE_INFO_W;

typedef struct tagJET_COLUMNDEF
{
    unsigned long cbStruct;
    JET_COLUMNID  columnid;
    JET_COLTYP    coltyp;
    unsigned short wCountry;
    unsigned short langid;
    unsigned short cp;
    unsigned short wCollate;
    unsigned long cbMax;
    JET_GRBIT     grbit;
} JET_COLUMNDEF;

typedef struct tagJET_COLUMNBASE_A
{
    unsigned long cbStruct;
    JET_COLUMNID  columnid;
    JET_COLTYP    coltyp;
    unsigned short wCountry;
    unsigned short langid;
    unsigned short cp;
    unsigned short wFiller;
    unsigned long cbMax;
    JET_GRBIT     grbit;
    char          szBaseTableName[256];
    char          szBaseColumnName[256];
} JET_COLUMNBASE_A;

typedef struct tagJET_COLUMNBASE_W
{
    unsigned long cbStruct;
    JET_COLUMNID  columnid;
    JET_COLTYP    coltyp;
    unsigned short wCountry;
    unsigned short langid;
    unsigned short cp;
    unsigned short wFiller;
    unsigned long cbMax;
    JET_GRBIT     grbit;
    WCHAR         szBaseTableName[256];
    WCHAR         szBaseColumnName[256];
} JET_COLUMNBASE_W;

typedef struct tagJET_COLUMNCREATE_A
{
    unsigned long cbStruct;
    char         *szColumnName;
    JET_COLTYP    coltyp;
    unsigned long cbMax;
    JET_GRBIT     grbit;
    void         *pvDefault;
    unsigned long cbDefault;
    unsigned long cp;
    JET_COLUMNID  columnid;
    JET_ERR       err;
} JET_COLUMNCREATE_A;

typedef struct tagJET_COLUMNCREATE_W
{
    unsigned long cbStruct;
    WCHAR        *szColumnName;
    JET_COLTYP    coltyp;
    unsigned long cbMax;
    JET_GRBIT     grbit;
    void         *pvDefault;
    unsigned long cbDefault;
    unsigned long cp;
    JET_COLUMNID  columnid;
    JET_ERR       err;
} JET_COLUMNCREATE_W;

typedef struct tagJET_UNICODEINDEX
{
    unsigned long lcid;
    unsigned long dwMapFlags;
} JET_UNICODEINDEX;

typedef struct tagJET_INDEXCREATE_A
{
    unsigned long cbStruct;
    char         *szIndexName;
    char         *szKey;
    unsigned long cbKey;
    JET_GRBIT     grbit;
    unsigned long ulDensity;
    union
    {
        unsigned long     lcid;
        JET_UNICODEINDEX *pidxunicode;
    };
    union
    {
        unsigned long cbVarSegMac;
        void         *ptuplelimits;
    };
    void         *rgconditionalcolumn;
    unsigned long cConditionalColumn;
    JET_ERR       err;
    unsigned long cbKeyMost;
} JET_INDEXCREATE_A;

typedef struct tagJET_INDEXCREATE_W
{
    unsigned long cbStruct;
    WCHAR        *szIndexName;
    WCHAR        *szKey;
    unsigned long cbKey;
    JET_GRBIT     grbit;
    unsigned long ulDensity;
    union
    {
        unsigned long     lcid;
        JET_UNICODEINDEX *pidxunicode;
    };
    union
    {
        unsigned long cbVarSegMac;
        void         *ptuplelimits;
    };
    void         *rgconditionalcolumn;
    unsigned long cConditionalColumn;
    JET_ERR       err;
    unsigned long cbKeyMost;
} JET_INDEXCREATE_W;

typedef struct tagJET_TABLECREATE_A
{
    unsigned long       cbStruct;
    char               *szTableName;
    char               *szTemplateTableName;
    unsigned long       ulPages;
    unsigned long       ulDensity;
    JET_COLUMNCREATE_A *rgcolumncreate;
    unsigned long       cColumns;
    JET_INDEXCREATE_A  *rgindexcreate;
    unsigned long       cIndexes;
    JET_GRBIT           grbit;
    JET_TABLEID         tableid;
    unsigned long       cCreated;
} JET_TABLECREATE_A;

typedef struct tagJET_TABLECREATE_W
{
    unsigned long       cbStruct;
    WCHAR              *szTableName;
    WCHAR              *szTemplateTableName;
    unsigned long       ulPages;
    unsigned long       ulDensity;
    JET_COLUMNCREATE_W *rgcolumncreate;
    unsigned long       cColumns;
    JET_INDEXCREATE_W  *rgindexcreate;
    unsigned long       cIndexes;
    JET_GRBIT           grbit;
    JET_TABLEID         tableid;
    unsigned long       cCreated;
} JET_TABLECREATE_W;

typedef struct tagJET_TABLECREATE2_A
{
    unsigned long       cbStruct;
    char               *szTableName;
    char               *szTemplateTableName;
    unsigned long       ulPages;
    unsigned long       ulDensity;
    JET_COLUMNCREATE_A *rgcolumncreate;
    unsigned long       cColumns;
    JET_INDEXCREATE_A  *rgindexcreate;
    unsigned long       cIndexes;
    char               *szCallback;
    JET_CBTYP           cbtyp;
    JET_GRBIT           grbit;
    JET_TABLEID         tableid;
    unsigned long       cCreated;
} JET_TABLECREATE2_A;

typedef struct tagJET_TABLECREATE2_W
{
    unsigned long       cbStruct;
    WCHAR              *szTableName;
    WCHAR              *szTemplateTableName;
    unsigned long       ulPages;
    unsigned long       ulDensity;
    JET_COLUMNCREATE_W *rgcolumncreate;
    unsigned long       cColumns;
    JET_INDEXCREATE_W  *rgindexcreate;
    unsigned long       cIndexes;
    WCHAR              *szCallback;
    JET_CBTYP           cbtyp;
    JET_GRBIT           grbit;
    JET_TABLEID         tableid;
    unsigned long       cCreated;
} JET_TABLECREATE2_W;

typedef struct tagJET_SETINFO
{
    unsigned long cbStruct;
    unsigned long ibLongValue;
    unsigned long itagSequence;
} JET_SETINFO;

typedef struct tagJET_RETINFO
{
    unsigned long cbStruct;
    unsigned long ibLongValue;
    unsigned long itagSequence;
    JET_COLUMNID  columnidNextTagged;
} JET_RETINFO;

typedef struct tagJET_SETCOLUMN
{
    JET_COLUMNID  columnid;
    const void   *pvData;
    unsigned long cbData;
    JET_GRBIT     grbit;
    unsigned long ibLongValue;
    unsigned long itagSequence;
    JET_ERR       err;
} JET_SETCOLUMN;

typedef struct tagJET_RETRIEVECOLUMN
{
    JET_COLUMNID  columnid;
    void         *pvData;
    unsigned long cbData;
    unsigned long cbActual;
    JET_GRBIT     grbit;
    unsigned long ibLongValue;
    unsigned long itagSequence;
    JET_COLUMNID  columnidNextTagged;
    JET_ERR       err;
} JET_RETRIEVECOLUMN;

typedef struct tagJET_ENUMCOLUMNID
{
    JET_COLUMNID  columnid;
    unsigned long ctagSequence;
    unsigned long *rgtagSequence;
} JET_ENUMCOLUMNID;

typedef struct tagJET_ENUMCOLUMNVALUE
{
    unsigned long itagSequence;
    JET_ERR       err;
    unsigned long cbData;
    void         *pvData;
} JET_ENUMCOLUMNVALUE;

typedef struct tagJET_ENUMCOLUMN
{
    JET_COLUMNID columnid;
    JET_ERR      err;
    union
    {
        struct
        {
            unsigned long        cEnumColumnValue;
            JET_ENUMCOLUMNVALUE *rgEnumColumnValue;
        };
        struct
        {
            unsigned long cbData;
            void         *pvData;
        };
    };
} JET_ENUMCOLUMN;

typedef struct tagJET_RECPOS
{
    unsigned long cbStruct;
    unsigned long centriesLT;
    unsigned long centriesInRange;
    unsigned long centriesTotal;
} JET_RECPOS;

typedef struct tagJET_OBJECTINFO
{
    unsigned long cbStruct;
    JET_OBJTYP    objtyp;
    double        dtCreate;
    double        dtUpdate;
    JET_GRBIT     grbit;
    unsigned long flags;
    unsigned long cRecord;
    unsigned long cPage;
} JET_OBJECTINFO;

typedef struct tagJET_OBJECTLIST
{
    unsigned long cbStruct;
    JET_TABLEID   tableid;
    unsigned long cRecord;
    JET_COLUMNID  columnidcontainername;
    JET_COLUMNID  columnidobjectname;
    JET_COLUMNID  columnidobjtyp;
    JET_COLUMNID  columniddtCreate;
    JET_COLUMNID  columniddtUpdate;
    JET_COLUMNID  columnidgrbit;
    JET_COLUMNID  columnidflags;
    JET_COLUMNID  columnidcRecord;
    JET_COLUMNID  columnidcPage;
} JET_OBJECTLIST;

typedef struct tagJET_COLUMNLIST
{
    unsigned long cbStruct;
    JET_TABLEID   tableid;
    unsigned long cRecord;
    JET_COLUMNID  columnidPresentationOrder;
    JET_COLUMNID  columnidcolumnname;
    JET_COLUMNID  columnidcolumnid;
    JET_COLUMNID  columnidcoltyp;
    JET_COLUMNID  columnidCountry;
    JET_COLUMNID  columnidLangid;
    JET_COLUMNID  columnidCp;
    JET_COLUMNID  columnidCollate;
    JET_COLUMNID  columnidcbMax;
    JET_COLUMNID  columnidgrbit;
    JET_COLUMNID  columnidDefault;
    JET_COLUMNID  columnidBaseTableName;
    JET_COLUMNID  columnidBaseColumnName;
    JET_COLUMNID  columnidDefinitionName;
} JET_COLUMNLIST;

typedef struct tagJET_INDEXLIST
{
    unsigned long cbStruct;
    JET_TABLEID   tableid;
    unsigned long cRecord;
    JET_COLUMNID  columnidindexname;
    JET_COLUMNID  columnidgrbitIndex;
    JET_COLUMNID  columnidcKey;
    JET_COLUMNID  columnidcEntry;
    JET_COLUMNID  columnidcPage;
    JET_COLUMNID  columnidcColumn;
    JET_COLUMNID  columnidiColumn;
    JET_COLUMNID  columnidcolumnid;
    JET_COLUMNID  columnidcoltyp;
    JET_COLUMNID  columnidCountry;
    JET_COLUMNID  columnidLangid;
    JET_COLUMNID  columnidCp;
    JET_COLUMNID  columnidCollate;
    JET_COLUMNID  columnidgrbitColumn;
    JET_COLUMNID  columnidcolumnname;
    JET_COLUMNID  columnidLCMapFlags;
} JET_INDEXLIST;

typedef struct tagJET_OPENTEMPORARYTABLE
{
    unsigned long     cbStruct;
    const JET_COLUMNDEF *prgcolumndef;
    unsigned long     ccolumn;
    JET_UNICODEINDEX *pidxunicode;
    JET_GRBIT         grbit;
    JET_COLUMNID     *prgcolumnid;
    unsigned long     cbKeyMost;
    unsigned long     cbVarSegMac;
    JET_TABLEID       tableid;
} JET_OPENTEMPORARYTABLE;

typedef struct tagJET_RECSIZE
{
    unsigned __int64 cbData;
    unsigned __int64 cbLongValueData;
    unsigned __int64 cbOverhead;
    unsigned __int64 cbLongValueOverhead;
    unsigned __int64 cNonTaggedColumns;
    unsigned __int64 cTaggedColumns;
    unsigned __int64 cLongValues;
    unsigned __int64 cMultiValues;
} JET_RECSIZE;

typedef struct tagJET_RECSIZE2
{
    unsigned __int64 cbData;
    unsigned __int64 cbLongValueData;
    unsigned __int64 cbOverhead;
    unsigned __int64 cbLongValueOverhead;
    unsigned __int64 cNonTaggedColumns;
    unsigned __int64 cTaggedColumns;
    unsigned __int64 cLongValues;
    unsigned __int64 cMultiValues;
    unsigned __int64 cbDataCompressed;
    unsigned __int64 cbLongValueDataCompressed;
    unsigned __int64 cCompressedColumns;
} JET_RECSIZE2;

typedef struct tagJET_THREADSTATS
{
    unsigned long cbStruct;
    unsigned long cPageReferenced;
    unsigned long cPageRead;
    unsigned long cPagePreread;
    unsigned long cPageDirtied;
    unsigned long cPageRedirtied;
    unsigned long cLogRecord;
    unsigned long cbLogRecord;
} JET_THREADSTATS;

typedef struct tagJET_INDEXRANGE
{
    unsigned long cbStruct;
    JET_TABLEID   tableid;
    JET_GRBIT     grbit;
} JET_INDEXRANGE;

typedef struct tagJET_RECORDLIST
{
    unsigned long cbStruct;
    JET_TABLEID   tableid;
    unsigned long cRecord;
    JET_COLUMNID  columnidBookmark;
} JET_RECORDLIST;

typedef enum _JET_ERRCAT
{
    JET_errcatUnknown      = 0,
    JET_errcatError        = 1,
    JET_errcatOperation    = 2,
    JET_errcatFatal        = 3,
    JET_errcatIO           = 4,
    JET_errcatResource     = 5,
    JET_errcatMemory       = 6,
    JET_errcatQuota        = 7,
    JET_errcatDisk         = 8,
    JET_errcatData         = 9,
    JET_errcatCorruption   = 10,
    JET_errcatInconsistent = 11,
    JET_errcatFragmentation = 12,
    JET_errcatApi          = 13,
    JET_errcatUsage        = 14,
    JET_errcatState        = 15,
    JET_errcatObsolete     = 16,
    JET_errcatMax          = 17
} JET_ERRCAT;

typedef struct tagJET_ERRINFOBASIC_W
{
    unsigned long cbStruct;
    JET_ERR       errValue;
    JET_ERRCAT    errcatMostSpecific;
    unsigned char rgCategoricalHierarchy[8];
    unsigned long lSourceLine;
    WCHAR         rgszSourceFile[64];
} JET_ERRINFOBASIC_W;

typedef struct tagJET_SETSYSPARAM_A
{
    unsigned long paramid;
    JET_API_PTR   lParam;
    const char   *sz;
    JET_ERR       err;
} JET_SETSYSPARAM_A;

typedef struct tagJET_SETSYSPARAM_W
{
    unsigned long paramid;
    JET_API_PTR   lParam;
    const WCHAR  *sz;
    JET_ERR       err;
} JET_SETSYSPARAM_W;

typedef struct tagJET_SETDBPARAM
{
    unsigned long dbparamid;
    void         *pvParam;
    unsigned long cbParam;
} JET_SETDBPARAM;

#ifdef __cplusplus
}
#endif

#endif /* _ESENT_H_ */
