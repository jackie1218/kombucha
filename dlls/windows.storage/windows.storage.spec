2 stdcall SHChangeNotifyRegister(long long long long long ptr)
4 stdcall SHChangeNotifyDeregister(long)
5 stdcall CreateStorageItemFromPath_FullTrustCaller(wstr long ptr ptr) shell32.CreateStorageItemFromPath_FullTrustCaller
6 stdcall CreateStorageItemFromPath_FullTrustCaller_ForPackage(wstr long wstr ptr ptr) shell32.CreateStorageItemFromPath_FullTrustCaller_ForPackage
7 stdcall GatherProviderSettings(ptr ptr ptr ptr ptr ptr ptr)
8 stdcall GetUserChoiceForUrl(ptr ptr ptr)
9 stdcall PathContainedByManifestedKnownFolder_FullTrustCaller_ForPackage(ptr ptr ptr ptr)
10 stdcall RegisterChangeNotifications(ptr ptr)
11 stdcall UnregisterChangeNotifications(ptr)
27 stdcall ILSaveToStream(ptr ptr)
28 stdcall SHILCreateFromPath(ptr ptr ptr)
42 stdcall IsLFNDriveW(wstr)
68 stdcall SHGetSetSettings(ptr long long)
74 stdcall SHCreateStdEnumFmtEtc(long ptr ptr)
75 stdcall PathYetAnotherMakeUniqueName(ptr wstr wstr wstr)
77 stub @
90 stdcall SHFindFiles(ptr ptr)
95 stub @
100 stdcall SHRestricted(long)
147 stdcall SHCLSIDFromString(ptr ptr)
172 stub @
243 stub @
244 stub @
245 stdcall SHTestTokenMembership(long long) shell32.SHTestTokenMembership
264 stub @
644 stdcall SHChangeNotification_Lock(long long ptr ptr)
645 stdcall SHChangeNotification_Unlock(long)
660 stub @
680 stdcall IsUserAnAdmin()
740 stub @
750 stub @
761 stub @
764 stub @
765 stub @
781 stub @
788 stub @
789 stub @
791 stub @
814 stub @
815 stub @
816 stub @
817 stub @
818 stub @
819 stub @
823 stub @
824 stub @
825 stub @
830 stub @
844 stub @
845 stub @
846 stdcall ILLoadFromStreamEx(ptr ptr) shell32.ILLoadFromStreamEx
847 stub @
849 stub @
850 stub @
851 stub @
862 stub @
866 stub @
873 stub @
880 stub @
887 stub @
897 stub @
898 stub @
910 stub @
911 stub @
913 stub @
914 stub @
915 stub @
916 stub @
923 stub @
925 stdcall CreateStorageItemFromShellItem_FullTrustCaller_ForPackage(ptr long wstr ptr ptr) shell32.CreateStorageItemFromShellItem_FullTrustCaller_ForPackage
928 stub @
938 stdcall GetCachedFileUpdateInformation(ptr ptr ptr)
942 stdcall CreateStorageItemFromShellItem(ptr ptr ptr ptr)
943 stdcall CreateExtrinsicPropertyStore(ptr ptr)
945 stdcall GetInfoForFileInUse(ptr ptr)
946 stdcall SHChangeNotifySuspendResume(long ptr long long) shell32.SHChangeNotifySuspendResume
947 stdcall CreateStorageProviderPropertyStore(ptr ptr)
1001 stub @
1002 stub @
1003 stub @
2000 stub @
2001 stub @
2002 stub @
2003 stub @
2004 stub @
2005 stub @
2006 stub @
2007 stub @
2008 stub @
2009 stub @

