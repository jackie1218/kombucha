  8 stub @
 10 stdcall -arch=win32 MAPILogonEx(long ptr ptr long ptr) mapi32.MAPILogonEx
 11 stdcall -arch=win32 MAPILogonEx@20(long ptr ptr long ptr) mapi32.MAPILogonEx@20
 11 stdcall -arch=win64 MAPILogonEx(long ptr ptr long ptr) mapi32.MAPILogonEx
 12 stdcall -arch=win32 MAPIAllocateBuffer(long ptr) mapi32.MAPIAllocateBuffer
 13 stdcall -arch=win32 MAPIAllocateBuffer@8(long ptr) mapi32.MAPIAllocateBuffer@8
 13 stdcall -arch=win64 MAPIAllocateBuffer(long ptr) mapi32.MAPIAllocateBuffer
 14 stdcall -arch=win32 MAPIAllocateMore(long ptr ptr) mapi32.MAPIAllocateMore
 15 stdcall -arch=win32 MAPIAllocateMore@12(long ptr ptr) mapi32.MAPIAllocateMore@12
 15 stdcall -arch=win64 MAPIAllocateMore(long ptr ptr) mapi32.MAPIAllocateMore
 16 stdcall -arch=win32 MAPIFreeBuffer(ptr) mapi32.MAPIFreeBuffer
 17 stdcall -arch=win32 MAPIFreeBuffer@4(ptr) mapi32.MAPIFreeBuffer@4
 17 stdcall -arch=win64 MAPIFreeBuffer(ptr) mapi32.MAPIFreeBuffer
 18 stdcall -arch=win32 MAPIAdminProfiles(long ptr) mapi32.MAPIAdminProfiles
 19 stdcall -arch=win32 MAPIAdminProfiles@8(long ptr) mapi32.MAPIAdminProfiles@8
 19 stdcall -arch=win64 MAPIAdminProfiles(long ptr) mapi32.MAPIAdminProfiles
 20 stdcall -arch=win32 MAPIInitialize(ptr) mapi32.MAPIInitialize
 21 stdcall -arch=win32 MAPIInitialize@4(ptr) mapi32.MAPIInitialize@4
 21 stdcall -arch=win64 MAPIInitialize(ptr) mapi32.MAPIInitialize
 22 stdcall -arch=win32 MAPIUninitialize() mapi32.MAPIUninitialize
 23 stdcall -arch=win32 MAPIUninitialize@0() mapi32.MAPIUninitialize@0
 23 stdcall -arch=win64 MAPIUninitialize() mapi32.MAPIUninitialize
 24 stub PRProviderInit
 25 stdcall LAUNCHWIZARD(long long ptr long ptr) mapi32.LAUNCHWIZARD
 26 stdcall -arch=win32 LaunchWizard@20(long long ptr long ptr) mapi32.LaunchWizard@20
 26 stdcall -arch=win64 LaunchWizard(long long ptr long ptr) mapi32.LaunchWizard
 27 stdcall -private DllGetClassObject(ptr ptr ptr) mapi32.DllGetClassObject
 28 stdcall -private DllCanUnloadNow()
 29 stdcall -arch=win32 MAPIOpenFormMgr(ptr ptr) mapi32.MAPIOpenFormMgr
 30 stdcall -arch=win32 MAPIOpenFormMgr@8(ptr ptr) mapi32.MAPIOpenFormMgr@8
 30 stdcall -arch=win64 MAPIOpenFormMgr(ptr ptr) mapi32.MAPIOpenFormMgr
 31 stdcall -arch=win32 MAPIOpenLocalFormContainer(ptr) mapi32.MAPIOpenLocalFormContainer
 32 stdcall -arch=win32 MAPIOpenLocalFormContainer@4(ptr) mapi32.MAPIOpenLocalFormContainer@4
 32 stdcall -arch=win64 MAPIOpenLocalFormContainer(ptr) mapi32.MAPIOpenLocalFormContainer
 33 stdcall -arch=win32 ScInitMapiUtil@4(long) mapi32.ScInitMapiUtil@4
 33 stdcall -arch=win64 ScInitMapiUtil(long) mapi32.ScInitMapiUtil
 34 stdcall -arch=win32 DeinitMapiUtil@0() mapi32.DeinitMapiUtil@0
 34 stdcall -arch=win64 DeinitMapiUtil() mapi32.DeinitMapiUtil
 35 stub ScGenerateMuid@4
 36 stdcall -arch=win32 HrAllocAdviseSink@12(ptr ptr ptr) mapi32.HrAllocAdviseSink@12
 36 stdcall -arch=win64 HrAllocAdviseSink(ptr ptr ptr) mapi32.HrAllocAdviseSink
 41 stdcall WrapProgress@20(ptr ptr ptr ptr ptr) mapi32.WrapProgress@20
 42 stdcall -arch=win32 HrThisThreadAdviseSink@8(ptr ptr) mapi32.HrThisThreadAdviseSink@8
 42 stdcall -arch=win64 HrThisThreadAdviseSink(ptr ptr) mapi32.HrThisThreadAdviseSink
 43 stdcall -arch=win32 ScBinFromHexBounded@12(ptr ptr long) mapi32.ScBinFromHexBounded@12
 43 stdcall -arch=win64 ScBinFromHexBounded(ptr ptr long) mapi32.ScBinFromHexBounded
 44 stdcall -arch=win32 FBinFromHex@8(ptr ptr) mapi32.FBinFromHex@8
 44 stdcall -arch=win64 FBinFromHex(ptr ptr) mapi32.FBinFromHex
 45 stdcall -arch=win32 HexFromBin@12(ptr long ptr) mapi32.HexFromBin@12
 45 stdcall -arch=win64 HexFromBin(ptr long ptr) mapi32.HexFromBin
 46 stdcall -arch=win32 BuildDisplayTable@40(ptr ptr ptr ptr long long ptr long ptr ptr) mapi32.BuildDisplayTable@40
 46 stdcall -arch=win64 BuildDisplayTable(ptr ptr ptr ptr long long ptr long ptr ptr) mapi32.BuildDisplayTable
 47 stdcall SwapPlong@8(ptr long) mapi32.SwapPlong@8
 48 stdcall SwapPword@8(ptr long) mapi32.SwapPword@8
 49 stdcall -arch=win32 MAPIInitIdle@4(ptr) mapi32.MAPIInitIdle@4
 49 stdcall -arch=win64 MAPIInitIdle(ptr) mapi32.MAPIInitIdle
 50 stdcall -arch=win32 MAPIDeinitIdle@0() mapi32.MAPIDeinitIdle@0
 50 stdcall -arch=win64 MAPIDeinitIdle() mapi32.MAPIDeinitIdle
 51 stub InstallFilterHook@4
 52 stdcall -arch=win32 FtgRegisterIdleRoutine@20(ptr ptr long long long) mapi32.FtgRegisterIdleRoutine@20
 52 stdcall -arch=win64 FtgRegisterIdleRoutine(ptr ptr long long long) mapi32.FtgRegisterIdleRoutine
 53 stdcall -arch=win32 EnableIdleRoutine@8(ptr long) mapi32.EnableIdleRoutine@8
 53 stdcall -arch=win64 EnableIdleRoutine(ptr long) mapi32.EnableIdleRoutine
 54 stdcall -arch=win32 DeregisterIdleRoutine@4(ptr) mapi32.DeregisterIdleRoutine@4
 54 stdcall -arch=win64 DeregisterIdleRoutine(ptr) mapi32.DeregisterIdleRoutine
 55 stdcall -arch=win32 ChangeIdleRoutine@28(ptr ptr ptr long long long long) mapi32.ChangeIdleRoutine@28
 55 stdcall -arch=win64 ChangeIdleRoutine(ptr ptr ptr long long long long) mapi32.ChangeIdleRoutine
 59 stdcall -arch=win32 MAPIGetDefaultMalloc@0() mapi32.MAPIGetDefaultMalloc@0
 59 stdcall -arch=win64 MAPIGetDefaultMalloc() mapi32.MAPIGetDefaultMalloc
 60 stdcall -arch=win32 CreateIProp@24(ptr ptr ptr ptr ptr ptr) mapi32.CreateIProp@24
 60 stdcall -arch=win64 CreateIProp(ptr ptr ptr ptr ptr ptr) mapi32.CreateIProp
 61 stdcall -arch=win32 CreateTable@36(ptr ptr ptr ptr ptr long long ptr ptr) mapi32.CreateTable@36
 61 stdcall -arch=win64 CreateTable(ptr ptr ptr ptr ptr long long ptr ptr) mapi32.CreateTable
 62 stdcall -arch=win32 MNLS_lstrlenW@4(wstr) mapi32.MNLS_lstrlenW@4
 62 stdcall -arch=win64 MNLS_lstrlenW(wstr) mapi32.MNLS_lstrlenW
 63 stdcall -arch=win32 MNLS_lstrcmpW@8(wstr wstr) mapi32.MNLS_lstrcmpW@8
 63 stdcall -arch=win64 MNLS_lstrcmpW(wstr wstr) mapi32.MNLS_lstrcmpW
 64 stdcall -arch=win32 MNLS_lstrcpyW@8(ptr wstr) mapi32.MNLS_lstrcpyW@8
 64 stdcall -arch=win64 MNLS_lstrcpyW(ptr wstr) mapi32.MNLS_lstrcpyW
 65 stdcall -arch=win32 MNLS_CompareStringW@24(long long wstr long wstr long) mapi32.MNLS_CompareStringW@24
 65 stdcall -arch=win64 MNLS_CompareStringW(long long wstr long wstr long) mapi32.MNLS_CompareStringW
 66 stdcall -arch=win32 MNLS_MultiByteToWideChar@24(long long str long ptr long) kernel32.MultiByteToWideChar
 66 stdcall -arch=win64 MNLS_MultiByteToWideChar(long long str long ptr long) kernel32.MultiByteToWideChar
 67 stdcall -arch=win32 MNLS_WideCharToMultiByte@32(long long wstr long ptr long ptr ptr) kernel32.WideCharToMultiByte
 67 stdcall -arch=win64 MNLS_WideCharToMultiByte(long long wstr long ptr long ptr ptr) kernel32.WideCharToMultiByte
 68 stdcall -arch=win32 MNLS_IsBadStringPtrW@8(ptr long) kernel32.IsBadStringPtrW
 68 stdcall -arch=win64 MNLS_IsBadStringPtrW(ptr long) kernel32.IsBadStringPtrW
 72 stdcall -arch=win32 FEqualNames@8(ptr ptr) mapi32.FEqualNames@8
 72 stdcall -arch=win64 FEqualNames(ptr ptr) mapi32.FEqualNames
 73 stdcall -arch=win32 WrapStoreEntryID@24(long str long ptr ptr ptr) mapi32.WrapStoreEntryID@24
 73 stdcall -arch=win64 WrapStoreEntryID(long str long ptr ptr ptr) mapi32.WrapStoreEntryID
 74 stdcall -arch=win32 IsBadBoundedStringPtr@8(ptr long) mapi32.IsBadBoundedStringPtr@8
 74 stdcall -arch=win64 IsBadBoundedStringPtr(ptr long) mapi32.IsBadBoundedStringPtr
 75 stdcall -arch=win32 HrQueryAllRows@24(ptr ptr ptr ptr long ptr) mapi32.HrQueryAllRows@24
 75 stdcall -arch=win64 HrQueryAllRows(ptr ptr ptr ptr long ptr) mapi32.HrQueryAllRows
 76 stdcall -arch=win32 PropCopyMore@16(ptr ptr ptr ptr) mapi32.PropCopyMore@16
 76 stdcall -arch=win64 PropCopyMore(ptr ptr ptr ptr) mapi32.PropCopyMore
 77 stdcall -arch=win32 UlPropSize@4(ptr) mapi32.UlPropSize@4
 77 stdcall -arch=win64 UlPropSize(ptr) mapi32.UlPropSize
 78 stdcall -arch=win32 FPropContainsProp@12(ptr ptr long) mapi32.FPropContainsProp@12
 78 stdcall -arch=win64 FPropContainsProp(ptr ptr long) mapi32.FPropContainsProp
 79 stdcall -arch=win32 FPropCompareProp@12(ptr long ptr) mapi32.FPropCompareProp@12
 79 stdcall -arch=win64 FPropCompareProp(ptr long ptr) mapi32.FPropCompareProp
 80 stdcall -arch=win32 LPropCompareProp@8(ptr ptr) mapi32.LPropCompareProp@8
 80 stdcall -arch=win64 LPropCompareProp(ptr ptr) mapi32.LPropCompareProp
 81 stdcall -arch=win32 HrAddColumns@16(ptr ptr ptr ptr) mapi32.HrAddColumns@16
 81 stdcall -arch=win64 HrAddColumns(ptr ptr ptr ptr) mapi32.HrAddColumns
 82 stdcall -arch=win32 HrAddColumnsEx@20(ptr ptr ptr ptr ptr) mapi32.HrAddColumnsEx@20
 82 stdcall -arch=win64 HrAddColumnsEx(ptr ptr ptr ptr ptr) mapi32.HrAddColumnsEx
