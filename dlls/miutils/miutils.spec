1 thiscall -arch=i386 ??0CAutoSetActivityId@@QAE@XZ(ptr) MIUTILS_CAutoSetActivityId_ctor
1 cdecl -arch=win64 ??0CAutoSetActivityId@@QEAA@XZ(ptr) MIUTILS_CAutoSetActivityId_ctor
2 thiscall -arch=i386 ??0CCritSec@@QAE@XZ(ptr) MIUTILS_CCritSec_ctor
2 cdecl -arch=win64 ??0CCritSec@@QEAA@XZ(ptr) MIUTILS_CCritSec_ctor
3 thiscall -arch=i386 ??0DynamicSchema@@QAE@XZ(ptr) MIUTILS_DynamicSchema_ctor
3 cdecl -arch=win64 ??0DynamicSchema@@QEAA@XZ(ptr) MIUTILS_DynamicSchema_ctor
4 thiscall -arch=i386 ??0IndicationSchema@@QAE@XZ(ptr) MIUTILS_IndicationSchema_ctor
4 cdecl -arch=win64 ??0IndicationSchema@@QEAA@XZ(ptr) MIUTILS_IndicationSchema_ctor
5 thiscall -arch=i386 ??0StaticSchema@@QAE@XZ(ptr) MIUTILS_StaticSchema_ctor
5 cdecl -arch=win64 ??0StaticSchema@@QEAA@XZ(ptr) MIUTILS_StaticSchema_ctor
6 thiscall -arch=i386 ??0WMISchema@@QAE@XZ(ptr) MIUTILS_WMISchema_ctor
6 cdecl -arch=win64 ??0WMISchema@@QEAA@XZ(ptr) MIUTILS_WMISchema_ctor
7 thiscall -arch=i386 ??0WMISchema@@QAE@_N@Z(ptr long) MIUTILS_WMISchema_ctor_bool
7 cdecl -arch=win64 ??0WMISchema@@QEAA@_N@Z(ptr long) MIUTILS_WMISchema_ctor_bool
8 thiscall -arch=i386 ??1CAutoSetActivityId@@QAE@XZ(ptr) MIUTILS_CAutoSetActivityId_dtor
8 cdecl -arch=win64 ??1CAutoSetActivityId@@QEAA@XZ(ptr) MIUTILS_CAutoSetActivityId_dtor
9 thiscall -arch=i386 ??1CCritSec@@QAE@XZ(ptr) MIUTILS_CCritSec_dtor
9 cdecl -arch=win64 ??1CCritSec@@QEAA@XZ(ptr) MIUTILS_CCritSec_dtor
10 thiscall -arch=i386 ??1WMISchema@@UAE@XZ(ptr) MIUTILS_WMISchema_dtor
10 cdecl -arch=win64 ??1WMISchema@@UEAA@XZ(ptr) MIUTILS_WMISchema_dtor
11 thiscall -arch=i386 ??4CAutoSetActivityId@@QAEAAV0@ABV0@@Z(ptr ptr) MIUTILS_CAutoSetActivityId_assign
11 cdecl -arch=win64 ??4CAutoSetActivityId@@QEAAAEAV0@AEBV0@@Z(ptr ptr) MIUTILS_CAutoSetActivityId_assign
12 thiscall -arch=i386 ??4CCritSec@@QAEAAV0@ABV0@@Z(ptr ptr) MIUTILS_CCritSec_assign
12 cdecl -arch=win64 ??4CCritSec@@QEAAAEAV0@AEBV0@@Z(ptr ptr) MIUTILS_CCritSec_assign
13 stdcall -arch=i386 ?CreateInstance@DynamicSchema@@UAGJPBGPAUIWbemClassObject@@KPBU_MI_PropertySet@@_NAAPAU_MI_Instance@@PAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_DynamicSchema_CreateInstance
13 cdecl -arch=win64 ?CreateInstance@DynamicSchema@@UEAAJPEBGPEAUIWbemClassObject@@KPEBU_MI_PropertySet@@_NAEAPEAU_MI_Instance@@PEAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_DynamicSchema_CreateInstance
14 stdcall -arch=i386 ?CreateInstance@IndicationSchema@@UAGJPBGPAUIWbemClassObject@@KPBU_MI_PropertySet@@_NAAPAU_MI_Instance@@PAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_IndicationSchema_CreateInstance
14 cdecl -arch=win64 ?CreateInstance@IndicationSchema@@UEAAJPEBGPEAUIWbemClassObject@@KPEBU_MI_PropertySet@@_NAEAPEAU_MI_Instance@@PEAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_IndicationSchema_CreateInstance
15 stdcall -arch=i386 ?CreateInstance@StaticSchema@@UAGJPBGPAUIWbemClassObject@@KPBU_MI_PropertySet@@_NAAPAU_MI_Instance@@PAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_StaticSchema_CreateInstance
15 cdecl -arch=win64 ?CreateInstance@StaticSchema@@UEAAJPEBGPEAUIWbemClassObject@@KPEBU_MI_PropertySet@@_NAEAPEAU_MI_Instance@@PEAUIConversionContext@@@Z(ptr wstr ptr long ptr long ptr ptr) MIUTILS_StaticSchema_CreateInstance
16 stdcall -arch=i386 ?DeInitialize@WMISchema@@QAGJXZ(ptr) MIUTILS_WMISchema_DeInitialize
16 cdecl -arch=win64 ?DeInitialize@WMISchema@@QEAAJXZ(ptr) MIUTILS_WMISchema_DeInitialize
17 stdcall -arch=i386 ?GetFlags@MiSchema@@UBGJXZ(ptr) MIUTILS_MiSchema_GetFlags
17 cdecl -arch=win64 ?GetFlags@MiSchema@@UEBAJXZ(ptr) MIUTILS_MiSchema_GetFlags
18 stdcall -arch=i386 ?GetMiClass@DynamicSchema@@UAGJPBG00PAPBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_DynamicSchema_GetMiClass
18 cdecl -arch=win64 ?GetMiClass@DynamicSchema@@UEAAJPEBG00PEAPEBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_DynamicSchema_GetMiClass
19 stdcall -arch=i386 ?GetMiClass@IndicationSchema@@UAGJPBG00PAPBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_IndicationSchema_GetMiClass
19 cdecl -arch=win64 ?GetMiClass@IndicationSchema@@UEAAJPEBG00PEAPEBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_IndicationSchema_GetMiClass
20 stdcall -arch=i386 ?GetMiClass@StaticSchema@@UAGJPBG00PAPBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_StaticSchema_GetMiClass
20 cdecl -arch=win64 ?GetMiClass@StaticSchema@@UEAAJPEBG00PEAPEBU_MI_Class@@@Z(ptr wstr wstr wstr ptr) MIUTILS_StaticSchema_GetMiClass
21 stdcall -arch=i386 ?GetNoneCachedWmiClass@WMISchema@@UAGJPBGPAUIWbemServices@@AAV?$CComPtr@UIWbemClassObject@@@ATL@@PAUIConversionContext@@@Z(ptr wstr ptr ptr ptr) MIUTILS_WMISchema_GetNoneCachedWmiClass
21 cdecl -arch=win64 ?GetNoneCachedWmiClass@WMISchema@@UEAAJPEBGPEAUIWbemServices@@AEAV?$CComPtr@UIWbemClassObject@@@ATL@@PEAUIConversionContext@@@Z(ptr wstr ptr ptr ptr) MIUTILS_WMISchema_GetNoneCachedWmiClass
22 stdcall -arch=i386 ?GetWmiClass@WMISchema@@UAGJPBG0AAV?$CComPtr@UIWbemClassObject@@@ATL@@PAUIConversionContext@@@Z(ptr wstr wstr ptr ptr) MIUTILS_WMISchema_GetWmiClass
22 cdecl -arch=win64 ?GetWmiClass@WMISchema@@UEAAJPEBG0AEAV?$CComPtr@UIWbemClassObject@@@ATL@@PEAUIConversionContext@@@Z(ptr wstr wstr ptr ptr) MIUTILS_WMISchema_GetWmiClass
23 stdcall -arch=i386 ?GetWmiIWbemServices@WMISchema@@UAGJPBGAAV?$CComPtr@UIWbemServices@@@ATL@@@Z(ptr wstr ptr) MIUTILS_WMISchema_GetWmiIWbemServices
23 cdecl -arch=win64 ?GetWmiIWbemServices@WMISchema@@UEAAJPEBGAEAV?$CComPtr@UIWbemServices@@@ATL@@@Z(ptr wstr ptr) MIUTILS_WMISchema_GetWmiIWbemServices
24 stdcall -arch=i386 ?Initialize@StaticSchema@@QAGJPBU_MI_Module@@@Z(ptr ptr) MIUTILS_StaticSchema_Initialize
24 cdecl -arch=win64 ?Initialize@StaticSchema@@QEAAJPEBU_MI_Module@@@Z(ptr ptr) MIUTILS_StaticSchema_Initialize
25 thiscall -arch=i386 ?Initialize@WMISchema@@QAEX_N@Z(ptr long) MIUTILS_WMISchema_Initialize
25 cdecl -arch=win64 ?Initialize@WMISchema@@QEAAX_N@Z(ptr long) MIUTILS_WMISchema_Initialize
26 stdcall -arch=i386 ?SetFlags@MiSchema@@MAGJJ@Z(ptr long) MIUTILS_MiSchema_SetFlags
26 cdecl -arch=win64 ?SetFlags@MiSchema@@MEAAJJ@Z(ptr long) MIUTILS_MiSchema_SetFlags
27 stdcall CimErrorFromErrorCode(long wstr wstr ptr)
28 stdcall CimError_Construct(ptr)
29 stdcall CimStatusCodeFromWindowsError(long ptr)
30 stdcall -arch=i386 _CimTypeToType@8(long ptr) CimTypeToType
30 stdcall -arch=win64 CimTypeToType(long ptr)
31 stdcall ClassCache_AddClass(ptr wstr wstr ptr)
32 stdcall ClassCache_Delete(ptr)
33 stdcall ClassCache_GetClass(ptr wstr wstr ptr ptr)
34 stdcall ClassCache_New(long long ptr)
35 stdcall Class_New(ptr wstr wstr ptr ptr)
36 stdcall -arch=i386 _CompareInstance@12(ptr ptr ptr) CompareInstance
36 stdcall -arch=win64 CompareInstance(ptr ptr ptr)
37 stdcall -arch=i386 _CompareValue@12(ptr ptr long) CompareValue
37 stdcall -arch=win64 CompareValue(ptr ptr long)
38 stdcall Config_GetProtocolHandlerDetails(wstr ptr ptr ptr ptr)
39 stdcall Config_GetRegString(wstr wstr ptr)
40 stdcall CreateConversionContext(ptr ptr)
41 stdcall -arch=i386 _DestinationOptions_Create@8(ptr ptr) DestinationOptions_Create
41 stdcall -arch=win64 DestinationOptions_Create(ptr ptr)
42 stdcall -arch=i386 _DestinationOptions_Duplicate@8(ptr ptr) DestinationOptions_Duplicate
42 stdcall -arch=win64 DestinationOptions_Duplicate(ptr ptr)
43 stdcall -arch=i386 _DestinationOptions_MigrateOptions@16(ptr ptr ptr ptr) DestinationOptions_MigrateOptions
43 stdcall -arch=win64 DestinationOptions_MigrateOptions(ptr ptr ptr ptr)
44 stdcall -arch=i386 _FindClassDecl@8(ptr wstr) FindClassDecl
44 stdcall -arch=win64 FindClassDecl(ptr wstr)
45 stdcall -arch=i386 _FindMethodDecl@8(ptr wstr) FindMethodDecl
45 stdcall -arch=win64 FindMethodDecl(ptr wstr)
46 stdcall -arch=i386 _FindQualifierInWMIObject@16(ptr wstr ptr ptr) FindQualifierInWMIObject
46 stdcall -arch=win64 FindQualifierInWMIObject(ptr wstr ptr ptr)
47 stdcall GetCorrelationId(ptr)
48 stdcall -arch=i386 _GetMethodParameters@32(ptr wstr wstr ptr ptr ptr ptr ptr) GetMethodParameters
48 stdcall -arch=win64 GetMethodParameters(ptr wstr wstr ptr ptr ptr ptr ptr)
49 stdcall -arch=i386 _GetReferenceFromWMIObjectPath@16(ptr wstr ptr ptr) GetReferenceFromWMIObjectPath
49 stdcall -arch=win64 GetReferenceFromWMIObjectPath(ptr wstr ptr ptr)
50 stdcall -arch=i386 _InstanceToWMIEvent@16(ptr ptr ptr ptr) InstanceToWMIEvent
50 stdcall -arch=win64 InstanceToWMIEvent(ptr ptr ptr ptr)
51 stdcall -arch=i386 _InstanceToWMIExtendedStatus@16(ptr ptr ptr ptr) InstanceToWMIExtendedStatus
51 stdcall -arch=win64 InstanceToWMIExtendedStatus(ptr ptr ptr ptr)
52 stdcall -arch=i386 _InstanceToWMIObject@24(ptr ptr ptr ptr ptr long) InstanceToWMIObject
52 stdcall -arch=win64 InstanceToWMIObject(ptr ptr ptr ptr ptr long)
53 stdcall Instance_Clone(ptr ptr)
54 stdcall Instance_Construct(ptr ptr)
55 stdcall Instance_GetResourceURI(ptr ptr)
56 stdcall Instance_InitDynamic(ptr wstr long)
57 stdcall Instance_IsDynamic(ptr)
58 stdcall Instance_MatchKeys(ptr ptr)
59 stdcall Instance_New(ptr ptr)
60 stdcall Instance_SetElementArray(ptr wstr long ptr long long)
61 stdcall Instance_SetElementArrayItem(ptr wstr int128 int128 int64)
62 stdcall Instance_SetResourceURI(ptr wstr)
63 stdcall Instance_SetServerName(ptr wstr)
64 stdcall -arch=i386 _IsLifeCycleIndicationQuery@12(wstr wstr ptr) IsLifeCycleIndicationQuery
64 stdcall -arch=win64 IsLifeCycleIndicationQuery(wstr wstr ptr)
65 stdcall MI_Hash(wstr)
66 stdcall MiErrorCategoryFromWindowsError(long ptr)
67 stdcall OSC_Batch_Destroy(ptr)
68 stdcall OSC_Batch_Get(ptr long)
69 stdcall OSC_Batch_Strdup(ptr wstr)
70 stdcall OSC_StringToMiValue(wstr long ptr)
71 stdcall OSC_Type_GetSize(long)
72 stdcall -arch=i386 _OperationOptions_CopyOptions@8(ptr ptr) OperationOptions_CopyOptions
72 stdcall -arch=win64 OperationOptions_CopyOptions(ptr ptr)
73 stdcall -arch=i386 _OperationOptions_Create@12(ptr long ptr) OperationOptions_Create
73 stdcall -arch=win64 OperationOptions_Create(ptr long ptr)
74 stdcall -arch=i386 _OperationOptions_MigrateOptions@8(ptr ptr) OperationOptions_MigrateOptions
74 stdcall -arch=win64 OperationOptions_MigrateOptions(ptr ptr)
75 stdcall -arch=i386 _OptionsValueToContextValue@24(ptr wstr ptr long ptr ptr) OptionsValueToContextValue
75 stdcall -arch=win64 OptionsValueToContextValue(ptr wstr ptr long ptr ptr)
76 stdcall -arch=i386 _Options_FindValue@8(ptr wstr) Options_FindValue
76 stdcall -arch=win64 Options_FindValue(ptr wstr)
77 stdcall -arch=i386 _ParametersToWMIObject@40(ptr wstr wstr ptr ptr ptr ptr ptr ptr ptr) ParametersToWMIObject
77 stdcall -arch=win64 ParametersToWMIObject(ptr wstr wstr ptr ptr ptr ptr ptr ptr ptr)
78 stdcall PropertySet_New(ptr)
79 stdcall -arch=i386 _PropertyToVariant@20(ptr long ptr ptr ptr) PropertyToVariant
79 stdcall -arch=win64 PropertyToVariant(ptr long ptr ptr ptr)
80 stdcall PublishClientOperationInfo(long wstr wstr wstr wstr wstr)
81 cdecl PublishDebugInfo(long wstr wstr wstr long)
82 varargs PublishDebugMessage(long long wstr)
83 stdcall PublishProviderResult(long wstr wstr wstr long wstr)
84 stdcall PublishProviderWriteError(long wstr wstr wstr long wstr long wstr)
85 stdcall PublishProviderWriteMessage(long wstr wstr wstr long wstr)
86 stdcall -arch=i386 _QualifierFlavorToWMI@4(long) QualifierFlavorToWMI
86 stdcall -arch=win64 QualifierFlavorToWMI(long)
87 stdcall RCClass_AddClassQualifier(ptr wstr long int128 int128 int64 long)
88 stdcall RCClass_AddClassQualifierArray(ptr wstr long ptr long long)
89 stdcall RCClass_AddClassQualifierArrayItem(ptr wstr int128 int128 int64)
90 stdcall RCClass_AddElement(ptr wstr long int128 int128 int64 long long wstr wstr wstr long)
91 stdcall RCClass_AddElementArray(ptr wstr long ptr long long wstr wstr wstr long ptr)
92 stdcall RCClass_AddElementArrayItem(ptr wstr int128 int128 int64)
93 stdcall RCClass_AddElementQualifier(ptr wstr wstr long int128 int128 int64 long)
94 stdcall RCClass_AddElementQualifierArray(ptr wstr wstr long ptr long long)
95 stdcall RCClass_AddElementQualifierArrayItem(ptr wstr wstr int128 int128 int64)
96 stdcall RCClass_AddMethod(ptr wstr long wstr wstr ptr)
97 stdcall RCClass_AddMethodParameter(ptr wstr wstr long long wstr wstr ptr long)
98 stdcall RCClass_AddMethodParameterQualifier(ptr wstr wstr wstr long int128 int128 int64 long)
99 stdcall RCClass_AddMethodParameterQualifierArray(ptr wstr wstr wstr long ptr long long)
100 stdcall RCClass_AddMethodParameterQualifierArrayItem(ptr wstr wstr wstr int128 int128 int64)
101 stdcall RCClass_AddMethodQualifier(ptr wstr wstr long int128 int128 int64 long)
102 stdcall RCClass_AddMethodQualifierArray(ptr wstr wstr long ptr long long)
103 stdcall RCClass_AddMethodQualifierArrayItem(ptr wstr wstr int128 int128 int64)
104 stdcall RCClass_New(ptr wstr wstr wstr long long ptr ptr)
105 stdcall ResultFromHRESULT(long)
106 stdcall ResultToHRESULT(long)
107 stdcall RtlDeleteCachedFastLock(ptr)
108 stdcall RtlInitializeCachedFastLock(long ptr)
109 stdcall RtlInterlockedCompareWait(ptr long ptr long)
110 stdcall RtlInterlockedWakeAll(ptr ptr)
111 stdcall RtlQueueAcquireCachedFastLockExclusive(ptr)
112 stdcall RtlQueueAcquireCachedFastLockShared(ptr ptr)
113 stdcall RtlQueueAcquireFastLockExclusive(ptr)
114 stdcall RtlQueueAcquireFastLockShared(ptr)
115 stdcall RtlReleaseCachedFastLockExclusive(ptr)
116 stdcall RtlReleaseCachedFastLockShared(ptr ptr)
117 stdcall RtlReleaseFastLockExclusive(ptr)
118 stdcall RtlReleaseFastLockShared(ptr)
119 stdcall RtlTryAcquireCachedFastLockShared(ptr ptr)
120 stdcall RtlTryAcquireFastLockExclusive(ptr)
121 stdcall RtlTryAcquireFastLockShared(ptr)
122 stdcall RtlpInitFastLock(ptr)
123 stdcall RtlpReleaseIdleSlots()
124 stdcall SetCorrelationIdToWbemContext(ptr wstr)
125 stdcall SetModifiedPropertyNamesToContext(ptr ptr)
126 stdcall -arch=i386 _SetProperties@24(ptr ptr ptr ptr ptr long) SetProperties
126 stdcall -arch=win64 SetProperties(ptr ptr ptr ptr ptr long)
127 stdcall -arch=i386 _SubscriptionDeliveryOptions_Create@12(ptr long ptr) SubscriptionDeliveryOptions_Create
127 stdcall -arch=win64 SubscriptionDeliveryOptions_Create(ptr long ptr)
128 stdcall -arch=i386 _SubscriptionDeliveryOptions_MigrateOptions@8(ptr ptr) SubscriptionDeliveryOptions_MigrateOptions
128 stdcall -arch=win64 SubscriptionDeliveryOptions_MigrateOptions(ptr ptr)
129 stdcall -arch=i386 _TypeToCimType@4(long) TypeToCimType
129 stdcall -arch=win64 TypeToCimType(long)
130 stdcall -arch=i386 _ValueClear@8(long ptr) ValueClear
130 stdcall -arch=win64 ValueClear(long ptr)
131 stdcall -arch=i386 _ValueToVariant@24(ptr long ptr ptr ptr ptr) ValueToVariant
131 stdcall -arch=win64 ValueToVariant(ptr long ptr ptr ptr ptr)
132 stdcall -arch=i386 _VariantArrayToSafeArray@12(ptr long ptr) VariantArrayToSafeArray
132 stdcall -arch=win64 VariantArrayToSafeArray(ptr long ptr)
133 stdcall -arch=i386 _VariantToValue@28(ptr ptr long ptr ptr ptr ptr) VariantToValue
133 stdcall -arch=win64 VariantToValue(ptr ptr long ptr ptr ptr ptr)
134 stdcall -arch=i386 _WMIEventToCIMIndication@12(ptr ptr ptr) WMIEventToCIMIndication
134 stdcall -arch=win64 WMIEventToCIMIndication(ptr ptr ptr)
135 stdcall -arch=i386 _WMIExtendedObjectToInstance@20(ptr ptr ptr ptr ptr) WMIExtendedObjectToInstance
135 stdcall -arch=win64 WMIExtendedObjectToInstance(ptr ptr ptr ptr ptr)
136 stdcall -arch=i386 _WMIObjectToClass@20(ptr ptr ptr ptr ptr) WMIObjectToClass
136 stdcall -arch=win64 WMIObjectToClass(ptr ptr ptr ptr ptr)
137 stdcall -arch=i386 _WMIObjectToInstance@28(ptr ptr ptr ptr ptr ptr ptr) WMIObjectToInstance
137 stdcall -arch=win64 WMIObjectToInstance(ptr ptr ptr ptr ptr ptr ptr)
138 stdcall -arch=i386 _WMIQualifierFlavorToMI@8(long ptr) WMIQualifierFlavorToMI
138 stdcall -arch=win64 WMIQualifierFlavorToMI(long ptr)
139 stdcall WriteWBEM_MC_CLIENT_REQUEST_FAILURE(wstr wstr wstr wstr long)
140 stdcall XMLDOM_Free(ptr)
141 stdcall XMLDOM_Parse(ptr ptr ptr ptr)
142 stdcall XML_FormatError(ptr wstr long)
143 stdcall XML_Init(ptr)
144 stdcall XML_Next(ptr ptr)
145 stdcall XML_PutError(ptr)
146 stdcall XML_RegisterNameSpace(ptr long wstr)
147 stdcall XML_SetText(ptr wstr)
148 stdcall XML_StripWhitespace(wstr)