@ stdcall ApplyProviderSettings(ptr ptr ptr ptr ptr)
@ stdcall AssocCreateForClasses(ptr long ptr ptr) shell32.AssocCreateForClasses
@ stdcall AssocGetDetailsOfPropKey(ptr ptr ptr ptr ptr) shell32.AssocGetDetailsOfPropKey
@ stdcall AssocShouldProcessUseAppToAppLaunching(ptr ptr)
@ stdcall BrokerAppSiloShellItemsForApplicationUserModelId(ptr ptr)
@ stdcall BrokerAppSiloShellItemsForPackageFamilyName(ptr ptr)
@ stdcall CCachedShellItem_CreateInstance(ptr ptr ptr ptr ptr ptr)
@ stdcall CCollectionFactory_CreateInstance(ptr ptr ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall CDesktopFolder_CreateInstanceWithBindContext(ptr ptr ptr ptr)
@ stdcall CFSFolder_AdjustForSlowColumn(ptr ptr ptr)
@ stdcall CFSFolder_CreateFolder(ptr ptr ptr ptr ptr ptr)
@ stdcall CFSFolder_IsCommonItem(ptr)
@ stdcall CFileOperationRecorder_CreateInstance(ptr ptr ptr ptr)
@ stdcall CFreeThreadedItemContainer_CreateInstance(ptr ptr ptr)
@ stdcall CMruLongList_CreateInstance(ptr ptr ptr)
@ stdcall CPrivateProfileCache_Save()
@ stdcall CRegFolder_CreateAndInit(ptr ptr ptr ptr)
@ stdcall CRegFolder_CreateInstance(ptr ptr ptr)
@ stdcall CShellItemArrayAsCollection_CreateInstance(ptr ptr ptr)
@ stdcall CShellItemArrayAsVirtualizedObjectArray_CreateInstance(ptr ptr ptr)
@ stdcall CShellItemArrayWithCommonParent_CreateInstance(ptr ptr ptr)
@ stdcall CShellItemArray_CreateInstance(ptr ptr ptr)
@ stdcall CShellItem_CreateInstance(ptr ptr ptr)
@ stdcall CStorageItem_GetValidatedStorageItemObject(ptr long ptr ptr) shell32.CStorageItem_GetValidatedStorageItemObject
@ stdcall CTaskAddDoc_Create(ptr ptr ptr)
@ stdcall CViewSettings_CreateInstance(ptr ptr ptr ptr ptr)
@ stdcall CheckSmartScreenWithAltFile(ptr ptr ptr ptr ptr ptr)
@ stdcall CopyDefaultLibrariesFromGroupPolicy(ptr)
@ stdcall CreateItemArrayFromItemStore(ptr ptr ptr ptr ptr ptr)
@ stdcall CreateItemArrayFromObjectArray(ptr ptr ptr ptr)
@ stdcall CreateLocalizationDesktopIni(ptr ptr)
@ stdcall CreateSortColumnArray(ptr ptr ptr ptr ptr)
@ stdcall CreateStorageItemFromPath_PartialTrustCaller(wstr long ptr ptr) shell32.CreateStorageItemFromPath_PartialTrustCaller
@ stdcall CreateVolatilePropertyStore(ptr ptr)
@ stdcall CustomStatePropertyDescription_CreateWithItemPropertyStore(ptr ptr ptr ptr)
@ stdcall CustomStatePropertyDescription_CreateWithStateIdentifier(ptr ptr ptr ptr)
@ stdcall DataAccessCaches_InvalidateForLibrary(ptr)
@ stdcall DeserializeTextToLink(ptr ptr ptr)
@ stdcall DetermineFolderDestinationParentAppID(ptr ptr ptr ptr ptr)
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetActivationFactory(ptr ptr)
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllMain(long long ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
@ stdcall DragQueryFileW(long long ptr long)
@ stdcall EnumShellItemsFromEnumFullIdList(ptr ptr)
@ stdcall GetCommandProviderForFolderType(ptr ptr)
@ stdcall GetFileUndoText(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall GetFindDataForPath(ptr ptr ptr)
@ stdcall GetFindDataFromFileInformationByHandle(ptr ptr ptr)
@ stdcall GetRegDataDrivenCommand(ptr ptr ptr ptr ptr)
@ stdcall GetRegDataDrivenCommandWithAssociation(ptr ptr ptr ptr ptr ptr)
@ stdcall GetSelectionStateFromItemArray(ptr)
@ stdcall GetSystemPersistedStorageItemList(ptr ptr) shell32.GetSystemPersistedStorageItemList
@ stdcall GetSystemPersistedStorageItemListForUser(ptr ptr ptr)
@ stdcall GetThreadFlags(ptr ptr)
@ stdcall Global_WindowsStorage_MaxIcons()
@ stdcall Global_WindowsStorage_Untyped_FileClassSRWLock()
@ stdcall Global_WindowsStorage_Untyped_MountPoint()
@ stdcall Global_WindowsStorage_Untyped_pFileClassCacheTable()
@ stdcall Global_WindowsStorage_Untyped_pFileHanderMap()
@ stdcall Global_WindowsStorage_Untyped_rgshil()
@ stdcall Global_WindowsStorage_afNotRedirected()
@ stdcall Global_WindowsStorage_ccIcon()
@ stdcall Global_WindowsStorage_csIconCache()
@ stdcall Global_WindowsStorage_csSCN()
@ stdcall Global_WindowsStorage_dwThreadBindCtx()
@ stdcall Global_WindowsStorage_dwThreadInitializing()
@ stdcall Global_WindowsStorage_esServerMode()
@ stdcall Global_WindowsStorage_fEndInitialized()
@ stdcall Global_WindowsStorage_fIconCacheHasBeenSuccessfullyCreated()
@ stdcall Global_WindowsStorage_fIconCacheIsValid()
@ stdcall Global_WindowsStorage_fNeedsInitBroadcast()
@ stdcall Global_WindowsStorage_hwndSCN()
@ stdcall Global_WindowsStorage_iLastSysIcon()
@ stdcall Global_WindowsStorage_iLastSystemColorDepth()
@ stdcall Global_WindowsStorage_iUseLinkPrefix()
@ stdcall Global_WindowsStorage_lProcessClassCount()
@ stdcall Global_WindowsStorage_lrFlags()
@ stdcall Global_WindowsStorage_nImageManagerVersion()
@ stdcall Global_WindowsStorage_tlsChangeClientProxy()
@ stdcall Global_WindowsStorage_tlsIconCache()
@ stdcall Global_WindowsStorage_tlsThreadFlags()
@ stdcall Global_WindowsStorage_ulNextID()
@ stdcall GrantPathAccess_FullTrustCaller_ForPackage(ptr ptr)
@ stdcall GrantWorkingDirectoryAccess_FullTrustCaller_ForPackage(ptr ptr)
@ stdcall HideExtension(ptr)
@ stdcall ILAppendID(ptr ptr long)
@ stdcall ILClone(ptr)
@ stdcall ILCloneFirst(ptr)
@ stdcall ILCombine(ptr ptr)
@ stdcall ILFindChild(ptr ptr)
@ stdcall ILFindLastID(ptr)
@ stdcall ILFree(ptr)
@ stdcall ILGetNext(ptr)
@ stdcall ILGetSize(ptr)
@ stdcall ILIsEqual(ptr ptr)
@ stdcall ILIsParent(ptr ptr long)
@ stdcall ILRemoveLastID(ptr)
@ stdcall IsLibraryCreatedByPolicy(ptr)
@ stdcall IsLibraryPolicyEnabled()
@ stdcall IsNameListedUnderKey(ptr ptr)
@ stdcall NeverProvidedByJunction(ptr)
@ stdcall PathCleanupSpec(ptr ptr)
@ stdcall PathIsExe(ptr)
@ stdcall PathMakeUniqueName(ptr long ptr ptr ptr)
@ stdcall QueryStorageAccess_FullTrustCaller_ForPackage(ptr ptr ptr)
@ stdcall QueryStorageAccess_FullTrustCaller_ForToken(ptr ptr ptr)
@ stdcall RebaseOnDriveLetter(ptr ptr)
@ stdcall RebaseOnVolumeID(ptr ptr)
@ stdcall RegistryVerbs_GetHandlerMultiSelectModel(ptr ptr)
@ stdcall SHAssocEnumHandlers(wstr long ptr)
@ stdcall SHAssocEnumHandlersForProtocolByApplication(wstr ptr ptr)
@ stdcall SHBindToFolderIDListParent(ptr ptr ptr ptr ptr)
@ stdcall SHBindToFolderIDListParentEx(ptr ptr ptr ptr ptr ptr) shell32.SHBindToFolderIDListParentEx
@ stdcall SHBindToObject(ptr ptr ptr ptr ptr)
@ stdcall SHBindToParent(ptr ptr ptr ptr)
@ stdcall SHChangeNotify(long long ptr ptr)
@ stdcall SHChangeNotifyRegisterThread(long) shell32.SHChangeNotifyRegisterThread
@ stdcall SHCoCreateInstanceWorker(wstr ptr ptr ptr ptr) shell32.SHCoCreateInstanceWorker
@ stdcall SHCreateAssocHandler(ptr ptr ptr ptr)
@ stdcall SHCreateAssociationRegistration(ptr ptr)
@ stdcall SHCreateDataObject(ptr long ptr ptr ptr ptr)
@ stdcall SHCreateDefaultExtractIcon(ptr ptr) shell32.SHCreateDefaultExtractIcon
@ stdcall SHCreateDirectory(long ptr)
@ stdcall SHCreateDirectoryExA(long str ptr)
@ stdcall SHCreateDirectoryExW(long wstr ptr)
@ stdcall SHCreateItemFromIDList(ptr ptr ptr)
@ stdcall SHCreateItemFromParsingName(wstr ptr ptr ptr)
@ stdcall SHCreateItemFromRelativeName(ptr wstr ptr ptr ptr)
@ stdcall SHCreateItemInKnownFolder(ptr long wstr ptr ptr)
@ stdcall SHCreateItemWithParent(ptr ptr ptr ptr ptr)
@ stdcall SHCreateItemWithParentAndChildId(ptr ptr ptr ptr)
@ stdcall SHCreateShellItemArray(ptr ptr long ptr ptr)
@ stdcall SHCreateShellItemArrayFromDataObject(ptr ptr ptr)
@ stdcall SHCreateShellItemArrayFromIDLists(long ptr ptr)
@ stdcall SHCreateShellItemArrayFromShellItem(ptr ptr ptr)
@ stdcall SHCreateShellItemArrayWithFolderParent(ptr ptr ptr ptr)
@ stdcall SHFileOperationWithAdditionalFlags(ptr ptr ptr)
@ stdcall SHFlushSFCache()
@ stdcall SHGetDesktopFolder(ptr)
@ stdcall SHGetFileInfoW(wstr long ptr long long)
@ stdcall SHGetFolderLocation(long long long long ptr)
@ stdcall SHGetFolderPathA(long long long long ptr)
@ stdcall SHGetFolderPathAndSubDirA(long long long long str ptr)
@ stdcall SHGetFolderPathAndSubDirW(long long long long wstr ptr)
@ stdcall SHGetFolderPathEx(ptr long ptr ptr long)
@ stdcall SHGetFolderPathW(long long long long ptr)
@ stdcall SHGetIDListFromObject(ptr ptr)
@ stdcall SHGetInstanceExplorer(ptr)
@ stdcall SHGetItemFromObject(ptr ptr ptr)
@ stdcall SHGetKnownFolderIDList(ptr long ptr ptr)
@ stdcall SHGetKnownFolderIDList_Internal(ptr ptr ptr ptr)
@ stdcall SHGetKnownFolderItem(ptr long long ptr ptr)
@ stdcall SHGetKnownFolderPath(ptr long ptr ptr)
@ stdcall SHGetNameFromIDList(ptr long ptr)
@ stdcall SHGetPathFromIDListEx(ptr ptr long long)
@ stdcall SHGetPathFromIDListW(ptr ptr)
@ stdcall SHGetSpecialFolderLocation(long long ptr)
@ stdcall SHGetSpecialFolderPathA(long ptr long long)
@ stdcall SHGetSpecialFolderPathW(long ptr long long)
@ stdcall SHGetStockIconInfo(long long ptr)
@ stdcall SHGetTemporaryPropertyForItem(ptr ptr ptr) shell32.SHGetTemporaryPropertyForItem
@ stdcall SHHandleUpdateImage(ptr)
@ stdcall SHKnownFolderFromCSIDL(ptr ptr)
@ stdcall SHKnownFolderToCSIDL(ptr ptr)
@ stdcall SHOpenFolderAndSelectItems(ptr long ptr long)
@ stdcall SHParseDisplayName(wstr ptr ptr long ptr)
@ stdcall SHPrepareKnownFoldersCommon()
@ stdcall SHPrepareKnownFoldersUser()
@ stdcall SHResolveLibrary(ptr) shell32.SHResolveLibrary
@ stdcall SHSetFolderPathA(long long long str) shell32.SHSetFolderPathA
@ stdcall SHSetFolderPathW(long long long wstr) shell32.SHSetFolderPathW
@ stdcall SHSetKnownFolderPath(ptr long long wstr) shell32.SHSetKnownFolderPath
@ stdcall SHSetLocalizedName(wstr wstr long)
@ stdcall SHSetTemporaryPropertyForItem(ptr ptr ptr)
@ stdcall SHSysErrorMessageBox(ptr ptr ptr ptr ptr ptr)
@ stdcall SHUpdateImageA(str long long long)
@ stdcall SHUpdateImageW(wstr long long long)
@ stdcall STORAGE_AddItemToRecentDocs(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall STORAGE_AddNewFolderToFrequentPlaces(ptr ptr)
@ stdcall STORAGE_CEnumFiles_CreateInstance(ptr ptr ptr)
@ stdcall STORAGE_CStatusProvider_CreateInstance(ptr ptr ptr ptr)
@ stdcall STORAGE_CStorageItem_GetValidatedStorageItem(ptr ptr ptr)
@ stdcall STORAGE_CStorageItem_GetValidatedStorageItemObject(ptr long ptr ptr) shell32.CStorageItem_GetValidatedStorageItemObject
@ stdcall STORAGE_ClearDestinationsForAllApps(ptr)
@ stdcall STORAGE_CreateSortColumnArrayFromListDesc(ptr ptr)
@ stdcall STORAGE_CreateStorageItemFromPath_FullTrustCaller(wstr long ptr ptr) shell32.CreateStorageItemFromPath_FullTrustCaller
@ stdcall STORAGE_CreateStorageItemFromPath_FullTrustCaller_ForPackage(wstr long wstr ptr ptr) shell32.CreateStorageItemFromPath_FullTrustCaller_ForPackage
@ stdcall STORAGE_CreateStorageItemFromPath_PartialTrustCaller(wstr long ptr ptr) shell32.CreateStorageItemFromPath_PartialTrustCaller
@ stdcall STORAGE_CreateStorageItemFromShellItem_FullTrustCaller(ptr long ptr ptr) shell32.CreateStorageItemFromShellItem_FullTrustCaller
@ stdcall STORAGE_CreateStorageItemFromShellItem_FullTrustCaller_ForPackage(ptr long wstr ptr ptr) shell32.CreateStorageItemFromShellItem_FullTrustCaller_ForPackage
@ stdcall STORAGE_CreateStorageItemFromShellItem_FullTrustCaller_ForPackage_WithProcessHandle(ptr long wstr ptr ptr ptr) shell32.CreateStorageItemFromShellItem_FullTrustCaller_ForPackage_WithProcessHandle
@ stdcall STORAGE_CreateStorageItemFromShellItem_FullTrustCaller_ForPackage_WithProcessHandleAndSecondaryStreamName(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall STORAGE_CreateStorageItemFromShellItem_FullTrustCaller_UseImplicitFlagsAndPackage(ptr long ptr ptr) shell32.CreateStorageItemFromShellItem_FullTrustCaller_UseImplicitFlagsAndPackage
@ stdcall STORAGE_FillResultWithNullForKeys(ptr ptr ptr)
@ stdcall STORAGE_GetShellItemFromStorageItem(ptr ptr ptr)
@ stdcall STORAGE_GetSystemPersistedStorageItemList(ptr ptr) shell32.GetSystemPersistedStorageItemList
@ stdcall STORAGE_MakeDestinationItem(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall STORAGE_PathIsEqualOrSubFolderOfKnownFolders(ptr ptr ptr ptr)
@ stdcall STORAGE_SHAddToRecentDocs(long ptr) shell32.SHAddToRecentDocs
@ stdcall STORAGE_SHAddToRecentDocsEx(ptr ptr ptr)
@ stdcall STORAGE_SHConfirmOperation(ptr ptr ptr)
@ stdcall STORAGE_SHCreateDirectory(long ptr) SHCreateDirectory
@ stdcall STORAGE_SHCreateDirectoryExA(long str ptr) SHCreateDirectoryExA
@ stdcall STORAGE_SHCreateDirectoryExWWorker(long wstr ptr) shell32.SHCreateDirectoryExW
@ stdcall STORAGE_SHCreateShellItemArray(ptr ptr long ptr ptr) SHCreateShellItemArray
@ stdcall STORAGE_SHCreateShellItemArrayFromDataObject(ptr ptr ptr) SHCreateShellItemArrayFromDataObject
@ stdcall STORAGE_SHCreateShellItemArrayFromIDLists(long ptr ptr) SHCreateShellItemArrayFromIDLists
@ stdcall STORAGE_SHCreateShellItemArrayFromShellItem(ptr ptr ptr) SHCreateShellItemArrayFromShellItem
@ stdcall STORAGE_SHFileOperation(ptr) shell32.SHFileOperation
@ stdcall STORAGE_SHFileOperationA(ptr) shell32.SHFileOperationA
@ stdcall STORAGE_SHFreeNameMappings(ptr) shell32.SHFreeNameMappings
@ stdcall STORAGE_SHGetDesktopFolderWorker(ptr)
@ stdcall STORAGE_SHGetPathFromMsUri(ptr ptr ptr)
@ stdcall STORAGE_SHOpenFolderAndSelectItems(ptr long ptr long) SHOpenFolderAndSelectItems
@ stdcall STORAGE_SHPathPrepareForWriteA(long ptr str long) shell32.SHPathPrepareForWriteA
@ stdcall STORAGE_SHPathPrepareForWriteW(long ptr wstr long) shell32.SHPathPrepareForWriteW
@ stdcall STORAGE_SHValidateMSUri(ptr)
@ stdcall SendNotificationsForLibraryItem(ptr ptr)
@ stdcall SerializeLinkToText(ptr ptr)
@ stdcall SetThreadFlags(ptr ptr)
@ stdcall ShellExecuteA(long str str str str long)
@ stdcall ShellExecuteExW(long)
@ stdcall ShellExecuteW(long wstr wstr wstr wstr long)
@ stdcall StateRepoVerbsCache_Destroy()
@ stdcall StateRepoVerbsCache_GetContextMenuVerbs(ptr ptr ptr ptr)
@ stdcall StateRepoVerbsCache_RebuildCacheAsync()
@ stdcall StorageItemHelpers_IsSupportedRemovablePath(ptr ptr)
@ stdcall Storage_Internal_GetAccessListForPackage(ptr ptr ptr ptr)
@ stdcall _CleanRecentDocs()
@ stdcall _PredictReasonableImpact(ptr ptr ptr)
@ stdcall AddCommas(long ptr long)
@ stdcall AddCommasExportW(long ptr)
@ stdcall AddHashItem(ptr ptr)
@ stdcall AllowRecycleBinOnVolume(ptr)
@ stdcall App_IsLFNAware(ptr)
@ stdcall ArrangeWindows(long long ptr long ptr) shell32.ArrangeWindows
@ stdcall AssocCreateListForClasses(ptr ptr ptr ptr)
@ stdcall AssocCreateStateRepoElement(ptr ptr ptr)
@ stdcall AssocGetPropListForExt(ptr ptr ptr ptr)
@ stdcall AssocKeyFromElement(ptr ptr)
@ stdcall BuildName(ptr ptr ptr ptr ptr ptr)
@ stdcall BuildUniqueLinkName(ptr ptr ptr ptr ptr)
@ stdcall CAlphabeticalCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CApplyPropertiesUndoUnit_CreateInstance(ptr ptr ptr)
@ stdcall CCategorizerFactory_CreateInstance(ptr ptr ptr)
@ stdcall CCategoryProvider_CreateInstance(ptr ptr ptr)
@ stdcall CCategoryProvider_CreateWithParams(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall CDriveSizeCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CDriveTypeCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CFSTransfer_CreateInstance(ptr ptr ptr ptr ptr)
@ stdcall CFilterEventSink_CreateInstance(ptr ptr ptr ptr)
@ stdcall CFolderExtractImage_Create(ptr ptr ptr ptr)
@ stdcall CFolderInfoTip_CreateInstance(ptr ptr ptr)
@ stdcall CFolderShortcut_CreateInstance(ptr ptr ptr)
@ stdcall CFreeSpaceCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CINIPropSetStg_CreateInstance(ptr ptr ptr)
@ stdcall CItemHandlerCache_CreateInstance(ptr ptr ptr)
@ stdcall CItemSetOperations_CreateInstance(ptr ptr ptr)
@ stdcall CItemStoreFilter_CreateInstance(ptr ptr ptr)
@ stdcall CItemStore_CreateInstance(ptr ptr ptr)
@ stdcall CPercentCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CPinnedPeopleList_CreateInstance(ptr ptr ptr)
@ stdcall CRatingsCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CSecurityEditor_CreateInstance(ptr ptr ptr)
@ stdcall CSidResolver_CreateInstance(ptr ptr ptr)
@ stdcall CSizeCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CTaskEnumHKCR_Create(ptr)
@ stdcall CTimeCategorizer_CreateInstance(ptr ptr ptr)
@ stdcall CheckElevatedPermissionToShellItem(ptr ptr)
@ stdcall CheckEscapesW(wstr long) shell32.CheckEscapesW
@ stdcall CheckWinIniForAssocs()
@ varargs ConvertStrings(long)
@ stdcall CountFiles(ptr)
@ stdcall CreateDisplayNameRemapTransferSource(ptr ptr ptr ptr)
@ stdcall CreateFileMetadataCache(ptr)
@ stdcall CreateHashItemTable(ptr ptr)
@ stdcall CreateInfoTipFromItem(ptr ptr ptr ptr ptr)
@ stdcall CreateItemFromLink(ptr ptr ptr)
@ stdcall CreateLinkFromItem(ptr ptr ptr ptr ptr ptr)
@ stdcall CreateLinkToPidl(ptr ptr ptr ptr ptr)
@ stdcall CreateShellItemArrayFromAliasNamespaces(ptr ptr ptr)
@ stdcall CreateStorageHandlerViaMoniker(ptr ptr ptr ptr ptr)
@ stdcall DAD_AutoScroll(long ptr ptr) shell32.DAD_AutoScroll
@ stdcall DAD_DragEnterEx(long int64) shell32.DAD_DragEnterEx
@ stdcall DAD_SetDragImage(long ptr) shell32.DAD_SetDragImage
@ stdcall DAD_ShowDragImage(long) shell32.DAD_ShowDragImage
@ stdcall DeleteHashItem(ptr ptr)
@ stdcall DeleteItemsInDataObject(ptr ptr ptr ptr)
@ stdcall DestroyHashItemTable(ptr)
@ stdcall DoEnvironmentSubstA(str long) shell32.DoEnvironmentSubstA
@ stdcall DoEnvironmentSubstW(wstr long) shell32.DoEnvironmentSubstW
@ stdcall DoesBoundedItemArrayMatchAQS(ptr ptr ptr ptr ptr)
@ stdcall DragAcceptFiles(long long) shell32.DragAcceptFiles
@ stdcall DragFinish(long) shell32.DragFinish
@ stdcall DragQueryFileA(long long ptr long) shell32.DragQueryFileA
@ stdcall DragQueryFileAorW(long long ptr long long long) shell32.DragQueryFileAorW
@ stdcall DragQueryInfo(ptr ptr)
@ stdcall DragQueryPoint(long ptr) shell32.DragQueryPoint
@ stdcall DrawTransparentBackground(ptr ptr)
@ stdcall DuplicateIcon(long long) shell32.DuplicateIcon
@ stdcall EnableAndShowWindow(ptr long)
@ stdcall EnsureRecycleBinLocation(ptr)
@ stdcall EnumShellItemsFromUnknown(ptr ptr)
@ stdcall ExtractAssociatedIconA(long str ptr) shell32.ExtractAssociatedIconA
@ stdcall ExtractAssociatedIconExA(long str ptr ptr) shell32.ExtractAssociatedIconExA
@ stdcall ExtractAssociatedIconExW(long wstr ptr ptr) shell32.ExtractAssociatedIconExW
@ stdcall ExtractAssociatedIconW(long wstr ptr) shell32.ExtractAssociatedIconW
@ stdcall ExtractIconA(long str long) shell32.ExtractIconA
@ stdcall ExtractIconExA(str long ptr ptr long) shell32.ExtractIconExA
@ stdcall ExtractIconExW(wstr long ptr ptr long) shell32.ExtractIconExW
@ stdcall ExtractIconW(long wstr long) shell32.ExtractIconW
@ stdcall FileIconInitIfNeeded()
@ stdcall FilterOnAttributes(ptr ptr ptr)
@ stdcall FindExecutableA(str str ptr) shell32.FindExecutableA
@ stdcall FindExecutableW(wstr wstr ptr) shell32.FindExecutableW
@ stdcall FindHashItem(ptr ptr)
@ stdcall FreeIconList(ptr ptr)
@ stdcall FreeThreadIconCache()
@ stdcall GetCachedIniForFolder(ptr ptr ptr ptr)
@ stdcall GetCurrentSessionId()
@ stdcall GetDefaultMaxCapacity(ptr ptr)
@ stdcall GetDragImageMsg()
@ stdcall GetFileDescription(ptr ptr ptr)
@ stdcall GetFileSizeOnDisk(ptr ptr)
@ stdcall GetFolderString(ptr ptr ptr ptr ptr)
@ stdcall GetFolderType(ptr ptr ptr ptr)
@ stdcall GetIconLocationFromExt(ptr ptr ptr ptr)
@ stdcall GetMonitorRects(ptr ptr ptr)
@ stdcall GetMsgPos(ptr)
@ stdcall GetPrimaryMonitor()
@ stdcall GetRecreatableRecycleBinLocation(ptr ptr ptr ptr ptr ptr)
@ stdcall GetRecycleBinKey(ptr ptr ptr ptr ptr)
@ stdcall GetRecycleBinLocation(ptr ptr ptr)
@ stdcall GetRecycleBinPath(ptr ptr ptr)
@ stdcall GetSelectionFromSite(ptr ptr)
@ stdcall GetShellClassInfo(ptr ptr ptr ptr)
@ stdcall GetShellClassInfoInfoTip(ptr ptr ptr)
@ stdcall GetShellIconLocation(ptr ptr)
@ stdcall GetShellIconLocationCommaIndex(ptr ptr ptr)
@ stdcall GetShellIconLocationParts(ptr ptr ptr ptr)
@ stdcall GetShellItemsAsTextHGLOBAL(ptr ptr ptr)
@ stdcall GetStartIndexFromUniqueNameTemplate(ptr ptr)
@ stdcall GetStockIcon(ptr ptr ptr)
@ stdcall GetStockIconIndexAndSystemIL(ptr ptr ptr ptr ptr)
@ stdcall GetStringsFromFormat(ptr ptr ptr ptr)
@ stdcall GetSystemImageListBitDepth()
@ stdcall GetTargetFromMergedFolderIDList(ptr ptr ptr)
@ stdcall GetTargetItemFromMergedFolderIDList(ptr ptr ptr ptr)
@ stdcall GetTargetItemFromMergedFolderItem(ptr ptr ptr ptr)
@ stdcall GetThreadIconCache(ptr ptr)
@ stdcall GetThumbnailCutoffFromType(ptr)
@ stdcall GetVolumeGUIDFromVolumeName(ptr ptr ptr)
@ stdcall GetVolumeMountPath(ptr ptr ptr)
@ stdcall GoModal(ptr ptr ptr)
@ stdcall HIDA_ILClone(ptr ptr)
@ stdcall HrLoadString(ptr ptr ptr ptr)
@ stdcall ICI2ICIX(ptr ptr ptr)
@ stdcall ICIX2SEI(ptr ptr)
@ stdcall IItemCategorizer_SetCategories(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall ILCreateFromPathA(str) shell32.ILCreateFromPathA
@ stdcall ILCreateFromPathEx(ptr ptr ptr ptr ptr)
@ stdcall ILCreateFromPathW(wstr) shell32.ILCreateFromPathW
@ stdcall ILGetDisplayName(ptr ptr) shell32.ILGetDisplayName
@ stdcall ILGetDisplayNameEx(ptr ptr ptr long) shell32.ILGetDisplayNameEx
@ stdcall ILIsParentByPath(ptr ptr ptr)
@ stdcall ILStreamSize(ptr)
@ stdcall IUnknown_GetFolderTargetIDList(ptr ptr)
@ stdcall IUnknown_ResolveItem(ptr ptr ptr)
@ stdcall ImageList_GetMirrored(ptr ptr)
@ stdcall ImageList_MirroredDraw(ptr ptr ptr ptr ptr ptr)
@ stdcall InitDeletedItem(ptr ptr ptr)
@ stdcall Install_AdvancedShellSettings()
@ stdcall Int64ToString(int64 ptr long long ptr long)
@ stdcall InternalExtractIconListA(ptr str ptr) shell32.InternalExtractIconListA
@ stdcall InternalExtractIconListW(ptr wstr ptr) shell32.InternalExtractIconListW
@ stdcall InvalidateDriveType(long) shell32.InvalidateDriveType
@ stdcall InvokeFolderPidl(ptr ptr)
@ stdcall IsBlockedFromOpenWithBrowse(ptr)
@ stdcall IsDelegateRegId(ptr)
@ stdcall IsDesktopBandWindow(ptr)
@ stdcall IsDesktopExplorerProcess() shell32.IsDesktopExplorerProcess
@ stdcall IsElevationRequired(ptr)
@ stdcall IsExplorerBrowser(ptr)
@ stdcall IsExplorerModeBrowser(ptr)
@ stdcall IsFolderPicker(ptr)
@ stdcall IsIconResourcePath(ptr ptr)
@ stdcall IsImmersivePicker(ptr)
@ stdcall IsImmersiveUICaller(ptr)
@ stdcall IsLFNDriveA(str) shell32.IsLFNDriveA
@ stdcall IsLUAEnabled()
@ stdcall IsNonEnumPolicySet(ptr)
@ stdcall IsNullTime(ptr)
@ stdcall IsOtherProcessAnExplorer(ptr)
@ stdcall IsPathOwnedByCurrentUser(ptr)
@ stdcall IsProcessAnExplorer() shell32.IsProcessAnExplorer
@ stdcall IsProgramAccessEnabled(ptr)
@ stdcall IsQueryCancelAutoplay(ptr ptr)
@ stdcall IsRecycleBinIconEmpty()
@ stdcall IsRecycleBinKnownFolder(ptr ptr)
@ stdcall IsRemovableDevicePath(ptr)
@ stdcall IsShell32IconStock(ptr)
@ stdcall IsTSPerfFlagEnabled(ptr)
@ stdcall IsUnderKnownFolder(ptr ptr ptr)
@ stdcall IsValidIDList(ptr)
@ stdcall IsValidIDListObject(ptr)
@ stdcall IsWindowInProcess(ptr)
@ stdcall ItemIsSystemDrive(ptr)
@ stdcall LargeIntegerToString(ptr ptr long long ptr long)
@ stdcall LoadNameTemplate(ptr ptr ptr)
@ stdcall LookupFileClassAdorner(ptr)
@ stdcall LookupFileClassTypeOverlay(ptr)
@ stdcall MapIDListToIconILIndex(ptr ptr ptr ptr)
@ stdcall MenuCharMatch(ptr ptr ptr)
@ stdcall OldReadCabinetState(ptr long) shell32.ReadCabinetState
@ stdcall OpenRegStream(long str str long) shell32.OpenRegStream
@ stdcall ParseField(str long ptr long) shell32.ParseField
@ stdcall ParsePrinterName(ptr ptr)
@ stdcall ParsePrinterNameEx(ptr ptr ptr ptr ptr)
@ stdcall PathAppend(ptr ptr) shell32.PathAppend
@ stdcall PathComposeWithArgs(ptr ptr)
@ stdcall PathFileExists(ptr) shell32.PathFileExists
@ stdcall PathFileExistsForUniqueName(ptr)
@ stdcall PathGetMountPointFromPath(ptr ptr ptr)
@ stdcall PathGetPathDisplayName(ptr ptr ptr)
@ stdcall PathGetShortPath(ptr) shell32.PathGetShortPath
@ stdcall PathIsBinaryExe(ptr)
@ stdcall PathIsEqualOrSubFolder(ptr ptr)
@ stdcall PathIsEqualOrSubFolderOfKnownFolders(ptr ptr ptr ptr)
@ stdcall PathIsExeStub(ptr)
@ stdcall PathIsLnk(ptr)
@ stdcall PathIsOneOf(ptr ptr ptr)
@ stdcall PathIsRoot(ptr) shell32.PathIsRoot
@ stdcall PathIsShortcut(ptr ptr)
@ stdcall PathIsShortcutToProgram(ptr)
@ stdcall PathIsSlowA(str long) shell32.PathIsSlowA
@ stdcall PathIsSlowW(wstr long) shell32.PathIsSlowW
@ stdcall PathIsSystemDrive(ptr)
@ stdcall PathIsTemporaryA(ptr)
@ stdcall PathIsTemporaryW(wstr) shell32.PathIsTemporaryW
@ stdcall PathIsWild(ptr)
@ stdcall PathMakePretty(wstr) shlwapi.PathMakePrettyW
@ stdcall PathQualify(ptr) shell32.PathQualify
@ stdcall PathQualifyDef(ptr ptr ptr ptr)
@ stdcall PathRemoveFileSpec(ptr) shell32.PathRemoveFileSpec
@ stdcall PathResolve(str long long) shell32.PathResolve
@ stdcall PathSeperateArgs(ptr ptr ptr ptr)
@ stdcall QueryCancelAutoPlayMsg(ptr)
@ stdcall QueryNewMaxIcons()
@ stdcall ReadCabinetState(ptr long) shell32.ReadCabinetState
@ stdcall RealShellExecuteA(long str str str str ptr str ptr long ptr) shell32.RealShellExecuteA
@ stdcall RealShellExecuteExA(long str str str str ptr str ptr long ptr long) shell32.RealShellExecuteExA
@ stdcall RealShellExecuteExW(long wstr wstr wstr wstr ptr wstr ptr long ptr long) shell32.RealShellExecuteExW
@ stdcall RealShellExecuteW(long wstr wstr wstr wstr ptr wstr ptr long ptr) shell32.RealShellExecuteW
@ stdcall RegGetFirstShotQISearch(ptr ptr ptr ptr ptr)
@ stdcall RegGetValueString(ptr ptr ptr ptr ptr)
@ stdcall ReplaceSearchIDListScope(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall ResetFileClassIcon(ptr)
@ stdcall ResolveShortNameCollisions(ptr ptr ptr)
@ stdcall SFVCB_OnAddPropertyPages(ptr ptr)
@ stdcall SHAddDefaultProperties(ptr ptr)
@ stdcall SHAddDefaultPropertiesByExt(wstr ptr) shell32.SHAddDefaultPropertiesByExt
@ stdcall SHAddIconsToCache(ptr)
@ stdcall SHAlloc(long) shell32.SHAlloc
@ stdcall SHBindToObjectByName(ptr ptr ptr)
@ stdcall SHBindToObjectWithMode(ptr ptr ptr ptr)
@ stdcall SHBindWithFolder2Shim(ptr ptr ptr ptr)
@ stdcall SHCloneSpecialIDList(long long long) shell32.SHCloneSpecialIDList
@ stdcall SHCopyStreamWithProgress(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SHCreateDataObjectFromShellItemsOrFolder(ptr ptr ptr ptr)
@ stdcall SHCreateDefaultPropertiesOp(ptr ptr) shell32.SHCreateDefaultPropertiesOp
@ stdcall SHCreateDelegatingTransfer(ptr ptr ptr ptr ptr)
@ stdcall SHCreateDirectoryExAStub(long str ptr) shell32.SHCreateDirectoryExA
@ stdcall SHCreateDirectoryExWStub(long wstr ptr) shell32.SHCreateDirectoryExW
@ stdcall SHCreateDirectoryStub(long ptr) shell32.SHCreateDirectory
@ stdcall SHCreateFileExtractIconW(wstr long ptr ptr) shell32.SHCreateFileExtractIconW
@ stdcall SHCreateFilterFromFullText(ptr ptr ptr ptr ptr)
@ stdcall SHCreateInfotipControl(ptr ptr)
@ stdcall SHCreateProcessAsUserW(ptr) shell32.SHCreateProcessAsUserW
@ stdcall SHCreateSessionKey(long ptr) shell32.SHCreateSessionKey
@ stdcall SHCreateShellItem(ptr ptr ptr ptr) shell32.SHCreateShellItem
@ stdcall SHCreateStdEnumFmtEtcEx(ptr ptr ptr ptr)
@ stdcall SHDefExtractIconA(str long long ptr ptr long) shell32.SHDefExtractIconA
@ stdcall SHDefExtractIconW(wstr long long ptr ptr long) shell32.SHDefExtractIconW
@ stdcall SHEnumerateUnreadMailAccountsW(ptr long ptr long) shell32.SHEnumerateUnreadMailAccountsW
@ stdcall SHEvaluateSystemCommandTemplate(wstr ptr ptr ptr) shell32.SHEvaluateSystemCommandTemplate
@ stdcall SHExtCoCreateInstanceString(ptr ptr ptr ptr ptr)
@ stdcall SHExtCoCreateLocalServerLowIL(ptr ptr ptr ptr ptr)
@ stdcall SHExtractIconsW(wstr long long long ptr ptr long long) shell32.SHExtractIconsW
@ stdcall SHFileOperationEx(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SHFindComputer(ptr ptr)
@ stdcall SHFree(ptr) shell32.SHFree
@ stdcall SHGetAssocKeys(ptr ptr ptr)
@ stdcall SHGetAssocKeysForIDList(ptr ptr ptr)
@ stdcall SHGetAttributesRequiringElevationFromDataObject(ptr ptr ptr ptr ptr ptr)
@ stdcall SHGetCategorizer(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SHGetCompressedFileSizeW(ptr ptr)
@ stdcall SHGetComputerDisplayName(ptr ptr ptr ptr ptr)
@ stdcall SHGetCorrectOwnerSid(ptr ptr ptr)
@ stdcall SHGetDataFromIDListA(ptr ptr long ptr long) shell32.SHGetDataFromIDListA
@ stdcall SHGetDataFromIDListW(ptr ptr long ptr long) shell32.SHGetDataFromIDListW
@ stdcall SHGetDiskFreeSpaceExA(str ptr ptr ptr) shell32.SHGetDiskFreeSpaceExA
@ stdcall SHGetDiskFreeSpaceExW(wstr ptr ptr ptr) shell32.SHGetDiskFreeSpaceExW
@ stdcall SHGetFileIcon(ptr ptr ptr ptr)
@ stdcall SHGetFileInfoA(str long ptr long long) shell32.SHGetFileInfoA
@ stdcall SHGetImageList(long ptr ptr) shell32.SHGetImageList
@ stdcall SHGetItemFromDataObject(ptr long ptr ptr) shell32.SHGetItemFromDataObject
@ stdcall SHGetLocalizedName(wstr ptr long ptr) shell32.SHGetLocalizedName
@ stdcall SHGetLocalizedNameAlloc(ptr ptr ptr)
@ stdcall SHGetMalloc(ptr) shell32.SHGetMalloc
@ stdcall SHGetNetResource(ptr ptr ptr ptr)
@ stdcall SHGetNewLinkInfoA(str str ptr ptr long) shell32.SHGetNewLinkInfoA
@ stdcall SHGetNewLinkInfoW(wstr wstr ptr ptr long) shell32.SHGetNewLinkInfoW
@ stdcall SHGetNoAssocIconIndex()
@ stdcall SHGetPathFromIDListA(ptr ptr) shell32.SHGetPathFromIDListA
@ stdcall SHGetPathFromIDListAlloc(ptr ptr ptr)
@ stdcall SHGetRealIDL(ptr ptr ptr) shell32.SHGetRealIDL
@ stdcall SHGetSetFolderCustomSettings(ptr wstr long) shell32.SHGetSetFolderCustomSettings
@ stdcall SHGetSettings(ptr long) shell32.SHGetSettings
@ stdcall SHGetUIObjectOf(ptr ptr ptr ptr)
@ stdcall SHGetUIObjectOfItem(ptr ptr ptr ptr ptr)
@ stdcall SHGetUnreadMailCountW(long wstr ptr ptr wstr long) shell32.SHGetUnreadMailCountW
@ stdcall SHGetUserDisplayName(ptr ptr)
@ stdcall SHGetUserNameW(ptr ptr) advapi32.GetUserNameW
@ stdcall SHILAliasTranslate(ptr ptr ptr ptr)
@ stdcall SHInitializeInfotipControl(ptr)
@ stdcall SHIsCurrentThreadOnUserDesktop()
@ stdcall SHIsFileAvailableOffline(wstr ptr) shell32.SHIsFileAvailableOffline
@ stdcall SHLaunchSearch(ptr ptr ptr)
@ stdcall SHLoadNonloadedIconOverlayIdentifiers() shell32.SHLoadNonloadedIconOverlayIdentifiers
@ stdcall SHMapIDListToSystemImageListIndex(ptr ptr ptr ptr)
@ stdcall SHMapIDListToSystemImageListIndexAsync(ptr ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SHMapIDListToSystemImageListIndexAsync2(ptr ptr ptr)
@ stdcall SHNetConnectionDialog(ptr ptr ptr)
@ stdcall SHPinDllOfCLSIDStr(ptr)
@ stdcall SHQueryRecycleBinA(str ptr) shell32.SHQueryRecycleBinA
@ stdcall SHQueryRecycleBinW(wstr ptr) shell32.SHQueryRecycleBinW
@ stdcall SHQueryShellFolderValue(ptr ptr)
@ stdcall SHRemoveLocalizedName(wstr) shell32.SHRemoveLocalizedName
@ stdcall SHResolveUserNames(ptr ptr ptr)
@ stdcall SHSetDefaultProperties(long ptr long ptr) shell32.SHSetDefaultProperties
@ stdcall SHSetUnreadMailCountW(wstr long wstr) shell32.SHSetUnreadMailCountW
@ stdcall SHSettingsChanged(ptr ptr)
@ stdcall SHShouldShowWizards(ptr)
@ stdcall SHSimpleIDListFromPath(ptr) shell32.SHSimpleIDListFromPath
@ stdcall SHSimulateDropOnClsid(ptr ptr ptr ptr)
@ stdcall SHTestTokenPrivilegeW(ptr ptr)
@ stdcall SHTrackPopupMenu(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SHUpdateRecycleBinIcon() shell32.SHUpdateRecycleBinIcon
@ stdcall SHUpdateRecycleBinIconEx(ptr)
@ stdcall SHValidateUNC(long wstr long) shell32.SHValidateUNC
@ stdcall SVIDFromViewMode(ptr ptr)
@ stdcall SetAppStartingCursor(long long) shell32.SetAppStartingCursor
@ stdcall SetExplorerServerMode(ptr)
@ stdcall SetFileClassAdorner(ptr ptr)
@ stdcall SetFileClassTypeOverlay(ptr ptr)
@ stdcall SetLinkFlags(ptr ptr ptr)
@ stdcall Shell32IconToShell32ExtractIconParameter(ptr)
@ stdcall ShellExecCmdLine(ptr ptr ptr ptr ptr ptr)
@ stdcall ShellExecCmdLineWithSite(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall ShellExecPidl(ptr ptr ptr ptr ptr ptr)
@ stdcall ShellExec_RunDLLA(long long str long) shell32.ShellExec_RunDLLA
@ stdcall ShellExec_RunDLLW(long long wstr long) shell32.ShellExec_RunDLLW
@ stdcall ShellExecuteExA(long) shell32.ShellExecuteExA
@ stdcall Shell_GetCachedImageIndex(str long long) shell32.Shell_GetCachedImageIndex
@ stdcall Shell_GetCachedImageIndexA(str long long) shell32.Shell_GetCachedImageIndexA
@ stdcall Shell_GetCachedImageIndexW(wstr long long) shell32.Shell_GetCachedImageIndexW
@ stdcall Shell_GetImageLists(ptr ptr) shell32.Shell_GetImageLists
@ stdcall Shell_GetStockImageIndex(ptr)
@ stdcall Shell_MergeMenus(long long long long long long) shell32.Shell_MergeMenus
@ stdcall Shell_SysColorChange()
@ stdcall ShortSizeFormat64(int64 ptr long) shlwapi.StrFormatByteSizeW
@ stdcall ShortSizeFormatExportW(long ptr)
@ stdcall ShouldUseStorageProviderViews(ptr)
@ stdcall ShowElevationPromptSuppressedError(ptr)
@ stdcall ShowSuperHidden()
@ stdcall SimulateDropWithPasteSucceeded(ptr ptr ptr ptr ptr ptr ptr)
@ stdcall SplitFileNameAndExtension(ptr ptr ptr ptr ptr)
@ stdcall StgMakeUniqueName(ptr wstr long ptr ptr) shell32.StgMakeUniqueName
@ stdcall Stream_ReadStringCoAllocW(ptr ptr ptr)
@ stdcall Stream_ReadStringW(ptr ptr ptr)
@ stdcall Stream_WriteStringW(ptr ptr)
@ stdcall TBCRegisterObjectParam(ptr ptr ptr)
@ stdcall TopViewDescription_GetGroupByProperty(ptr ptr ptr ptr)
@ stdcall TransferDelete(ptr ptr ptr)
@ stdcall TryBrokerSHBrowseForFolder(ptr ptr)
@ stdcall UnInitDeletedItem(ptr)
@ stdcall UpdateRecycleBinIcon(ptr)
@ stdcall VerifySaferTrust(ptr ptr)
@ stdcall ViewModeFromSVID(ptr ptr)
@ stdcall WOWShellExecute(long str str str str long ptr) shell32.WOWShellExecute
@ stdcall Win32DeleteFile(str) shell32.Win32DeleteFile
@ stdcall Win32RemoveDirectory(wstr) shell32.Win32RemoveDirectory
@ stdcall Window_IsLFNAware(ptr)
@ stdcall WrapSinkAndAdviseCollection(ptr ptr ptr ptr)
@ stdcall WrapSinkAndAdviseItem(ptr ptr ptr ptr)
@ stdcall WriteCabinetState(ptr) shell32.WriteCabinetState
@ stdcall _CalculateHashKey(ptr ptr)
@ stdcall _IsSHILInited()
@ stdcall _ustrcmp(ptr ptr ptr)