121 stdcall -arch=win32 -ret64 FtAddFt@16(int64 int64) mapi32.FtAddFt@16
121 stdcall -arch=win64 -ret64 FtAddFt(int64 int64) mapi32.FtAddFt
122 stdcall -arch=win32 -ret64 FtAdcFt@20(int64 int64 ptr) mapi32.FtAdcFt@20
122 stdcall -arch=win64 -ret64 FtAdcFt(int64 int64 ptr) mapi32.FtAdcFt
123 stdcall -arch=win32 -ret64 FtSubFt@16(int64 int64) mapi32.FtSubFt@16
123 stdcall -arch=win64 -ret64 FtSubFt(int64 int64) mapi32.FtSubFt
124 stdcall -arch=win32 -ret64 FtMulDw@12(long int64) mapi32.FtMulDw@12
124 stdcall -arch=win64 -ret64 FtMulDw(long int64) mapi32.FtMulDw
125 stdcall -arch=win32 -ret64 FtMulDwDw@8(long long) mapi32.FtMulDwDw@8
125 stdcall -arch=win64 -ret64 FtMulDwDw(long long) mapi32.FtMulDwDw
126 stdcall -arch=win32 -ret64 FtNegFt@8(int64) mapi32.FtNegFt@8
126 stdcall -arch=win64 -ret64 FtNegFt(int64) mapi32.FtNegFt
127 stdcall -arch=win32 -ret64 FtDivFtBogus@20(int64 int64 long) mapi32.FtDivFtBogus@20
127 stdcall -arch=win64 -ret64 FtDivFtBogus(int64 int64 long) mapi32.FtDivFtBogus
128 stdcall -arch=win32 UlAddRef@4(ptr) mapi32.UlAddRef@4
128 stdcall -arch=win64 UlAddRef(ptr) mapi32.UlAddRef
129 stdcall -arch=win32 UlRelease@4(ptr) mapi32.UlRelease@4
129 stdcall -arch=win64 UlRelease(ptr) mapi32.UlRelease
130 stdcall -arch=win32 SzFindCh@8(str long) shlwapi.StrChrA
130 stdcall -arch=win64 SzFindCh(str long) shlwapi.StrChrA
131 stdcall -arch=win32 SzFindLastCh@8(str long) mapi32.SzFindLastCh@8
131 stdcall -arch=win64 SzFindLastCh(str long) mapi32.SzFindLastCh
132 stdcall -arch=win32 SzFindSz@8(str str) shlwapi.StrStrA
132 stdcall -arch=win64 SzFindSz(str str) shlwapi.StrStrA
133 stdcall -arch=win32 UFromSz@4(str) mapi32.UFromSz@4
133 stdcall -arch=win64 UFromSz(str) mapi32.UFromSz
135 stdcall -arch=win32 HrGetOneProp@12(ptr long ptr) mapi32.HrGetOneProp@12
135 stdcall -arch=win64 HrGetOneProp(ptr long ptr) mapi32.HrGetOneProp
136 stdcall -arch=win32 HrSetOneProp@8(ptr ptr) mapi32.HrSetOneProp@8
136 stdcall -arch=win64 HrSetOneProp(ptr ptr) mapi32.HrSetOneProp
137 stdcall -arch=win32 FPropExists@8(ptr long) mapi32.FPropExists@8
137 stdcall -arch=win64 FPropExists(ptr long) mapi32.FPropExists
138 stdcall -arch=win32 PpropFindProp@12(ptr long long) mapi32.PpropFindProp@12
138 stdcall -arch=win64 PpropFindProp(ptr long long) mapi32.PpropFindProp
139 stdcall -arch=win32 FreePadrlist@4(ptr) mapi32.FreePadrlist@4
139 stdcall -arch=win64 FreePadrlist(ptr) mapi32.FreePadrlist
140 stdcall -arch=win32 FreeProws@4(ptr) mapi32.FreeProws@4
140 stdcall -arch=win64 FreeProws(ptr) mapi32.FreeProws
141 stdcall -arch=win32 HrSzFromEntryID@12(long ptr ptr) mapi32.HrSzFromEntryID@12
141 stdcall -arch=win64 HrSzFromEntryID(long ptr ptr) mapi32.HrSzFromEntryID
142 stdcall -arch=win32 HrEntryIDFromSz@12(str ptr ptr) mapi32.HrEntryIDFromSz@12
142 stdcall -arch=win64 HrEntryIDFromSz(str ptr ptr) mapi32.HrEntryIDFromSz
143 stdcall -arch=win32 HrComposeEID@28(ptr long ptr long ptr ptr ptr) mapi32.HrComposeEID@28
143 stdcall -arch=win64 HrComposeEID(ptr long ptr long ptr ptr ptr) mapi32.HrComposeEID
144 stdcall -arch=win32 HrDecomposeEID@28(ptr long ptr ptr ptr ptr ptr) mapi32.HrDecomposeEID@28
144 stdcall -arch=win64 HrDecomposeEID(ptr long ptr ptr ptr ptr ptr) mapi32.HrDecomposeEID
145 stdcall -arch=win32 HrComposeMsgID@24(ptr long ptr long ptr ptr) mapi32.HrComposeMsgID@24
145 stdcall -arch=win64 HrComposeMsgID(ptr long ptr long ptr ptr) mapi32.HrComposeMsgID
146 stdcall -arch=win32 HrDecomposeMsgID@24(ptr str ptr ptr ptr ptr) mapi32.HrDecomposeMsgID@24
146 stdcall -arch=win64 HrDecomposeMsgID(ptr str ptr ptr ptr ptr) mapi32.HrDecomposeMsgID
147 stdcall -arch=win32 OpenStreamOnFile@24(ptr ptr long ptr ptr ptr) mapi32.OpenStreamOnFile@24
147 stdcall -arch=win64 OpenStreamOnFile(ptr ptr long ptr ptr ptr) mapi32.OpenStreamOnFile
148 stdcall -arch=win32 OpenStreamOnFile(ptr ptr long ptr ptr ptr) mapi32.OpenStreamOnFile
149 stdcall -arch=win32 OpenTnefStream@28(ptr ptr str long ptr long ptr) mapi32.OpenTnefStream@28
149 stdcall -arch=win64 OpenTnefStream(ptr ptr str long ptr long ptr) mapi32.OpenTnefStream
150 stdcall -arch=win32 OpenTnefStream(ptr ptr str long ptr long ptr) mapi32.OpenTnefStream
151 stdcall -arch=win32 OpenTnefStreamEx@32(ptr ptr str long ptr long ptr ptr) mapi32.OpenTnefStreamEx@32
151 stdcall -arch=win64 OpenTnefStreamEx(ptr ptr str long ptr long ptr ptr) mapi32.OpenTnefStreamEx
152 stdcall -arch=win32 OpenTnefStreamEx(ptr ptr str long ptr long ptr ptr) mapi32.OpenTnefStreamEx
153 stdcall -arch=win32 GetTnefStreamCodepage@12(ptr ptr ptr) mapi32.GetTnefStreamCodepage@12
153 stdcall -arch=win64 GetTnefStreamCodepage(ptr ptr ptr) mapi32.GetTnefStreamCodepage
154 stdcall -arch=win32 GetTnefStreamCodepage(ptr ptr ptr) mapi32.GetTnefStreamCodepage
155 stdcall -arch=win32 UlFromSzHex@4(wstr) mapi32.UlFromSzHex@4
155 stdcall -arch=win64 UlFromSzHex(wstr) mapi32.UlFromSzHex
156 stub UNKOBJ_ScAllocate@12
157 stub UNKOBJ_ScAllocateMore@16
158 stub UNKOBJ_Free@8
159 stub UNKOBJ_FreeRows@8
160 stub UNKOBJ_ScCOAllocate@12
161 stub UNKOBJ_ScCOReallocate@12
162 stub UNKOBJ_COFree@8
163 stub UNKOBJ_ScSzFromIdsAlloc@20
164 stdcall -arch=win32 ScCountNotifications@12(long ptr ptr) mapi32.ScCountNotifications@12
164 stdcall -arch=win64 ScCountNotifications(long ptr ptr) mapi32.ScCountNotifications
165 stdcall -arch=win32 ScCopyNotifications@16(long ptr ptr ptr) mapi32.ScCopyNotifications@16
165 stdcall -arch=win64 ScCopyNotifications(long ptr ptr ptr) mapi32.ScCopyNotifications
166 stdcall -arch=win32 ScRelocNotifications@20(long ptr ptr ptr ptr) mapi32.ScRelocNotifications@20
166 stdcall -arch=win64 ScRelocNotifications(long ptr ptr ptr ptr) mapi32.ScRelocNotifications
170 stdcall -arch=win32 ScCountProps@12(long ptr ptr) mapi32.ScCountProps@12
170 stdcall -arch=win64 ScCountProps(long ptr ptr) mapi32.ScCountProps
171 stdcall -arch=win32 ScCopyProps@16(long ptr ptr ptr) mapi32.ScCopyProps@16
171 stdcall -arch=win64 ScCopyProps(long ptr ptr ptr) mapi32.ScCopyProps
172 stdcall -arch=win32 ScRelocProps@20(long ptr ptr ptr ptr) mapi32.ScRelocProps@20
172 stdcall -arch=win64 ScRelocProps(long ptr ptr ptr ptr) mapi32.ScRelocProps
173 stdcall -arch=win32 LpValFindProp@12(long long ptr) mapi32.LpValFindProp@12
173 stdcall -arch=win64 LpValFindProp(long long ptr) mapi32.LpValFindProp
174 stdcall -arch=win32 ScDupPropset@16(long ptr ptr ptr) mapi32.ScDupPropset@16
174 stdcall -arch=win64 ScDupPropset(long ptr ptr ptr) mapi32.ScDupPropset
175 stdcall FBadRglpszA@8(ptr long) mapi32.FBadRglpszA@8
176 stdcall -arch=win32 FBadRglpszW@8(ptr long) mapi32.FBadRglpszW@8
176 stdcall -arch=win64 FBadRglpszW(ptr long) mapi32.FBadRglpszW
177 stdcall -arch=win32 FBadRowSet@4(ptr) mapi32.FBadRowSet@4
177 stdcall -arch=win64 FBadRowSet(ptr) mapi32.FBadRowSet
178 stdcall -arch=win32 FBadRglpNameID@8(ptr long) mapi32.FBadRglpNameID@8
178 stdcall -arch=win64 FBadRglpNameID(ptr long) mapi32.FBadRglpNameID
179 stdcall -arch=win32 FBadPropTag@4(long) mapi32.FBadPropTag@4
179 stdcall -arch=win64 FBadPropTag(long) mapi32.FBadPropTag
180 stdcall -arch=win32 FBadRow@4(ptr) mapi32.FBadRow@4
180 stdcall -arch=win64 FBadRow(ptr) mapi32.FBadRow
181 stdcall -arch=win32 FBadProp@4(ptr) mapi32.FBadProp@4
181 stdcall -arch=win64 FBadProp(ptr) mapi32.FBadProp
182 stdcall -arch=win32 FBadColumnSet@4(ptr) mapi32.FBadColumnSet@4
182 stdcall -arch=win64 FBadColumnSet(ptr) mapi32.FBadColumnSet
183 stdcall -arch=win32 RTFSync@12(ptr long ptr) mapi32.RTFSync@12
183 stdcall -arch=win64 RTFSync(ptr long ptr) mapi32.RTFSync
184 stdcall -arch=win32 RTFSync(ptr long ptr) mapi32.RTFSync
185 stdcall -arch=win32 WrapCompressedRTFStream@12(ptr long ptr) mapi32.WrapCompressedRTFStream@12
185 stdcall -arch=win64 WrapCompressedRTFStream(ptr long ptr) mapi32.WrapCompressedRTFStream
186 stdcall -arch=win32 WrapCompressedRTFStream(ptr long ptr) mapi32.WrapCompressedRTFStream
187 stub __ValidateParameters@8
188 stub __CPPValidateParameters@8
189 stdcall -arch=win32 FBadSortOrderSet@4(ptr) mapi32.FBadSortOrderSet@4
189 stdcall -arch=win64 FBadSortOrderSet(ptr) mapi32.FBadSortOrderSet
190 stdcall -arch=win32 FBadEntryList@4(ptr) mapi32.FBadEntryList@4
190 stdcall -arch=win64 FBadEntryList(ptr) mapi32.FBadEntryList
191 stdcall -arch=win32 FBadRestriction@4(ptr) mapi32.FBadRestriction@4
191 stdcall -arch=win64 FBadRestriction(ptr) mapi32.FBadRestriction
192 stdcall -arch=win32 ScUNCFromLocalPath@12(str ptr long) mapi32.ScUNCFromLocalPath@12
192 stdcall -arch=win64 ScUNCFromLocalPath(str ptr long) mapi32.ScUNCFromLocalPath
193 stdcall -arch=win32 ScLocalPathFromUNC@12(str ptr long) mapi32.ScLocalPathFromUNC@12
193 stdcall -arch=win64 ScLocalPathFromUNC(str ptr long) mapi32.ScLocalPathFromUNC
194 stdcall -arch=win32 HrIStorageFromStream@16(ptr ptr long ptr) mapi32.HrIStorageFromStream@16
194 stdcall -arch=win64 HrIStorageFromStream(ptr ptr long ptr) mapi32.HrIStorageFromStream
195 stdcall -arch=win32 HrValidateIPMSubtree@20(ptr long ptr ptr ptr) mapi32.HrValidateIPMSubtree@20
195 stdcall -arch=win64 HrValidateIPMSubtree(ptr long ptr ptr ptr) mapi32.HrValidateIPMSubtree
196 stdcall -arch=win32 OpenIMsgSession@12(ptr long ptr) mapi32.OpenIMsgSession@12
196 stdcall -arch=win64 OpenIMsgSession(ptr long ptr) mapi32.OpenIMsgSession
197 stdcall -arch=win32 CloseIMsgSession@4(ptr) mapi32.CloseIMsgSession@4
197 stdcall -arch=win64 CloseIMsgSession(ptr) mapi32.CloseIMsgSession
198 stdcall -arch=win32 OpenIMsgOnIStg@44(ptr ptr ptr ptr ptr ptr ptr ptr long long ptr) mapi32.OpenIMsgOnIStg@44
198 stdcall -arch=win64 OpenIMsgOnIStg(ptr ptr ptr ptr ptr ptr ptr ptr long long ptr) mapi32.OpenIMsgOnIStg
199 stdcall -arch=win32 SetAttribIMsgOnIStg@16(ptr ptr ptr ptr) mapi32.SetAttribIMsgOnIStg@16
199 stdcall -arch=win64 SetAttribIMsgOnIStg(ptr ptr ptr ptr) mapi32.SetAttribIMsgOnIStg
200 stdcall -arch=win32 GetAttribIMsgOnIStg@12(ptr ptr ptr) mapi32.GetAttribIMsgOnIStg@12
200 stdcall -arch=win64 GetAttribIMsgOnIStg(ptr ptr ptr) mapi32.GetAttribIMsgOnIStg
201 stdcall -arch=win32 MapStorageSCode@4(long) mapi32.MapStorageSCode@4
201 stdcall -arch=win64 MapStorageSCode(long) mapi32.MapStorageSCode
202 stub ScMAPIXFromCMC
203 stdcall ScMAPIXFromSMAPI(long long ptr ptr) mapi32.ScMAPIXFromSMAPI
204 stub EncodeID@12
205 stub FDecodeID@12
206 stub CchOfEncoding@4
207 stdcall CbOfEncoded@4(str) mapi32.CbOfEncoded@4
208 stdcall MAPISendDocuments(long str str str long) mapi32.MAPISendDocuments
209 stdcall MAPILogon(long str str long long ptr) mapi32.MAPILogon
210 stdcall MAPILogoff(ptr long long long) mapi32.MAPILogoff
211 stdcall MAPISendMail(ptr long ptr long long) mapi32.MAPISendMail
212 stdcall MAPISaveMail(ptr long ptr long long str) mapi32.MAPISaveMail
213 stdcall MAPIReadMail(ptr long str long long ptr) mapi32.MAPIReadMail
214 stdcall MAPIFindNext(ptr long str str long long ptr) mapi32.MAPIFindNext
215 stdcall MAPIDeleteMail(ptr long str long long) mapi32.MAPIDeleteMail
217 stdcall MAPIAddress(ptr long str long str long ptr long long ptr ptr) mapi32.MAPIAddress
218 stdcall MAPIDetails(ptr long ptr long long) mapi32.MAPIDetails
219 stdcall MAPIResolveName(ptr long str long long ptr) mapi32.MAPIResolveName
220 stub BMAPISendMail
221 stub BMAPISaveMail
222 stub BMAPIReadMail
223 stub BMAPIGetReadMail
224 stub BMAPIFindNext
225 stub BMAPIAddress
226 stub BMAPIGetAddress
227 stub BMAPIDetails
228 stub BMAPIResolveName
229 stdcall cmc_act_on(long ptr long long long ptr) mapi32.cmc_act_on
230 stdcall cmc_free(ptr) mapi32.cmc_free
231 stdcall cmc_list(long str long ptr ptr long ptr ptr) mapi32.cmc_list
232 stdcall cmc_logoff(long long long ptr) mapi32.cmc_logoff
233 stdcall cmc_logon(str str str str long long long ptr ptr) mapi32.cmc_logon
234 stdcall cmc_look_up(long ptr long long ptr ptr ptr) mapi32.cmc_look_up
235 stdcall cmc_query_configuration(long long ptr ptr) mapi32.cmc_query_configuration
236 stdcall cmc_read(long ptr long ptr long ptr) mapi32.cmc_read
237 stdcall cmc_send(long ptr long long ptr) mapi32.cmc_send
238 stdcall cmc_send_documents(str str str long str str str long) mapi32.cmc_send_documents
239 stdcall -arch=win32 HrDispatchNotifications@4(long) mapi32.HrDispatchNotifications@4
239 stdcall -arch=win64 HrDispatchNotifications(long) mapi32.HrDispatchNotifications
241 stub HrValidateParameters@8
243 stdcall -arch=win64 HrValidateParametersValist(long ptr) mapi32.HrValidateParametersValist
244 stdcall -arch=win32 ScCreateConversationIndex@16(long ptr ptr ptr) mapi32.ScCreateConversationIndex@16
244 stdcall -arch=win64 ScCreateConversationIndex(long ptr ptr ptr) mapi32.ScCreateConversationIndex
246 stdcall -arch=win32 HrGetOmiProvidersFlags(long ptr) mapi32.HrGetOmiProvidersFlags
247 stdcall -arch=win32 HrGetOmiProvidersFlags@8(long ptr) mapi32.HrGetOmiProvidersFlags@8
247 stdcall -arch=win64 HrGetOmiProvidersFlags(long ptr) mapi32.HrGetOmiProvidersFlags
248 stdcall -arch=win32 HrSetOmiProvidersFlagsInvalid(long) mapi32.HrSetOmiProvidersFlagsInvalid
249 stdcall -arch=win32 HrSetOmiProvidersFlagsInvalid@4(long) mapi32.HrSetOmiProvidersFlagsInvalid@4
249 stdcall -arch=win64 HrSetOmiProvidersFlagsInvalid(long) mapi32.HrSetOmiProvidersFlagsInvalid
250 stdcall -arch=win32 GetOutlookVersion() mapi32.GetOutlookVersion
251 stdcall -arch=win32 GetOutlookVersion@0() mapi32.GetOutlookVersion@0
251 stdcall -arch=win64 GetOutlookVersion() mapi32.GetOutlookVersion
252 stdcall -arch=win32 FixMAPI() mapi32.FixMAPI
253 stdcall -arch=win32 FixMAPI@0() mapi32.FixMAPI@0
253 stdcall -arch=win64 FixMAPI() mapi32.FixMAPI
254 stdcall -arch=win32 FGetComponentPath(str str ptr long long) mapi32.FGetComponentPath
255 stdcall -arch=win32 FGetComponentPath@20(str str ptr long long) mapi32.FGetComponentPath@20
255 stdcall -arch=win64 FGetComponentPath(str str ptr long long) mapi32.FGetComponentPath
256 stdcall MAPISendMailW(ptr long ptr long long) mapi32.MAPISendMailW
