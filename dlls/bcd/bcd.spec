@ stdcall BcdCloseObject(ptr)
@ stdcall BcdCloseStore(ptr)
@ stdcall BcdCopyObject(ptr ptr long ptr ptr)
@ stdcall BcdCopyObjectEx(ptr ptr ptr long ptr ptr)
@ stdcall BcdCopyObjects(ptr ptr long long)
@ stdcall BcdCreateObject(ptr ptr long ptr)
@ stdcall BcdCreateStore(ptr ptr)
@ stdcall BcdDeleteElement(ptr long)
@ stdcall BcdDeleteObject(ptr)
@ stdcall BcdDeleteObjectReferences(ptr ptr)
@ stdcall BcdDeleteSystemStore()
@ stdcall BcdEnumerateAndUnpackElements(ptr ptr long ptr ptr ptr)
@ stdcall BcdEnumerateElementTypes(ptr ptr ptr ptr)
@ stdcall BcdEnumerateElements(ptr ptr ptr ptr)
@ stdcall BcdEnumerateElementsWithFlags(ptr long ptr ptr ptr)
@ stdcall BcdEnumerateObjects(ptr ptr ptr ptr ptr)
@ stdcall BcdExportStore(ptr)
@ stdcall BcdExportStoreEx(ptr long ptr)
@ stdcall BcdFlushStore(ptr)
@ stdcall BcdForciblyUnloadStore(ptr)
@ stdcall BcdGetElementData(ptr long ptr ptr)
@ stdcall BcdGetElementDataWithFlags(ptr long long ptr ptr)
@ stdcall BcdGetSystemStorePath(ptr)
@ stdcall BcdImportStore(ptr)
@ stdcall BcdImportStoreWithFlags(ptr long)
@ stdcall BcdMarkAsSystemStore(ptr)
@ stdcall BcdMigrateObjectElementValues(ptr ptr long)
@ stdcall BcdOpenObject(ptr ptr ptr)
@ stdcall BcdOpenStore(ptr long ptr)
@ stdcall BcdOpenStoreFromFile(ptr ptr)
@ stdcall BcdOpenSystemStore(ptr)
@ stdcall BcdQueryObject(ptr long ptr ptr)
@ stdcall BcdSetElementData(ptr long ptr long)
@ stdcall BcdSetElementDataWithFlags(ptr long long ptr long)
@ stdcall BcdSetLogging(long ptr)
@ stdcall BcdSetSystemStoreDevice(ptr)
@ extern GUID_BAD_MEMORY_GROUP
@ extern GUID_BOOT_LOADER_SETTINGS_GROUP
@ extern GUID_CURRENT_BOOT_ENTRY
@ extern GUID_DEBUGGER_SETTINGS_GROUP
@ extern GUID_DEFAULT_BOOT_ENTRY
@ extern GUID_EMS_SETTINGS_GROUP
@ extern GUID_FIRMWARE_BOOTMGR
@ extern GUID_GLOBAL_SETTINGS_GROUP
@ extern GUID_HYPERVISOR_SETTINGS_GROUP
@ extern GUID_KERNEL_DEBUGGER_SETTINGS_GROUP
@ extern GUID_RESUME_LOADER_SETTINGS_GROUP
@ extern GUID_VHD_BOOT_OPTIONS
@ extern GUID_WINDOWS_BOOTMGR
@ extern GUID_WINDOWS_LEGACY_NTLDR
@ extern GUID_WINDOWS_MEMORY_TESTER
@ extern GUID_WINDOWS_OS_TARGET_TEMPLATE_EFI
@ extern GUID_WINDOWS_OS_TARGET_TEMPLATE_PCAT
@ extern GUID_WINDOWS_RESUME_TARGET_TEMPLATE_EFI
@ extern GUID_WINDOWS_RESUME_TARGET_TEMPLATE_PCAT
@ extern GUID_WINDOWS_SETUP_EFI
@ extern GUID_WINDOWS_SETUP_PCAT
@ extern GUID_WINDOWS_SETUP_RAMDISK_OPTIONS
@ extern PARTITION_BASIC_DATA_GUID
@ extern PARTITION_CLUSTER_GUID
@ extern PARTITION_ENTRY_UNUSED_GUID
@ extern PARTITION_LDM_DATA_GUID
@ extern PARTITION_LDM_METADATA_GUID
@ extern PARTITION_MSFT_RECOVERY_GUID
@ extern PARTITION_MSFT_RESERVED_GUID
@ extern PARTITION_MSFT_SNAPSHOT_GUID
@ extern PARTITION_SPACES_GUID
@ extern PARTITION_SYSTEM_GUID
@ stdcall SyspartDirectGetSystemDisk(ptr long ptr)
@ stdcall SyspartDirectGetSystemPartition(ptr long ptr)
@ stdcall SyspartDirectSetSystemDevice(ptr)
@ stdcall SyspartGetPhysicalPartitions(ptr long ptr)
@ stdcall SyspartGetSystemDisk(ptr long ptr)
@ stdcall SyspartGetSystemPartition(ptr long ptr)
@ stdcall SyspartIsSpace(ptr ptr)
