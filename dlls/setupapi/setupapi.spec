@ stub AcquireSCMLock
@ stub AddMiniIconToList
@ stub AddTagToGroupOrderListEntry
@ stub AppendStringToMultiSz
@ stdcall AssertFail(str long str)
@ stdcall CMP_Init_Detection(long) cfgmgr32.CMP_Init_Detection
@ stub CMP_RegisterNotification
@ stdcall CMP_Report_LogOn(long long) cfgmgr32.CMP_Report_LogOn
@ stub CMP_UnregisterNotification
@ stdcall CMP_WaitNoPendingInstallEvents(long) cfgmgr32.CMP_WaitNoPendingInstallEvents
@ stub CMP_WaitServices
@ stdcall CM_Add_Empty_Log_Conf(ptr long long long) cfgmgr32.CM_Add_Empty_Log_Conf
@ stdcall CM_Add_Empty_Log_Conf_Ex(ptr long long long ptr) cfgmgr32.CM_Add_Empty_Log_Conf_Ex
@ stdcall CM_Add_IDA(long str long) cfgmgr32.CM_Add_IDA
@ stdcall CM_Add_IDW(long wstr long) cfgmgr32.CM_Add_IDW
@ stdcall CM_Add_ID_ExA(long str long ptr) cfgmgr32.CM_Add_ID_ExA
@ stdcall CM_Add_ID_ExW(long wstr long ptr) cfgmgr32.CM_Add_ID_ExW
@ stdcall CM_Add_Range(int64 int64 ptr long) cfgmgr32.CM_Add_Range
@ stdcall CM_Add_Res_Des(ptr ptr long ptr long long) cfgmgr32.CM_Add_Res_Des
@ stdcall CM_Add_Res_Des_Ex(ptr ptr long ptr long long ptr) cfgmgr32.CM_Add_Res_Des_Ex
@ stdcall CM_Connect_MachineA(str ptr) cfgmgr32.CM_Connect_MachineA
@ stdcall CM_Connect_MachineW(wstr ptr) cfgmgr32.CM_Connect_MachineW
@ stdcall CM_Create_DevNodeA(ptr str long long) cfgmgr32.CM_Create_DevNodeA
@ stdcall CM_Create_DevNodeW(ptr wstr long long) cfgmgr32.CM_Create_DevNodeW
@ stdcall CM_Create_DevNode_ExA(ptr str long long ptr) cfgmgr32.CM_Create_DevNode_ExA
@ stdcall CM_Create_DevNode_ExW(ptr wstr long long ptr) cfgmgr32.CM_Create_DevNode_ExW
@ stdcall CM_Create_Range_List(ptr long) cfgmgr32.CM_Create_Range_List
@ stdcall CM_Delete_Class_Key(ptr long) cfgmgr32.CM_Delete_Class_Key
@ stdcall CM_Delete_Class_Key_Ex(ptr long ptr) cfgmgr32.CM_Delete_Class_Key_Ex
@ stdcall CM_Delete_DevNode_Key(long long long) cfgmgr32.CM_Delete_DevNode_Key
@ stdcall CM_Delete_DevNode_Key_Ex(long long long ptr) cfgmgr32.CM_Delete_DevNode_Key_Ex
@ stdcall CM_Delete_Range(int64 int64 ptr long) cfgmgr32.CM_Delete_Range
@ stdcall CM_Detect_Resource_Conflict(long long ptr long ptr long) cfgmgr32.CM_Detect_Resource_Conflict
@ stdcall CM_Detect_Resource_Conflict_Ex(long long ptr long ptr long ptr) cfgmgr32.CM_Detect_Resource_Conflict_Ex
@ stdcall CM_Disable_DevNode(long long) cfgmgr32.CM_Disable_DevNode
@ stdcall CM_Disable_DevNode_Ex(long long ptr) cfgmgr32.CM_Disable_DevNode_Ex
@ stdcall CM_Disconnect_Machine(long) cfgmgr32.CM_Disconnect_Machine
@ stdcall CM_Dup_Range_List(ptr ptr long) cfgmgr32.CM_Dup_Range_List
@ stdcall CM_Enable_DevNode(long long) cfgmgr32.CM_Enable_DevNode
@ stdcall CM_Enable_DevNode_Ex(long long ptr) cfgmgr32.CM_Enable_DevNode_Ex
@ stdcall CM_Enumerate_Classes(long ptr long) cfgmgr32.CM_Enumerate_Classes
@ stdcall CM_Enumerate_Classes_Ex(long ptr long ptr) cfgmgr32.CM_Enumerate_Classes_Ex
@ stdcall CM_Enumerate_EnumeratorsA(long ptr ptr long) cfgmgr32.CM_Enumerate_EnumeratorsA
@ stdcall CM_Enumerate_EnumeratorsW(long ptr ptr long) cfgmgr32.CM_Enumerate_EnumeratorsW
@ stdcall CM_Enumerate_Enumerators_ExA(long ptr ptr long ptr) cfgmgr32.CM_Enumerate_Enumerators_ExA
@ stdcall CM_Enumerate_Enumerators_ExW(long ptr ptr long ptr) cfgmgr32.CM_Enumerate_Enumerators_ExW
@ stdcall CM_Find_Range(ptr int64 long int64 int64 ptr long) cfgmgr32.CM_Find_Range
@ stdcall CM_First_Range(ptr ptr ptr ptr long) cfgmgr32.CM_First_Range
@ stdcall CM_Free_Log_Conf(ptr long) cfgmgr32.CM_Free_Log_Conf
@ stdcall CM_Free_Log_Conf_Ex(ptr long ptr) cfgmgr32.CM_Free_Log_Conf_Ex
@ stdcall CM_Free_Log_Conf_Handle(ptr) cfgmgr32.CM_Free_Log_Conf_Handle
@ stdcall CM_Free_Range_List(ptr long) cfgmgr32.CM_Free_Range_List
@ stdcall CM_Free_Res_Des(ptr ptr long) cfgmgr32.CM_Free_Res_Des
@ stdcall CM_Free_Res_Des_Ex(ptr ptr long ptr) cfgmgr32.CM_Free_Res_Des_Ex
@ stdcall CM_Free_Res_Des_Handle(ptr) cfgmgr32.CM_Free_Res_Des_Handle
@ stdcall CM_Get_Child(ptr long long) cfgmgr32.CM_Get_Child
@ stdcall CM_Get_Child_Ex(ptr long long ptr) cfgmgr32.CM_Get_Child_Ex
@ stdcall CM_Get_Class_Key_NameA(ptr ptr ptr long) cfgmgr32.CM_Get_Class_Key_NameA
@ stdcall CM_Get_Class_Key_NameW(ptr ptr ptr long) cfgmgr32.CM_Get_Class_Key_NameW
@ stdcall CM_Get_Class_Key_Name_ExA(ptr ptr ptr long ptr) cfgmgr32.CM_Get_Class_Key_Name_ExA
@ stdcall CM_Get_Class_Key_Name_ExW(ptr ptr ptr long ptr) cfgmgr32.CM_Get_Class_Key_Name_ExW
@ stdcall CM_Get_Class_NameA(ptr ptr ptr long) cfgmgr32.CM_Get_Class_NameA
@ stdcall CM_Get_Class_NameW(ptr ptr ptr long) cfgmgr32.CM_Get_Class_NameW
@ stdcall CM_Get_Class_Name_ExA(ptr ptr ptr long ptr) cfgmgr32.CM_Get_Class_Name_ExA
@ stdcall CM_Get_Class_Name_ExW(ptr ptr ptr long ptr) cfgmgr32.CM_Get_Class_Name_ExW
@ stdcall CM_Get_Class_Registry_PropertyA(ptr long ptr ptr long long ptr) cfgmgr32.CM_Get_Class_Registry_PropertyA
@ stdcall CM_Get_Class_Registry_PropertyW(ptr long ptr ptr long long ptr) cfgmgr32.CM_Get_Class_Registry_PropertyW
@ stdcall CM_Get_Depth(ptr long long) cfgmgr32.CM_Get_Depth
@ stdcall CM_Get_Depth_Ex(ptr long long ptr) cfgmgr32.CM_Get_Depth_Ex
@ stdcall CM_Get_DevNode_PropertyW(long ptr ptr ptr ptr long) cfgmgr32.CM_Get_DevNode_PropertyW
@ stdcall CM_Get_DevNode_Property_ExW(long ptr ptr ptr ptr long ptr) cfgmgr32.CM_Get_DevNode_Property_ExW
@ stdcall CM_Get_DevNode_Registry_PropertyA(long long ptr ptr ptr long) cfgmgr32.CM_Get_DevNode_Registry_PropertyA
@ stdcall CM_Get_DevNode_Registry_PropertyW(long long ptr ptr ptr long) cfgmgr32.CM_Get_DevNode_Registry_PropertyW
@ stdcall CM_Get_DevNode_Registry_Property_ExA(long long ptr ptr ptr long ptr) cfgmgr32.CM_Get_DevNode_Registry_Property_ExA
@ stdcall CM_Get_DevNode_Registry_Property_ExW(long long ptr ptr ptr long ptr) cfgmgr32.CM_Get_DevNode_Registry_Property_ExW
@ stdcall CM_Get_DevNode_Status(ptr ptr long long) cfgmgr32.CM_Get_DevNode_Status
@ stdcall CM_Get_DevNode_Status_Ex(ptr ptr long long ptr) cfgmgr32.CM_Get_DevNode_Status_Ex
@ stdcall CM_Get_Device_IDA(ptr ptr long long) cfgmgr32.CM_Get_Device_IDA
@ stdcall CM_Get_Device_IDW(ptr ptr long long) cfgmgr32.CM_Get_Device_IDW
@ stdcall CM_Get_Device_ID_ExA(ptr ptr long long ptr) cfgmgr32.CM_Get_Device_ID_ExA
@ stdcall CM_Get_Device_ID_ExW(ptr ptr long long ptr) cfgmgr32.CM_Get_Device_ID_ExW
@ stdcall CM_Get_Device_ID_ListA(str ptr long long) cfgmgr32.CM_Get_Device_ID_ListA
@ stdcall CM_Get_Device_ID_ListW(wstr ptr long long) cfgmgr32.CM_Get_Device_ID_ListW
@ stdcall CM_Get_Device_ID_List_ExA(str ptr long long ptr) cfgmgr32.CM_Get_Device_ID_List_ExA
@ stdcall CM_Get_Device_ID_List_ExW(wstr ptr long long ptr) cfgmgr32.CM_Get_Device_ID_List_ExW
@ stdcall CM_Get_Device_ID_List_SizeA(ptr str long) cfgmgr32.CM_Get_Device_ID_List_SizeA
@ stdcall CM_Get_Device_ID_List_SizeW(ptr wstr long) cfgmgr32.CM_Get_Device_ID_List_SizeW
@ stdcall CM_Get_Device_ID_List_Size_ExA(ptr str long ptr) cfgmgr32.CM_Get_Device_ID_List_Size_ExA
@ stdcall CM_Get_Device_ID_List_Size_ExW(ptr wstr long ptr) cfgmgr32.CM_Get_Device_ID_List_Size_ExW
@ stdcall CM_Get_Device_ID_Size(ptr ptr long) cfgmgr32.CM_Get_Device_ID_Size
@ stdcall CM_Get_Device_ID_Size_Ex(ptr ptr long ptr) cfgmgr32.CM_Get_Device_ID_Size_Ex
@ stdcall CM_Get_Device_Interface_AliasA(str ptr ptr ptr long) cfgmgr32.CM_Get_Device_Interface_AliasA
@ stdcall CM_Get_Device_Interface_AliasW(wstr ptr ptr ptr long) cfgmgr32.CM_Get_Device_Interface_AliasW
@ stdcall CM_Get_Device_Interface_Alias_ExA(str ptr ptr ptr long ptr) cfgmgr32.CM_Get_Device_Interface_Alias_ExA
@ stdcall CM_Get_Device_Interface_Alias_ExW(wstr ptr ptr ptr long ptr) cfgmgr32.CM_Get_Device_Interface_Alias_ExW
@ stdcall CM_Get_Device_Interface_ListA(ptr ptr ptr long long) cfgmgr32.CM_Get_Device_Interface_ListA
@ stdcall CM_Get_Device_Interface_ListW(ptr ptr ptr long long) cfgmgr32.CM_Get_Device_Interface_ListW
@ stdcall CM_Get_Device_Interface_List_ExA(ptr ptr ptr long long ptr) cfgmgr32.CM_Get_Device_Interface_List_ExA
@ stdcall CM_Get_Device_Interface_List_ExW(ptr ptr ptr long long ptr) cfgmgr32.CM_Get_Device_Interface_List_ExW
@ stdcall CM_Get_Device_Interface_List_SizeA(ptr ptr str long) cfgmgr32.CM_Get_Device_Interface_List_SizeA
@ stdcall CM_Get_Device_Interface_List_SizeW(ptr ptr wstr long) cfgmgr32.CM_Get_Device_Interface_List_SizeW
@ stdcall CM_Get_Device_Interface_List_Size_ExA(ptr ptr str long ptr) cfgmgr32.CM_Get_Device_Interface_List_Size_ExA
@ stdcall CM_Get_Device_Interface_List_Size_ExW(ptr ptr wstr long ptr) cfgmgr32.CM_Get_Device_Interface_List_Size_ExW
@ stdcall CM_Get_First_Log_Conf(ptr long long) cfgmgr32.CM_Get_First_Log_Conf
@ stdcall CM_Get_First_Log_Conf_Ex(ptr long long ptr) cfgmgr32.CM_Get_First_Log_Conf_Ex
@ stdcall CM_Get_Global_State(ptr long) cfgmgr32.CM_Get_Global_State
@ stdcall CM_Get_Global_State_Ex(ptr long ptr) cfgmgr32.CM_Get_Global_State_Ex
@ stdcall CM_Get_HW_Prof_FlagsA(str long ptr long) cfgmgr32.CM_Get_HW_Prof_FlagsA
@ stdcall CM_Get_HW_Prof_FlagsW(wstr long ptr long) cfgmgr32.CM_Get_HW_Prof_FlagsW
@ stdcall CM_Get_HW_Prof_Flags_ExA(str long ptr long ptr) cfgmgr32.CM_Get_HW_Prof_Flags_ExA
@ stdcall CM_Get_HW_Prof_Flags_ExW(wstr long ptr long ptr) cfgmgr32.CM_Get_HW_Prof_Flags_ExW
@ stdcall CM_Get_Hardware_Profile_InfoA(long ptr long) cfgmgr32.CM_Get_Hardware_Profile_InfoA
@ stdcall CM_Get_Hardware_Profile_InfoW(long ptr long) cfgmgr32.CM_Get_Hardware_Profile_InfoW
@ stdcall CM_Get_Hardware_Profile_Info_ExA(long ptr long ptr) cfgmgr32.CM_Get_Hardware_Profile_Info_ExA
@ stdcall CM_Get_Hardware_Profile_Info_ExW(long ptr long ptr) cfgmgr32.CM_Get_Hardware_Profile_Info_ExW
@ stdcall CM_Get_Log_Conf_Priority(ptr ptr long) cfgmgr32.CM_Get_Log_Conf_Priority
@ stdcall CM_Get_Log_Conf_Priority_Ex(ptr ptr long ptr) cfgmgr32.CM_Get_Log_Conf_Priority_Ex
@ stdcall CM_Get_Next_Log_Conf(ptr ptr long) cfgmgr32.CM_Get_Next_Log_Conf
@ stdcall CM_Get_Next_Log_Conf_Ex(ptr ptr long ptr) cfgmgr32.CM_Get_Next_Log_Conf_Ex
@ stdcall CM_Get_Next_Res_Des(ptr ptr long ptr long) cfgmgr32.CM_Get_Next_Res_Des
@ stdcall CM_Get_Next_Res_Des_Ex(ptr ptr long ptr long ptr) cfgmgr32.CM_Get_Next_Res_Des_Ex
@ stdcall CM_Get_Parent(ptr long long) cfgmgr32.CM_Get_Parent
@ stdcall CM_Get_Parent_Ex(ptr long long ptr) cfgmgr32.CM_Get_Parent_Ex
@ stdcall CM_Get_Res_Des_Data(ptr ptr long long) cfgmgr32.CM_Get_Res_Des_Data
@ stdcall CM_Get_Res_Des_Data_Ex(ptr ptr long long ptr) cfgmgr32.CM_Get_Res_Des_Data_Ex
@ stdcall CM_Get_Res_Des_Data_Size(ptr ptr long) cfgmgr32.CM_Get_Res_Des_Data_Size
@ stdcall CM_Get_Res_Des_Data_Size_Ex(ptr ptr long ptr) cfgmgr32.CM_Get_Res_Des_Data_Size_Ex
@ stdcall CM_Get_Sibling(ptr long long) cfgmgr32.CM_Get_Sibling
@ stdcall CM_Get_Sibling_Ex(ptr long long ptr) cfgmgr32.CM_Get_Sibling_Ex
@ stdcall CM_Get_Version() cfgmgr32.CM_Get_Version
@ stdcall CM_Get_Version_Ex(ptr) cfgmgr32.CM_Get_Version_Ex
@ stdcall CM_Intersect_Range_List(ptr ptr ptr long) cfgmgr32.CM_Intersect_Range_List
@ stdcall CM_Invert_Range_List(ptr ptr int64 long) cfgmgr32.CM_Invert_Range_List
@ stdcall CM_Is_Dock_Station_Present(ptr) cfgmgr32.CM_Is_Dock_Station_Present
@ stdcall CM_Locate_DevNodeA(ptr str long) cfgmgr32.CM_Locate_DevNodeA
@ stdcall CM_Locate_DevNodeW(ptr wstr long) cfgmgr32.CM_Locate_DevNodeW
@ stdcall CM_Locate_DevNode_ExA(ptr str long long) cfgmgr32.CM_Locate_DevNode_ExA
@ stdcall CM_Locate_DevNode_ExW(ptr wstr long long) cfgmgr32.CM_Locate_DevNode_ExW
@ stdcall CM_Merge_Range_List(ptr ptr ptr long) cfgmgr32.CM_Merge_Range_List
@ stdcall CM_Modify_Res_Des(ptr ptr long ptr long long) cfgmgr32.CM_Modify_Res_Des
@ stdcall CM_Modify_Res_Des_Ex(ptr ptr long ptr long long ptr) cfgmgr32.CM_Modify_Res_Des_Ex
@ stdcall CM_Move_DevNode(long long long) cfgmgr32.CM_Move_DevNode
@ stdcall CM_Move_DevNode_Ex(long long long ptr) cfgmgr32.CM_Move_DevNode_Ex
@ stdcall CM_Next_Range(ptr ptr ptr long) cfgmgr32.CM_Next_Range
@ stdcall CM_Open_Class_KeyA(ptr str long long ptr long) cfgmgr32.CM_Open_Class_KeyA
@ stdcall CM_Open_Class_KeyW(ptr wstr long long ptr long) cfgmgr32.CM_Open_Class_KeyW
@ stdcall CM_Open_Class_Key_ExA(ptr str long long ptr long ptr) cfgmgr32.CM_Open_Class_Key_ExA
@ stdcall CM_Open_Class_Key_ExW(ptr wstr long long ptr long ptr) cfgmgr32.CM_Open_Class_Key_ExW
@ stdcall CM_Open_DevNode_Key(long long long long ptr long) cfgmgr32.CM_Open_DevNode_Key
@ stdcall CM_Open_DevNode_Key_Ex(long long long long ptr long ptr) cfgmgr32.CM_Open_DevNode_Key_Ex
@ stdcall CM_Query_And_Remove_SubTreeA(long ptr ptr long long) cfgmgr32.CM_Query_And_Remove_SubTreeA
@ stdcall CM_Query_And_Remove_SubTreeW(long ptr ptr long long) cfgmgr32.CM_Query_And_Remove_SubTreeW
@ stdcall CM_Query_And_Remove_SubTree_ExA(long ptr ptr long long ptr) cfgmgr32.CM_Query_And_Remove_SubTree_ExA
@ stdcall CM_Query_And_Remove_SubTree_ExW(long ptr ptr long long ptr) cfgmgr32.CM_Query_And_Remove_SubTree_ExW
@ stdcall CM_Query_Arbitrator_Free_Data(ptr long long long long) cfgmgr32.CM_Query_Arbitrator_Free_Data
@ stdcall CM_Query_Arbitrator_Free_Data_Ex(ptr long long long long ptr) cfgmgr32.CM_Query_Arbitrator_Free_Data_Ex
@ stdcall CM_Query_Arbitrator_Free_Size(ptr long long long) cfgmgr32.CM_Query_Arbitrator_Free_Size
@ stdcall CM_Query_Arbitrator_Free_Size_Ex(ptr long long long ptr) cfgmgr32.CM_Query_Arbitrator_Free_Size_Ex
@ stdcall CM_Query_Remove_SubTree(long long) cfgmgr32.CM_Query_Remove_SubTree
@ stdcall CM_Query_Remove_SubTree_Ex(long long ptr) cfgmgr32.CM_Query_Remove_SubTree_Ex
@ stdcall CM_Reenumerate_DevNode(ptr long) cfgmgr32.CM_Reenumerate_DevNode
@ stdcall CM_Reenumerate_DevNode_Ex(ptr long ptr) cfgmgr32.CM_Reenumerate_DevNode_Ex
@ stdcall CM_Register_Device_Driver(long long) cfgmgr32.CM_Register_Device_Driver
@ stdcall CM_Register_Device_Driver_Ex(long long ptr) cfgmgr32.CM_Register_Device_Driver_Ex
@ stdcall CM_Register_Device_InterfaceA(long ptr str ptr ptr long) cfgmgr32.CM_Register_Device_InterfaceA
@ stdcall CM_Register_Device_InterfaceW(long ptr wstr ptr ptr long) cfgmgr32.CM_Register_Device_InterfaceW
@ stdcall CM_Register_Device_Interface_ExA(long ptr str ptr ptr long ptr) cfgmgr32.CM_Register_Device_Interface_ExA
@ stdcall CM_Register_Device_Interface_ExW(long ptr wstr ptr ptr long ptr) cfgmgr32.CM_Register_Device_Interface_ExW
@ stdcall CM_Remove_SubTree(long long) cfgmgr32.CM_Remove_SubTree
@ stdcall CM_Remove_SubTree_Ex(long long ptr) cfgmgr32.CM_Remove_SubTree_Ex
@ stub CM_Remove_Unmarked_Children
@ stub CM_Remove_Unmarked_Children_Ex
@ stdcall CM_Request_Device_EjectA(ptr ptr ptr long long) cfgmgr32.CM_Request_Device_EjectA
@ stdcall CM_Request_Device_EjectW(ptr ptr ptr long long) cfgmgr32.CM_Request_Device_EjectW
@ stdcall CM_Request_Eject_PC() cfgmgr32.CM_Request_Eject_PC
@ stub CM_Reset_Children_Marks
@ stub CM_Reset_Children_Marks_Ex
@ stdcall CM_Run_Detection(long) cfgmgr32.CM_Run_Detection
@ stdcall CM_Run_Detection_Ex(long ptr) cfgmgr32.CM_Run_Detection_Ex
@ stdcall CM_Set_Class_Registry_PropertyA(ptr long ptr long long ptr) cfgmgr32.CM_Set_Class_Registry_PropertyA
@ stdcall CM_Set_Class_Registry_PropertyW(ptr long ptr long long ptr) cfgmgr32.CM_Set_Class_Registry_PropertyW
@ stdcall CM_Set_DevNode_Problem(long long long) cfgmgr32.CM_Set_DevNode_Problem
@ stdcall CM_Set_DevNode_Problem_Ex(long long long ptr) cfgmgr32.CM_Set_DevNode_Problem_Ex
@ stdcall CM_Set_DevNode_Registry_PropertyA(long long ptr long long) cfgmgr32.CM_Set_DevNode_Registry_PropertyA
@ stdcall CM_Set_DevNode_Registry_PropertyW(long long ptr long long) cfgmgr32.CM_Set_DevNode_Registry_PropertyW
@ stdcall CM_Set_DevNode_Registry_Property_ExA(long long ptr long long ptr) cfgmgr32.CM_Set_DevNode_Registry_Property_ExA
@ stdcall CM_Set_DevNode_Registry_Property_ExW(long long ptr long long ptr) cfgmgr32.CM_Set_DevNode_Registry_Property_ExW
@ stdcall CM_Set_HW_Prof(long long) cfgmgr32.CM_Set_HW_Prof
@ stdcall CM_Set_HW_Prof_Ex(long long ptr) cfgmgr32.CM_Set_HW_Prof_Ex
@ stdcall CM_Set_HW_Prof_FlagsA(str long long long) cfgmgr32.CM_Set_HW_Prof_FlagsA
@ stdcall CM_Set_HW_Prof_FlagsW(wstr long long long) cfgmgr32.CM_Set_HW_Prof_FlagsW
@ stdcall CM_Set_HW_Prof_Flags_ExA(str long long long ptr) cfgmgr32.CM_Set_HW_Prof_Flags_ExA
@ stdcall CM_Set_HW_Prof_Flags_ExW(wstr long long long ptr) cfgmgr32.CM_Set_HW_Prof_Flags_ExW
@ stdcall CM_Setup_DevNode(long long) cfgmgr32.CM_Setup_DevNode
@ stdcall CM_Setup_DevNode_Ex(long long ptr) cfgmgr32.CM_Setup_DevNode_Ex
@ stdcall CM_Test_Range_Available(int64 int64 ptr long) cfgmgr32.CM_Test_Range_Available
@ stdcall CM_Uninstall_DevNode(long long) cfgmgr32.CM_Uninstall_DevNode
@ stdcall CM_Uninstall_DevNode_Ex(long long ptr) cfgmgr32.CM_Uninstall_DevNode_Ex
@ stdcall CM_Unregister_Device_InterfaceA(str long) cfgmgr32.CM_Unregister_Device_InterfaceA
@ stdcall CM_Unregister_Device_InterfaceW(wstr long) cfgmgr32.CM_Unregister_Device_InterfaceW
@ stdcall CM_Unregister_Device_Interface_ExA(str long ptr) cfgmgr32.CM_Unregister_Device_Interface_ExA
@ stdcall CM_Unregister_Device_Interface_ExW(wstr long ptr) cfgmgr32.CM_Unregister_Device_Interface_ExW
@ stdcall CaptureAndConvertAnsiArg(str ptr)
@ stdcall CaptureStringArg(wstr ptr)
@ stub CenterWindowRelativeToParent
@ stub ConcatenatePaths
@ stdcall DelayedMove(wstr wstr)
@ stub DelimStringToMultiSz
@ stub DestroyTextFileReadBuffer
@ stdcall DoesUserHavePrivilege(wstr)
@ stdcall DriverStoreAddDriverPackageA(ptr ptr ptr long ptr ptr)
@ stdcall DriverStoreAddDriverPackageW(ptr ptr ptr long ptr ptr)
@ stdcall DriverStoreDeleteDriverPackageA(ptr ptr ptr)
@ stdcall DriverStoreDeleteDriverPackageW(ptr ptr ptr)
@ stdcall DriverStoreEnumDriverPackageA(ptr ptr)
@ stdcall DriverStoreEnumDriverPackageW(ptr ptr)
@ stdcall DriverStoreFindDriverPackageA(ptr ptr ptr long ptr ptr ptr)
@ stdcall DriverStoreFindDriverPackageW(ptr ptr ptr long ptr ptr ptr)
@ stdcall DuplicateString(wstr)
@ stdcall EnablePrivilege(wstr long)
@ stdcall ExtensionPropSheetPageProc(ptr ptr long)
@ stdcall FileExists(wstr ptr)
@ stub FreeStringArray
@ stub GetCurrentDriverSigningPolicy
@ stub GetNewInfName
@ stub GetSetFileTimestamp
@ stub GetVersionInfoFromImage
@ stub InfIsFromOemLocation
@ stdcall InstallCatalog(str str ptr)
@ stdcall InstallHinfSection(long long str long) InstallHinfSectionA
@ stdcall InstallHinfSectionA(long long str long)
@ stdcall InstallHinfSectionW(long long wstr long)
@ stub InstallStop
@ stub InstallStopEx
@ stdcall IsUserAdmin()
@ stub LookUpStringInTable
@ stub MemoryInitialize
@ stdcall MultiByteToUnicode(str long)
@ stub MultiSzFromSearchControl
@ stdcall MyFree(ptr)
@ stub MyGetFileTitle
@ stdcall MyMalloc(long)
@ stdcall MyRealloc(ptr long)
@ stdcall OpenAndMapFileForRead(wstr ptr ptr ptr ptr)
@ stub OutOfMemory
@ stub QueryMultiSzValueToArray
@ stdcall QueryRegistryValue(long wstr ptr ptr ptr)
@ stub ReadAsciiOrUnicodeTextFile
@ stdcall RegistryDelnode(long long)
# Yes, Microsoft really misspelled this one!
@ stdcall RetreiveFileSecurity(wstr ptr)
@ stub RetrieveServiceConfig
@ stub SearchForInfFile
@ stub SetArrayToMultiSzValue
@ stdcall SetupAddInstallSectionToDiskSpaceListA(long long long str ptr long)
@ stdcall SetupAddInstallSectionToDiskSpaceListW(ptr ptr ptr wstr ptr long)
@ stdcall SetupAddSectionToDiskSpaceListA(ptr ptr ptr str long ptr long)
@ stdcall SetupAddSectionToDiskSpaceListW(ptr ptr ptr wstr long ptr long)
@ stdcall SetupAddToDiskSpaceListA(long str int64 long ptr long)
@ stdcall SetupAddToDiskSpaceListW(long wstr int64 long ptr long)
@ stdcall SetupAddToSourceListA(long str)
@ stdcall SetupAddToSourceListW(long wstr)
@ stdcall SetupAdjustDiskSpaceListA(ptr str int64 ptr long)
@ stdcall SetupAdjustDiskSpaceListW(ptr wstr int64 ptr long)
@ stdcall SetupCancelTemporarySourceList()
@ stdcall SetupCloseFileQueue(ptr)
@ stdcall SetupCloseInfFile(long)
@ stdcall SetupCloseLog()
@ stdcall SetupCommitFileQueue(long long ptr ptr) SetupCommitFileQueueW
@ stdcall SetupCommitFileQueueA(long long ptr ptr)
@ stdcall SetupCommitFileQueueW(long long ptr ptr)
@ stdcall SetupCopyErrorA(long str str str str str long long str long ptr)
@ stdcall SetupCopyErrorW(long wstr wstr wstr wstr wstr long long wstr long ptr)
@ stdcall SetupCopyOEMInfA(str str long long ptr long ptr ptr)
@ stdcall SetupCopyOEMInfW(wstr wstr long long ptr long ptr ptr)
@ stdcall SetupCreateDiskSpaceListA(ptr long long)
@ stdcall SetupCreateDiskSpaceListW(ptr long long)
@ stdcall SetupDecompressOrCopyFileA(str str ptr)
@ stdcall SetupDecompressOrCopyFileW(wstr wstr ptr)
@ stdcall SetupDefaultQueueCallback(ptr long long long) SetupDefaultQueueCallbackA
@ stdcall SetupDefaultQueueCallbackA(ptr long long long)
@ stdcall SetupDefaultQueueCallbackW(ptr long long long)
@ stdcall SetupDeleteErrorA(long str str long long)
@ stdcall SetupDeleteErrorW(long wstr wstr long long)
@ stdcall SetupDestroyDiskSpaceList(long)
@ stdcall SetupDiAskForOEMDisk(ptr ptr)
@ stdcall SetupDiBuildClassInfoList(long ptr long ptr)
@ stdcall SetupDiBuildClassInfoListExA(long ptr long ptr str ptr)
@ stdcall SetupDiBuildClassInfoListExW(long ptr long ptr wstr ptr)
@ stdcall SetupDiBuildDriverInfoList(ptr ptr long)
@ stdcall SetupDiCallClassInstaller(long ptr ptr)
@ stdcall SetupDiCancelDriverInfoSearch(ptr)
@ stdcall SetupDiChangeState(ptr ptr)
@ stdcall SetupDiClassGuidsFromNameA(str ptr long ptr)
@ stdcall SetupDiClassGuidsFromNameExA(str ptr long ptr str ptr)
@ stdcall SetupDiClassGuidsFromNameExW(wstr ptr long ptr wstr ptr)
@ stdcall SetupDiClassGuidsFromNameW(wstr ptr long ptr)
@ stdcall SetupDiClassNameFromGuidA(ptr str long ptr)
@ stdcall SetupDiClassNameFromGuidExA(ptr str long ptr str ptr)
@ stdcall SetupDiClassNameFromGuidExW(ptr wstr long ptr wstr ptr)
@ stdcall SetupDiClassNameFromGuidW(ptr wstr long ptr)
@ stdcall SetupDiCreateDevRegKeyA(ptr ptr long long long ptr str)
@ stdcall SetupDiCreateDevRegKeyW(ptr ptr long long long ptr wstr)
@ stdcall SetupDiCreateDeviceInfoA(long str ptr str long long ptr)
@ stdcall SetupDiCreateDeviceInfoList(ptr ptr)
@ stdcall SetupDiCreateDeviceInfoListExA(ptr long str ptr)
@ stdcall SetupDiCreateDeviceInfoListExW(ptr long wstr ptr)
@ stdcall SetupDiCreateDeviceInfoW(long wstr ptr wstr long long ptr)
@ stdcall SetupDiCreateDeviceInterfaceA(ptr ptr ptr str long ptr)
@ stdcall SetupDiCreateDeviceInterfaceW(ptr ptr ptr wstr long ptr)
@ stdcall SetupDiCreateDeviceInterfaceRegKeyA(ptr ptr long long ptr str)
@ stdcall SetupDiCreateDeviceInterfaceRegKeyW(ptr ptr long long ptr wstr)
@ stdcall SetupDiDeleteDevRegKey(ptr ptr long long long)
@ stdcall SetupDiDeleteDeviceInfo(ptr ptr)
@ stdcall SetupDiDeleteDeviceInterfaceData(ptr ptr)
@ stdcall SetupDiDeleteDeviceInterfaceRegKey(ptr ptr long)
@ stub SetupDiDeleteDeviceRegKey
@ stdcall SetupDiDestroyClassImageList(ptr)
@ stdcall SetupDiDestroyDeviceInfoList(long)
@ stdcall SetupDiDestroyDriverInfoList(ptr ptr long)
@ stdcall SetupDiDrawMiniIcon(ptr int128 long long)
@ stdcall SetupDiEnumDeviceInfo(long long ptr)
@ stdcall SetupDiEnumDeviceInterfaces(long ptr ptr long ptr)
@ stdcall SetupDiEnumDriverInfoA(ptr ptr long long ptr)
@ stdcall SetupDiEnumDriverInfoW(ptr ptr long long ptr)
@ stdcall SetupDiGetActualSectionToInstallA(long str ptr long ptr ptr)
@ stdcall SetupDiGetActualSectionToInstallExA(long str ptr ptr long ptr ptr ptr)
@ stdcall SetupDiGetActualSectionToInstallExW(long wstr ptr ptr long ptr ptr ptr)
@ stdcall SetupDiGetActualSectionToInstallW(long wstr ptr long ptr ptr)
@ stdcall SetupDiGetClassBitmapIndex(ptr ptr)
@ stdcall SetupDiGetClassDescriptionA(ptr str long ptr)
@ stdcall SetupDiGetClassDescriptionExA(ptr str long ptr str ptr)
@ stdcall SetupDiGetClassDescriptionExW(ptr wstr long ptr wstr ptr)
@ stdcall SetupDiGetClassDescriptionW(ptr wstr long ptr)
@ stdcall SetupDiGetClassDevPropertySheetsA(ptr ptr ptr long ptr long)
@ stdcall SetupDiGetClassDevPropertySheetsW(ptr ptr ptr long ptr long)
@ stdcall SetupDiGetClassDevsA(ptr str long long)
@ stdcall SetupDiGetClassDevsExA(ptr str ptr long ptr str ptr)
@ stdcall SetupDiGetClassDevsExW(ptr wstr ptr long ptr wstr ptr)
@ stdcall SetupDiGetClassDevsW(ptr wstr long long)
@ stdcall SetupDiGetClassImageIndex(ptr ptr ptr)
@ stdcall SetupDiGetClassImageList(ptr)
@ stdcall SetupDiGetClassImageListExA(ptr str ptr)
@ stdcall SetupDiGetClassImageListExW(ptr wstr ptr)
@ stdcall SetupDiGetClassInstallParamsA(ptr ptr ptr long ptr)
@ stdcall SetupDiGetClassInstallParamsW(ptr ptr ptr long ptr)
@ stdcall SetupDiGetClassRegistryPropertyW(ptr long ptr ptr long ptr wstr ptr)
@ stdcall SetupDiGetCustomDevicePropertyA(ptr ptr str long ptr ptr long ptr)
@ stdcall SetupDiGetCustomDevicePropertyW(ptr ptr wstr long ptr ptr long ptr)
@ stdcall SetupDiGetDeviceInfoListClass(ptr ptr)
@ stdcall SetupDiGetDeviceInfoListDetailA(ptr ptr)
@ stdcall SetupDiGetDeviceInfoListDetailW(ptr ptr)
@ stdcall SetupDiGetDeviceInstallParamsA(ptr ptr ptr)
@ stdcall SetupDiGetDeviceInstallParamsW(ptr ptr ptr)
@ stdcall SetupDiGetDeviceInstanceIdA(ptr ptr ptr long ptr)
@ stdcall SetupDiGetDeviceInstanceIdW(ptr ptr ptr long ptr)
@ stdcall SetupDiGetDeviceInterfaceAlias(ptr ptr ptr ptr)
@ stdcall SetupDiGetDeviceInterfaceDetailA(long ptr ptr long ptr ptr)
@ stdcall SetupDiGetDeviceInterfaceDetailW(long ptr ptr long ptr ptr)
@ stdcall SetupDiGetDeviceInterfacePropertyKeys(ptr ptr ptr long ptr long)
@ stdcall SetupDiGetDeviceInterfacePropertyW(ptr ptr ptr ptr ptr long ptr long)
@ stdcall SetupDiGetDevicePropertyKeys(ptr ptr ptr long ptr long)
@ stdcall SetupDiGetDevicePropertyW(ptr ptr ptr ptr ptr long ptr long)
@ stdcall SetupDiGetDeviceRegistryPropertyA(long ptr long ptr ptr long ptr)
@ stdcall SetupDiGetDeviceRegistryPropertyW(long ptr long ptr ptr long ptr)
@ stdcall SetupDiGetDriverInfoDetailA(ptr ptr ptr ptr long ptr)
@ stdcall SetupDiGetDriverInfoDetailW(ptr ptr ptr ptr long ptr)
@ stdcall SetupDiGetDriverInstallParamsA(ptr ptr ptr ptr)
@ stdcall SetupDiGetDriverInstallParamsW(ptr ptr ptr ptr)
@ stdcall SetupDiGetHwProfileFriendlyNameA(long ptr long ptr)
@ stdcall SetupDiGetHwProfileFriendlyNameExA(long ptr long ptr str ptr)
@ stdcall SetupDiGetHwProfileFriendlyNameExW(long ptr long ptr wstr ptr)
@ stdcall SetupDiGetHwProfileFriendlyNameW(long ptr long ptr)
@ stdcall SetupDiGetHwProfileList(ptr long ptr ptr)
@ stdcall SetupDiGetHwProfileListExA(ptr long ptr ptr str ptr)
@ stdcall SetupDiGetHwProfileListExW(ptr long ptr ptr wstr ptr)
@ stdcall SetupDiGetINFClassA(str ptr ptr long ptr)
@ stdcall SetupDiGetINFClassW(wstr ptr ptr long ptr)
@ stdcall SetupDiGetSelectedDevice(ptr ptr)
@ stdcall SetupDiGetSelectedDriverA(ptr ptr ptr)
@ stdcall SetupDiGetSelectedDriverW(ptr ptr ptr)
@ stdcall SetupDiGetWizardPage(ptr ptr ptr long long)
@ stdcall SetupDiInstallClassA(long str long ptr)
@ stdcall SetupDiInstallClassExA(ptr str long ptr ptr ptr ptr)
@ stdcall SetupDiInstallClassExW(ptr wstr long ptr ptr ptr ptr)
@ stdcall SetupDiInstallClassW(long wstr long ptr)
@ stdcall SetupDiInstallDevice(ptr ptr)
@ stdcall SetupDiInstallDeviceInterfaces(ptr ptr)
@ stdcall SetupDiInstallDriverFiles(ptr ptr)
@ stdcall SetupDiLoadClassIcon(ptr ptr ptr)
@ stdcall SetupDiMoveDuplicateDevice(ptr ptr)
@ stdcall SetupDiOpenClassRegKey(ptr long)
@ stdcall SetupDiOpenClassRegKeyExA(ptr long long str ptr)
@ stdcall SetupDiOpenClassRegKeyExW(ptr long long wstr ptr)
@ stdcall SetupDiOpenDevRegKey(ptr ptr long long long long)
@ stdcall SetupDiOpenDeviceInfoA(ptr str ptr long ptr)
@ stdcall SetupDiOpenDeviceInfoW(ptr wstr ptr long ptr)
@ stdcall SetupDiOpenDeviceInterfaceA(ptr str long ptr)
@ stdcall SetupDiOpenDeviceInterfaceRegKey(ptr ptr long long)
@ stdcall SetupDiOpenDeviceInterfaceW(ptr wstr long ptr)
@ stdcall SetupDiRegisterCoDeviceInstallers(ptr ptr)
@ stdcall SetupDiRegisterDeviceInfo(ptr ptr long ptr ptr ptr)
@ stdcall SetupDiRemoveDevice(ptr ptr)
@ stdcall SetupDiRemoveDeviceInterface(ptr ptr)
@ stdcall SetupDiSelectBestCompatDrv(ptr ptr)
@ stdcall SetupDiSelectDevice(ptr ptr)
@ stdcall SetupDiSelectOEMDrv(ptr ptr ptr)
@ stdcall SetupDiSetClassInstallParamsA(ptr ptr ptr long)
@ stdcall SetupDiSetClassInstallParamsW(ptr ptr ptr long)
@ stdcall SetupDiSetDeviceInstallParamsA(ptr ptr ptr)
@ stdcall SetupDiSetDeviceInstallParamsW(ptr ptr ptr)
@ stdcall SetupDiSetDeviceInterfacePropertyW(ptr ptr ptr long ptr long long)
@ stdcall SetupDiSetDevicePropertyW(ptr ptr ptr long ptr long long)
@ stdcall SetupDiSetDeviceRegistryPropertyA(ptr ptr long ptr long)
@ stdcall SetupDiSetDeviceRegistryPropertyW(ptr ptr long ptr long)
@ stdcall SetupDiSetDriverInstallParamsA(ptr ptr ptr ptr)
@ stdcall SetupDiSetDriverInstallParamsW(ptr ptr ptr ptr)
@ stdcall SetupDiSetSelectedDevice(ptr ptr)
@ stdcall SetupDiSetSelectedDriverA(ptr ptr ptr)
@ stdcall SetupDiSetSelectedDriverW(ptr ptr ptr)
@ stdcall SetupDiUnremoveDevice(ptr ptr)
@ stdcall SetupDuplicateDiskSpaceListA(ptr ptr long long)
@ stdcall SetupDuplicateDiskSpaceListW(ptr ptr long long)
@ stdcall SetupEnumInfSectionsA(long long ptr long ptr)
@ stdcall SetupEnumInfSectionsW(long long ptr long ptr)
@ stdcall SetupFindFirstLineA(long str str ptr)
@ stdcall SetupFindFirstLineW(long wstr wstr ptr)
@ stdcall SetupFindNextLine(ptr ptr)
@ stdcall SetupFindNextMatchLineA(ptr str ptr)
@ stdcall SetupFindNextMatchLineW(ptr wstr ptr)
@ stdcall SetupFreeSourceListA(ptr long)
@ stdcall SetupFreeSourceListW(ptr long)
@ stdcall SetupGetBackupInformationA(ptr ptr)
@ stdcall SetupGetBackupInformationW(ptr ptr)
@ stdcall SetupGetBinaryField(ptr long ptr long ptr)
@ stdcall SetupGetFieldCount(ptr)
@ stdcall SetupGetFileCompressionInfoA(str ptr ptr ptr ptr)
@ stdcall SetupGetFileCompressionInfoExA(str ptr long ptr ptr ptr ptr)
@ stdcall SetupGetFileCompressionInfoExW(wstr ptr long ptr ptr ptr ptr)
@ stdcall SetupGetFileCompressionInfoW(wstr ptr ptr ptr ptr)
@ stdcall SetupGetFileQueueCount(long long ptr)
@ stdcall SetupGetFileQueueFlags(long ptr)
@ stdcall SetupGetInfDriverStoreLocationW(wstr ptr wstr ptr long ptr)
@ stdcall SetupGetInfFileListA(str long ptr long ptr)
@ stdcall SetupGetInfFileListW(wstr long ptr long ptr)
@ stdcall SetupGetInfInformationA(ptr long ptr long ptr)
@ stdcall SetupGetInfInformationW(ptr long ptr long ptr)
@ stdcall SetupGetInfSections(ptr ptr long ptr)
@ stdcall SetupGetIntField(ptr long ptr)
@ stdcall SetupGetLineByIndexA(long str long ptr)
@ stdcall SetupGetLineByIndexW(long wstr long ptr)
@ stdcall SetupGetLineCountA(long str)
@ stdcall SetupGetLineCountW(long wstr)
@ stdcall SetupGetLineTextA(ptr long str str ptr long ptr)
@ stdcall SetupGetLineTextW(ptr long wstr wstr ptr long ptr)
@ stdcall SetupGetMultiSzFieldA(ptr long ptr long ptr)
@ stdcall SetupGetMultiSzFieldW(ptr long ptr long ptr)
@ stdcall SetupGetNonInteractiveMode()
@ stdcall SetupGetSourceFileLocationA(ptr ptr str ptr ptr long ptr)
@ stdcall SetupGetSourceFileLocationW(ptr ptr wstr ptr ptr long ptr)
@ stdcall SetupGetSourceFileSizeA(ptr ptr str str ptr long)
@ stdcall SetupGetSourceFileSizeW(ptr ptr wstr wstr ptr long)
@ stdcall SetupGetSourceInfoA(ptr long long ptr long ptr)
@ stdcall SetupGetSourceInfoW(ptr long long ptr long ptr)
@ stdcall SetupGetStringFieldA(ptr long ptr long ptr)
@ stdcall SetupGetStringFieldW(ptr long ptr long ptr)
@ stdcall SetupGetTargetPathA(ptr ptr str ptr long ptr)
@ stdcall SetupGetTargetPathW(ptr ptr wstr ptr long ptr)
@ stdcall SetupInitDefaultQueueCallback(long)
@ stdcall SetupInitDefaultQueueCallbackEx(long long long long ptr)
@ stdcall SetupInitializeFileLogA (str long)
@ stdcall SetupInitializeFileLogW (wstr long)
@ stdcall SetupInstallFileA(ptr ptr str str str long ptr ptr)
@ stdcall SetupInstallFileExA(ptr ptr str str str long ptr ptr ptr)
@ stdcall SetupInstallFileExW(ptr ptr wstr wstr wstr long ptr ptr ptr)
@ stdcall SetupInstallFileW(ptr ptr wstr wstr wstr long ptr ptr)
@ stdcall SetupInstallFilesFromInfSectionA(long long long str str long)
@ stdcall SetupInstallFilesFromInfSectionW(long long long wstr wstr long)
@ stdcall SetupInstallFromInfSectionA(long long str long long str long ptr ptr long ptr)
@ stdcall SetupInstallFromInfSectionW(long long wstr long long wstr long ptr ptr long ptr)
@ stdcall SetupInstallServicesFromInfSectionA(long str long)
@ stdcall SetupInstallServicesFromInfSectionExA(ptr str long ptr ptr ptr ptr)
@ stdcall SetupInstallServicesFromInfSectionExW(ptr wstr long ptr ptr ptr ptr)
@ stdcall SetupInstallServicesFromInfSectionW(long wstr long)
@ stdcall SetupIterateCabinetA(str long ptr ptr)
@ stdcall SetupIterateCabinetW(wstr long ptr ptr)
@ stdcall SetupLogErrorA(str long)
@ stdcall SetupLogErrorW(wstr long)
@ stdcall SetupLogFileA(ptr str str str long str str str long)
@ stdcall SetupLogFileW(ptr wstr wstr wstr long wstr wstr wstr long)
@ stdcall SetupOpenAppendInfFileA(str long ptr)
@ stdcall SetupOpenAppendInfFileW(wstr long ptr)
@ stdcall SetupOpenFileQueue()
@ stdcall SetupOpenInfFileA(str str long ptr)
@ stdcall SetupOpenInfFileW(wstr wstr long ptr)
@ stdcall SetupOpenLog(long)
@ stdcall SetupOpenMasterInf()
@ stdcall SetupPromptForDiskA(ptr str str str str str long ptr long ptr)
@ stdcall SetupPromptForDiskW(ptr wstr wstr wstr wstr wstr long ptr long ptr)
@ stdcall SetupPromptReboot(ptr ptr long)
@ stdcall SetupQueryDrivesInDiskSpaceListA(ptr ptr long ptr)
@ stdcall SetupQueryDrivesInDiskSpaceListW(ptr ptr long ptr)
@ stdcall SetupQueryFileLogA(ptr str str long ptr long ptr)
@ stdcall SetupQueryFileLogW(ptr wstr wstr long ptr long ptr)
@ stdcall SetupQueryInfFileInformationA(ptr long str long ptr)
@ stdcall SetupQueryInfFileInformationW(ptr long wstr long ptr)
@ stdcall SetupQueryInfOriginalFileInformationA(ptr long ptr ptr)
@ stdcall SetupQueryInfOriginalFileInformationW(ptr long ptr ptr)
@ stdcall SetupQueryInfVersionInformationA(ptr long str ptr long ptr)
@ stdcall SetupQueryInfVersionInformationW(ptr long wstr ptr long ptr)
@ stdcall SetupQuerySourceListA(long ptr ptr)
@ stdcall SetupQuerySourceListW(long ptr ptr)
@ stdcall SetupQuerySpaceRequiredOnDriveA(long str ptr ptr long)
@ stdcall SetupQuerySpaceRequiredOnDriveW(long wstr ptr ptr long)
@ stdcall SetupQueueCopyA(long str str str str str str str long)
@ stdcall SetupQueueCopyIndirectA(ptr)
@ stdcall SetupQueueCopyIndirectW(ptr)
@ stdcall SetupQueueCopySectionA(long str long long str long)
@ stdcall SetupQueueCopySectionW(long wstr long long wstr long)
@ stdcall SetupQueueCopyW(long wstr wstr wstr wstr wstr wstr wstr long)
@ stdcall SetupQueueDefaultCopyA(long long str str str long)
@ stdcall SetupQueueDefaultCopyW(long long wstr wstr wstr long)
@ stdcall SetupQueueDeleteA(long str str)
@ stdcall SetupQueueDeleteSectionA(long long long str)
@ stdcall SetupQueueDeleteSectionW(long long long wstr)
@ stdcall SetupQueueDeleteW(long wstr wstr)
@ stdcall SetupQueueRenameA(long str str str str)
@ stdcall SetupQueueRenameSectionA(long long long str)
@ stdcall SetupQueueRenameSectionW(long long long wstr)
@ stdcall SetupQueueRenameW(long wstr wstr wstr wstr)
@ stdcall SetupRemoveFileLogEntryA(ptr str str)
@ stdcall SetupRemoveFileLogEntryW(ptr wstr wstr)
@ stdcall SetupRemoveFromDiskSpaceListA(ptr str long ptr long)
@ stdcall SetupRemoveFromDiskSpaceListW(ptr wstr long ptr long)
@ stdcall SetupRemoveFromSourceListA(long str)
@ stdcall SetupRemoveFromSourceListW(long wstr)
@ stdcall SetupRemoveInstallSectionFromDiskSpaceListA(ptr ptr ptr str ptr long)
@ stdcall SetupRemoveInstallSectionFromDiskSpaceListW(ptr ptr ptr wstr ptr long)
@ stdcall SetupRemoveSectionFromDiskSpaceListA(ptr ptr ptr str long ptr long)
@ stdcall SetupRemoveSectionFromDiskSpaceListW(ptr ptr ptr wstr long ptr long)
@ stdcall SetupRenameErrorA(long str str str long long)
@ stdcall SetupRenameErrorW(long wstr wstr wstr long long)
@ stdcall SetupScanFileQueue(ptr long ptr ptr ptr ptr) SetupScanFileQueueA
@ stdcall SetupScanFileQueueA(long long long ptr ptr ptr)
@ stdcall SetupScanFileQueueW(long long long ptr ptr ptr)
@ stdcall SetupSetDirectoryIdA(long long str)
@ stdcall SetupSetDirectoryIdExA(ptr long str long long ptr)
@ stdcall SetupSetDirectoryIdExW(ptr long wstr long long ptr)
@ stdcall SetupSetDirectoryIdW(long long wstr)
@ stdcall SetupSetFileQueueAlternatePlatformA(ptr ptr str)
@ stdcall SetupSetFileQueueAlternatePlatformW(ptr ptr wstr)
@ stdcall SetupSetFileQueueFlags(long long long)
@ stdcall SetupSetNonInteractiveMode(long)
@ stdcall SetupSetPlatformPathOverrideA(str)
@ stdcall SetupSetPlatformPathOverrideW(wstr)
@ stdcall SetupSetSourceListA(long ptr long)
@ stdcall SetupSetSourceListW(long ptr long)
@ stdcall SetupTermDefaultQueueCallback(ptr)
@ stdcall SetupTerminateFileLog(long)
@ stdcall SetupUninstallOEMInfA(str long ptr)
@ stdcall SetupUninstallOEMInfW(wstr long ptr)
@ stub ShouldDeviceBeExcluded
@ stdcall StampFileSecurity(wstr ptr)
@ stdcall StringTableAddString(ptr wstr long)
@ stdcall StringTableAddStringEx(ptr wstr long ptr long)
@ stdcall StringTableDestroy(ptr)
@ stdcall StringTableDuplicate(ptr)
@ stdcall StringTableEnum(ptr ptr long ptr long)
@ stdcall StringTableGetExtraData(ptr long ptr long)
@ stdcall StringTableInitialize()
@ stdcall StringTableInitializeEx(long long)
@ stdcall StringTableLookUpString(ptr wstr long)
@ stdcall StringTableLookUpStringEx(ptr wstr long ptr long)
@ stdcall StringTableSetExtraData(ptr long ptr long)
@ stdcall StringTableStringFromId(ptr long)
@ stdcall StringTableStringFromIdEx(ptr long ptr ptr)
@ stdcall StringTableTrim(ptr)
@ stdcall TakeOwnershipOfFile(wstr)
@ stdcall UnicodeToMultiByte(wstr long)
@ stdcall UnmapAndCloseFile(long long ptr)
@ stdcall VerifyCatalogFile(wstr)
@ stub VerifyFile
@ stdcall pSetupAccessRunOnceNodeList()
@ stdcall pSetupAddMiniIconToList(ptr ptr)
@ stdcall pSetupAddTagToGroupOrderListEntry(wstr long long)
@ stub pSetupAppendStringToMultiSz
@ stdcall pSetupDestroyRunOnceNodeList()
@ stub pSetupDirectoryIdToPath
@ stdcall pSetupFree(ptr) MyFree
@ stdcall pSetupGetField(ptr long)
@ stdcall pSetupGetGlobalFlags()
@ stub pSetupGetOsLoaderDriveAndPath
@ stdcall pSetupGetQueueFlags(ptr)
@ stub pSetupGetVersionDatum
@ stdcall pSetupGuidFromString(wstr ptr)
@ stdcall pSetupIsGuidNull(ptr)
@ stdcall pSetupInstallCatalog(wstr wstr ptr)
@ stdcall pSetupIsUserAdmin() IsUserAdmin
@ stdcall pSetupMakeSurePathExists(wstr)
@ stdcall pSetupMalloc(long) MyMalloc
@ stdcall pSetupRealloc(ptr long) MyRealloc
@ stdcall pSetupSetGlobalFlags(long)
@ stdcall pSetupSetQueueFlags(ptr long)
@ stub pSetupSetSystemSourceFlags
@ stdcall pSetupStringFromGuid(ptr ptr long)
@ stdcall pSetupStringTableAddString(ptr wstr long) StringTableAddString
@ stdcall pSetupStringTableAddStringEx(ptr wstr long ptr long) StringTableAddStringEx
@ stdcall pSetupStringTableDestroy(ptr) StringTableDestroy
@ stdcall pSetupStringTableDuplicate(ptr) StringTableDuplicate
@ stdcall pSetupStringTableEnum(ptr ptr long ptr long) StringTableEnum
@ stdcall pSetupStringTableGetExtraData(ptr long ptr long) StringTableGetExtraData
@ stdcall pSetupStringTableInitialize() StringTableInitialize
@ stdcall pSetupStringTableInitializeEx(long long) StringTableInitializeEx
@ stdcall pSetupStringTableLookUpString(ptr wstr long) StringTableLookUpString
@ stdcall pSetupStringTableLookUpStringEx(ptr wstr long ptr ptr) StringTableLookUpStringEx
@ stdcall pSetupStringTableSetExtraData(ptr long ptr long) StringTableSetExtraData
@ stdcall pSetupVerifyCatalogFile(wstr) VerifyCatalogFile
@ stdcall pSetupVerifyQueuedCatalogs(ptr)
@ stdcall CMP_GetBlockedDriverInfo(ptr ptr long ptr) cfgmgr32.CMP_GetBlockedDriverInfo
@ stdcall CMP_GetServerSideDeviceInstallFlags(ptr long ptr) cfgmgr32.CMP_GetServerSideDeviceInstallFlags
@ stdcall CMP_WaitServicesAvailable(ptr) cfgmgr32.CMP_WaitServicesAvailable
@ stdcall CM_Delete_Device_Interface_KeyA(str long) cfgmgr32.CM_Delete_Device_Interface_KeyA
@ stdcall CM_Delete_Device_Interface_KeyW(wstr long) cfgmgr32.CM_Delete_Device_Interface_KeyW
@ stdcall CM_Delete_Device_Interface_Key_ExA(str long ptr) cfgmgr32.CM_Delete_Device_Interface_Key_ExA
@ stdcall CM_Delete_Device_Interface_Key_ExW(wstr long ptr) cfgmgr32.CM_Delete_Device_Interface_Key_ExW
@ stdcall CM_Free_Resource_Conflict_Handle(ptr) cfgmgr32.CM_Free_Resource_Conflict_Handle
@ stdcall CM_Get_DevNode_Custom_PropertyA(long str ptr ptr ptr long) cfgmgr32.CM_Get_DevNode_Custom_PropertyA
@ stdcall CM_Get_DevNode_Custom_PropertyW(long wstr ptr ptr ptr long) cfgmgr32.CM_Get_DevNode_Custom_PropertyW
@ stdcall CM_Get_DevNode_Custom_Property_ExA(long str ptr ptr ptr long ptr) cfgmgr32.CM_Get_DevNode_Custom_Property_ExA
@ stdcall CM_Get_DevNode_Custom_Property_ExW(long wstr ptr ptr ptr long ptr) cfgmgr32.CM_Get_DevNode_Custom_Property_ExW
@ stdcall CM_Get_Resource_Conflict_Count(ptr ptr) cfgmgr32.CM_Get_Resource_Conflict_Count
@ stdcall CM_Get_Resource_Conflict_DetailsA(ptr long ptr) cfgmgr32.CM_Get_Resource_Conflict_DetailsA
@ stdcall CM_Get_Resource_Conflict_DetailsW(ptr long ptr) cfgmgr32.CM_Get_Resource_Conflict_DetailsW
@ stdcall CM_Install_DevNodeW(long wstr long) cfgmgr32.CM_Install_DevNodeW
@ stdcall CM_Install_DevNode_ExW(long wstr long ptr) cfgmgr32.CM_Install_DevNode_ExW
@ stdcall CM_Is_Dock_Station_Present_Ex(ptr ptr) cfgmgr32.CM_Is_Dock_Station_Present_Ex
@ stdcall CM_Is_Version_Available(long) cfgmgr32.CM_Is_Version_Available
@ stdcall CM_Is_Version_Available_Ex(long ptr) cfgmgr32.CM_Is_Version_Available_Ex
@ stdcall CM_Open_Device_Interface_KeyA(str long long ptr long) cfgmgr32.CM_Open_Device_Interface_KeyA
@ stdcall CM_Open_Device_Interface_KeyW(wstr long long ptr long) cfgmgr32.CM_Open_Device_Interface_KeyW
@ stdcall CM_Open_Device_Interface_Key_ExA(str long long ptr long ptr) cfgmgr32.CM_Open_Device_Interface_Key_ExA
@ stdcall CM_Open_Device_Interface_Key_ExW(wstr long long ptr long ptr) cfgmgr32.CM_Open_Device_Interface_Key_ExW
@ stdcall CM_Query_Resource_Conflict_List(ptr long long ptr long long ptr) cfgmgr32.CM_Query_Resource_Conflict_List
@ stdcall CM_Request_Device_Eject_ExA(long ptr ptr long long ptr) cfgmgr32.CM_Request_Device_Eject_ExA
@ stdcall CM_Request_Device_Eject_ExW(long ptr ptr long long ptr) cfgmgr32.CM_Request_Device_Eject_ExW
@ stdcall CM_Request_Eject_PC_Ex(ptr) cfgmgr32.CM_Request_Eject_PC_Ex
@ stdcall SetupDiGetClassPropertyExW(ptr ptr ptr ptr long ptr long wstr ptr)
@ stdcall SetupDiGetClassPropertyKeys(ptr ptr long ptr long)
@ stdcall SetupDiGetClassPropertyKeysExW(ptr ptr long ptr long wstr ptr)
@ stdcall SetupDiGetClassPropertyW(ptr ptr ptr ptr long ptr long)
@ stdcall SetupDiGetClassRegistryPropertyA(ptr long ptr ptr long ptr str ptr)
@ stdcall SetupDiSetClassPropertyExW(ptr ptr long ptr long long wstr ptr)
@ stdcall SetupDiSetClassPropertyW(ptr ptr long ptr long long)
@ stdcall SetupDiSetClassRegistryPropertyA(ptr long ptr long str ptr)
@ stdcall SetupDiSetClassRegistryPropertyW(ptr long ptr long wstr ptr)
@ stdcall pSetupConcatenatePaths(ptr wstr long ptr)
@ stdcall pSetupDuplicateString(wstr)
@ stdcall pSetupGetFileTitle(wstr)
@ stdcall pSetupMultiByteToUnicode(str long)
@ stdcall pSetupUnicodeToMultiByte(wstr long)
@ stdcall CM_Add_Driver_PackageW(wstr wstr wstr long long ptr long ptr ptr ptr) cfgmgr32.CM_Add_Driver_PackageW
@ stdcall CM_Apply_PowerScheme() cfgmgr32.CM_Apply_PowerScheme
@ stdcall CM_Delete_Driver_PackageW(wstr wstr wstr long ptr ptr) cfgmgr32.CM_Delete_Driver_PackageW
@ stdcall CM_Delete_PowerScheme(ptr ptr) cfgmgr32.CM_Delete_PowerScheme
@ stdcall CM_Duplicate_PowerScheme(ptr ptr ptr) cfgmgr32.CM_Duplicate_PowerScheme
@ stdcall CM_Import_PowerScheme(ptr wstr ptr) cfgmgr32.CM_Import_PowerScheme
@ stdcall CM_RestoreAll_DefaultPowerSchemes(ptr) cfgmgr32.CM_RestoreAll_DefaultPowerSchemes
@ stdcall CM_Restore_DefaultPowerScheme(ptr ptr) cfgmgr32.CM_Restore_DefaultPowerScheme
@ stdcall CM_Set_ActiveScheme(ptr ptr) cfgmgr32.CM_Set_ActiveScheme
@ stdcall CM_Write_UserPowerKey(ptr ptr ptr long long long ptr long) cfgmgr32.CM_Write_UserPowerKey
@ stdcall PnpEnumDrpFile(ptr ptr)
@ stdcall PnpIsFileAclIntact(wstr ptr)
@ stdcall PnpIsFileContentIntact(wstr ptr)
@ stdcall PnpIsFilePnpDriver(wstr ptr)
@ stdcall PnpRepairWindowsProtectedDriver(wstr)
@ stdcall SetupBackupErrorA(ptr str str str long long)
@ stdcall SetupBackupErrorW(ptr wstr wstr wstr long long)
@ stdcall SetupConfigureWmiFromInfSectionA(ptr str long)
@ stdcall SetupConfigureWmiFromInfSectionW(ptr wstr long)
@ stdcall SetupDiApplyPowerScheme()
@ stdcall SetupDiGetActualModelsSectionA(ptr ptr ptr long ptr ptr)
@ stdcall SetupDiGetActualModelsSectionW(ptr ptr ptr long ptr ptr)
@ stdcall SetupDiLoadDeviceIcon(ptr ptr long long long ptr)
@ stdcall SetupDiReportAdditionalSoftwareRequested(ptr ptr long)
@ stdcall SetupDiReportDeviceInstallError(ptr ptr long wstr wstr long)
@ stdcall SetupDiReportDriverNotFoundError(ptr ptr long)
@ stdcall SetupDiReportDriverPackageImportationError(wstr long long)
@ stdcall SetupDiReportGenericDriverInstalled(ptr ptr long)
@ stdcall SetupDiReportPnPDeviceProblem(ptr ptr long long)
@ stdcall SetupDiRestartDevices(ptr ptr)
@ stdcall SetupDiSetDeviceInterfaceDefault(ptr ptr long ptr)
@ stdcall SetupEnumPublishedInfA(ptr ptr)
@ stdcall SetupEnumPublishedInfW(ptr ptr)
@ stdcall SetupGetInfDriverStoreLocationA(str ptr str ptr long ptr)
@ stdcall SetupGetInfPublishedNameA(str ptr long ptr)
@ stdcall SetupGetInfPublishedNameW(wstr ptr long ptr)
@ stdcall -ret64 SetupGetThreadLogToken()
@ stdcall SetupInstallLogCloseEventGroup(int64 long)
@ stdcall SetupInstallLogCreateEventGroup(int64 long ptr ptr)
@ stdcall SetupPrepareQueueForRestoreA(ptr str long)
@ stdcall SetupPrepareQueueForRestoreW(ptr wstr long)
@ stdcall SetupSetThreadLogToken(int64)
@ stdcall SetupUninstallNewlyCopiedInfs(ptr long ptr)
@ stdcall SetupVerifyInfFileA(str ptr ptr)
@ stdcall SetupVerifyInfFileW(wstr ptr ptr)
@ varargs SetupWriteTextLog(int64 long long str)
@ varargs SetupWriteTextLogError(int64 long long long str)
@ stdcall SetupWriteTextLogInfLine(int64 long ptr ptr)
@ stdcall pGetDriverPackageHash(wstr ptr)
@ stdcall pSetupAppendPath(wstr wstr ptr)
@ stdcall pSetupCaptureAndConvertAnsiArg(str ptr)
@ stdcall pSetupCenterWindowRelativeToParent(ptr)
@ stdcall pSetupCloseTextLogSection(int64 long)
@ stdcall pSetupCreateTextLogSectionA(str long long ptr)
@ stdcall pSetupCreateTextLogSectionW(wstr long long ptr)
@ stdcall pSetupDiBuildInfoDataFromStrongName(ptr ptr wstr long)
@ stdcall pSetupDiCrimsonLogDeviceInstall(ptr ptr wstr wstr long long ptr)
@ stdcall pSetupDiEnumSelectedDrivers(ptr ptr long long ptr)
@ stdcall pSetupDiGetDriverInfoExtensionId(ptr ptr ptr ptr)
@ stdcall pSetupDiGetStrongNameForDriverNode(ptr ptr ptr ptr long ptr)
@ stdcall pSetupDiInvalidateHelperModules(ptr ptr long)
@ stdcall pSetupDoLastKnownGoodBackup(wstr long)
@ stdcall pSetupDoesUserHavePrivilege(wstr)
@ stdcall pSetupEnablePrivilege(wstr long)
@ stdcall pSetupGetCurrentDriverSigningPolicy(long)
@ stdcall pSetupGetDriverDate(ptr wstr ptr)
@ stdcall pSetupGetDriverVersion(ptr wstr ptr)
@ stdcall pSetupGetIndirectStringsFromDriverInfo(ptr ptr ptr ptr long ptr long)
@ stdcall pSetupGetInfSections(ptr ptr long ptr) SetupGetInfSections
@ stdcall pSetupGetRealSystemTime(ptr)
@ stdcall pSetupGetSourceInfFilename(ptr)
@ stdcall pSetupGetUniqueServiceName(ptr wstr ptr long)
@ stdcall pSetupHandleFailedVerification(ptr long wstr wstr long long wstr wstr ptr ptr)
@ stdcall pSetupInfGetDigitalSignatureInfo(ptr wstr wstr ptr ptr)
@ stdcall pSetupInfIsInbox(wstr ptr)
@ stdcall pSetupInfSetDigitalSignatureInfo(ptr wstr long)
@ stdcall pSetupIsBiDiLocalizedSystemEx(ptr)
@ stdcall pSetupIsLocalSystem()
@ stdcall pSetupIsUserTrustedInstaller()
@ stdcall pSetupLoadIndirectString(wstr ptr long ptr)
@ stdcall pSetupModifyGlobalFlags(long long)
@ stdcall pSetupOpenAndMapFileForRead(wstr ptr ptr ptr ptr)
@ stdcall pSetupOutOfMemory(ptr)
@ stdcall pSetupQueryMultiSzValueToArray(ptr wstr wstr ptr ptr long)
@ stdcall pSetupRegistryDelnode(ptr wstr)
@ stdcall pSetupRetrieveServiceConfig(ptr ptr)
@ stdcall pSetupScanFileQueue(ptr long ptr ptr ptr ptr long ptr ptr)
@ stdcall pSetupSetArrayToMultiSzValue(ptr wstr wstr ptr long)
@ stdcall pSetupShouldDeviceBeExcluded(wstr wstr ptr)
@ stdcall pSetupStringTableStringFromId(ptr long) StringTableStringFromId
@ stdcall pSetupStringTableStringFromIdEx(ptr long ptr ptr) StringTableStringFromIdEx
@ stdcall pSetupUninstallCatalog(wstr)
@ stdcall pSetupUnmapAndCloseFile(ptr ptr ptr)
@ varargs pSetupWriteLogEntry(ptr long long wstr)
@ stdcall pSetupWriteLogError(long long long)
