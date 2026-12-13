  8 stub @
 10 stdcall -arch=win32 MAPILogonEx(long ptr ptr long ptr)
 11 stdcall -arch=win32 MAPILogonEx@20(long ptr ptr long ptr) MAPILogonEx
 11 stdcall -arch=win64 MAPILogonEx(long ptr ptr long ptr)
 12 stdcall -arch=win32 MAPIAllocateBuffer(long ptr)
 13 stdcall -arch=win32 MAPIAllocateBuffer@8(long ptr) MAPIAllocateBuffer
 13 stdcall -arch=win64 MAPIAllocateBuffer(long ptr)
 14 stdcall -arch=win32 MAPIAllocateMore(long ptr ptr)
 15 stdcall -arch=win32 MAPIAllocateMore@12(long ptr ptr) MAPIAllocateMore
 15 stdcall -arch=win64 MAPIAllocateMore(long ptr ptr)
 16 stdcall -arch=win32 MAPIFreeBuffer(ptr)
 17 stdcall -arch=win32 MAPIFreeBuffer@4(ptr) MAPIFreeBuffer
 17 stdcall -arch=win64 MAPIFreeBuffer(ptr)
 18 stdcall -arch=win32 MAPIAdminProfiles(long ptr)
 19 stdcall -arch=win32 MAPIAdminProfiles@8(long ptr) MAPIAdminProfiles
 19 stdcall -arch=win64 MAPIAdminProfiles(long ptr)
 20 stdcall -arch=win32 MAPIInitialize(ptr)
 21 stdcall -arch=win32 MAPIInitialize@4(ptr) MAPIInitialize
 21 stdcall -arch=win64 MAPIInitialize(ptr)
 22 stdcall -arch=win32 MAPIUninitialize()
 23 stdcall -arch=win32 MAPIUninitialize@0() MAPIUninitialize
 23 stdcall -arch=win64 MAPIUninitialize()
 24 stub PRProviderInit
 25 stdcall LAUNCHWIZARD(long long ptr long ptr) LaunchWizard
 26 stdcall -arch=win32 LaunchWizard@20(long long ptr long ptr) LaunchWizard
 26 stdcall -arch=win64 LaunchWizard(long long ptr long ptr)
 27 stdcall -private DllGetClassObject(ptr ptr ptr)
 28 stdcall -private DllCanUnloadNow()
 29 stdcall -arch=win32 MAPIOpenFormMgr(ptr ptr)
 30 stdcall -arch=win32 MAPIOpenFormMgr@8(ptr ptr) MAPIOpenFormMgr
 30 stdcall -arch=win64 MAPIOpenFormMgr(ptr ptr)
 31 stdcall -arch=win32 MAPIOpenLocalFormContainer(ptr)
 32 stdcall -arch=win32 MAPIOpenLocalFormContainer@4(ptr) MAPIOpenLocalFormContainer
 32 stdcall -arch=win64 MAPIOpenLocalFormContainer(ptr)
 33 stdcall -arch=win32 ScInitMapiUtil@4(long) ScInitMapiUtil
 33 stdcall -arch=win64 ScInitMapiUtil(long)
 34 stdcall -arch=win32 DeinitMapiUtil@0() DeinitMapiUtil
 34 stdcall -arch=win64 DeinitMapiUtil()
 35 stub ScGenerateMuid@4
 36 stdcall -arch=win32 HrAllocAdviseSink@12(ptr ptr ptr) HrAllocAdviseSink
 36 stdcall -arch=win64 HrAllocAdviseSink(ptr ptr ptr)
 41 stdcall WrapProgress@20(ptr ptr ptr ptr ptr) WrapProgress
 42 stdcall -arch=win32 HrThisThreadAdviseSink@8(ptr ptr) HrThisThreadAdviseSink
 42 stdcall -arch=win64 HrThisThreadAdviseSink(ptr ptr)
 43 stdcall -arch=win32 ScBinFromHexBounded@12(ptr ptr long) ScBinFromHexBounded
 43 stdcall -arch=win64 ScBinFromHexBounded(ptr ptr long)
 44 stdcall -arch=win32 FBinFromHex@8(ptr ptr) FBinFromHex
 44 stdcall -arch=win64 FBinFromHex(ptr ptr)
 45 stdcall -arch=win32 HexFromBin@12(ptr long ptr) HexFromBin
 45 stdcall -arch=win64 HexFromBin(ptr long ptr)
 46 stdcall -arch=win32 BuildDisplayTable@40(ptr ptr ptr ptr long long ptr long ptr ptr) BuildDisplayTable
 46 stdcall -arch=win64 BuildDisplayTable(ptr ptr ptr ptr long long ptr long ptr ptr)
 47 stdcall SwapPlong@8(ptr long) SwapPlong
 48 stdcall SwapPword@8(ptr long) SwapPword
 49 stdcall -arch=win32 MAPIInitIdle@4(ptr) MAPIInitIdle
 49 stdcall -arch=win64 MAPIInitIdle(ptr)
 50 stdcall -arch=win32 MAPIDeinitIdle@0() MAPIDeinitIdle
 50 stdcall -arch=win64 MAPIDeinitIdle()
 51 stub InstallFilterHook@4
 52 stdcall -arch=win32 FtgRegisterIdleRoutine@20(ptr ptr long long long) FtgRegisterIdleRoutine
 52 stdcall -arch=win64 FtgRegisterIdleRoutine(ptr ptr long long long)
 53 stdcall -arch=win32 EnableIdleRoutine@8(ptr long) EnableIdleRoutine
 53 stdcall -arch=win64 EnableIdleRoutine(ptr long)
 54 stdcall -arch=win32 DeregisterIdleRoutine@4(ptr) DeregisterIdleRoutine
 54 stdcall -arch=win64 DeregisterIdleRoutine(ptr)
 55 stdcall -arch=win32 ChangeIdleRoutine@28(ptr ptr ptr long long long long) ChangeIdleRoutine
 55 stdcall -arch=win64 ChangeIdleRoutine(ptr ptr ptr long long long long)
 59 stdcall -arch=win32 MAPIGetDefaultMalloc@0() MAPIGetDefaultMalloc
 59 stdcall -arch=win64 MAPIGetDefaultMalloc()
 60 stdcall -arch=win32 CreateIProp@24(ptr ptr ptr ptr ptr ptr) CreateIProp
 60 stdcall -arch=win64 CreateIProp(ptr ptr ptr ptr ptr ptr)
 61 stdcall -arch=win32 CreateTable@36(ptr ptr ptr ptr ptr long long ptr ptr) CreateTable
 61 stdcall -arch=win64 CreateTable(ptr ptr ptr ptr ptr long long ptr ptr)
 62 stdcall -arch=win32 MNLS_lstrlenW@4(wstr) MNLS_lstrlenW
 62 stdcall -arch=win64 MNLS_lstrlenW(wstr)
 63 stdcall -arch=win32 MNLS_lstrcmpW@8(wstr wstr) MNLS_lstrcmpW
 63 stdcall -arch=win64 MNLS_lstrcmpW(wstr wstr)
 64 stdcall -arch=win32 MNLS_lstrcpyW@8(ptr wstr) MNLS_lstrcpyW
 64 stdcall -arch=win64 MNLS_lstrcpyW(ptr wstr)
 65 stdcall -arch=win32 MNLS_CompareStringW@24(long long wstr long wstr long) MNLS_CompareStringW
 65 stdcall -arch=win64 MNLS_CompareStringW(long long wstr long wstr long)
 66 stdcall -arch=win32 MNLS_MultiByteToWideChar@24(long long str long ptr long) kernel32.MultiByteToWideChar
 66 stdcall -arch=win64 MNLS_MultiByteToWideChar(long long str long ptr long) kernel32.MultiByteToWideChar
 67 stdcall -arch=win32 MNLS_WideCharToMultiByte@32(long long wstr long ptr long ptr ptr) kernel32.WideCharToMultiByte
 67 stdcall -arch=win64 MNLS_WideCharToMultiByte(long long wstr long ptr long ptr ptr) kernel32.WideCharToMultiByte
 68 stdcall -arch=win32 MNLS_IsBadStringPtrW@8(ptr long) kernel32.IsBadStringPtrW
 68 stdcall -arch=win64 MNLS_IsBadStringPtrW(ptr long) kernel32.IsBadStringPtrW
 72 stdcall -arch=win32 FEqualNames@8(ptr ptr) FEqualNames
 72 stdcall -arch=win64 FEqualNames(ptr ptr)
 73 stdcall -arch=win32 WrapStoreEntryID@24(long str long ptr ptr ptr) WrapStoreEntryID
 73 stdcall -arch=win64 WrapStoreEntryID(long str long ptr ptr ptr)
 74 stdcall -arch=win32 IsBadBoundedStringPtr@8(ptr long) IsBadBoundedStringPtr
 74 stdcall -arch=win64 IsBadBoundedStringPtr(ptr long)
 75 stdcall -arch=win32 HrQueryAllRows@24(ptr ptr ptr ptr long ptr) HrQueryAllRows
 75 stdcall -arch=win64 HrQueryAllRows(ptr ptr ptr ptr long ptr)
 76 stdcall -arch=win32 PropCopyMore@16(ptr ptr ptr ptr) PropCopyMore
 76 stdcall -arch=win64 PropCopyMore(ptr ptr ptr ptr)
 77 stdcall -arch=win32 UlPropSize@4(ptr) UlPropSize
 77 stdcall -arch=win64 UlPropSize(ptr)
 78 stdcall -arch=win32 FPropContainsProp@12(ptr ptr long) FPropContainsProp
 78 stdcall -arch=win64 FPropContainsProp(ptr ptr long)
 79 stdcall -arch=win32 FPropCompareProp@12(ptr long ptr) FPropCompareProp
 79 stdcall -arch=win64 FPropCompareProp(ptr long ptr)
 80 stdcall -arch=win32 LPropCompareProp@8(ptr ptr) LPropCompareProp
 80 stdcall -arch=win64 LPropCompareProp(ptr ptr)
 81 stdcall -arch=win32 HrAddColumns@16(ptr ptr ptr ptr) HrAddColumns
 81 stdcall -arch=win64 HrAddColumns(ptr ptr ptr ptr)
 82 stdcall -arch=win32 HrAddColumnsEx@20(ptr ptr ptr ptr ptr) HrAddColumnsEx
 82 stdcall -arch=win64 HrAddColumnsEx(ptr ptr ptr ptr ptr)
121 stdcall -arch=win32 -ret64 FtAddFt@16(int64 int64) MAPI32_FtAddFt
121 stdcall -arch=win64 -ret64 FtAddFt(int64 int64) MAPI32_FtAddFt
122 stdcall -arch=win32 -ret64 FtAdcFt@20(int64 int64 ptr) MAPI32_FtAdcFt
122 stdcall -arch=win64 -ret64 FtAdcFt(int64 int64 ptr) MAPI32_FtAdcFt
123 stdcall -arch=win32 -ret64 FtSubFt@16(int64 int64) MAPI32_FtSubFt
123 stdcall -arch=win64 -ret64 FtSubFt(int64 int64) MAPI32_FtSubFt
124 stdcall -arch=win32 -ret64 FtMulDw@12(long int64) MAPI32_FtMulDw
124 stdcall -arch=win64 -ret64 FtMulDw(long int64) MAPI32_FtMulDw
125 stdcall -arch=win32 -ret64 FtMulDwDw@8(long long) MAPI32_FtMulDwDw
125 stdcall -arch=win64 -ret64 FtMulDwDw(long long) MAPI32_FtMulDwDw
126 stdcall -arch=win32 -ret64 FtNegFt@8(int64) MAPI32_FtNegFt
126 stdcall -arch=win64 -ret64 FtNegFt(int64) MAPI32_FtNegFt
127 stdcall -arch=win32 -ret64 FtDivFtBogus@20(int64 int64 long) MAPI32_FtDivFtBogus
127 stdcall -arch=win64 -ret64 FtDivFtBogus(int64 int64 long) MAPI32_FtDivFtBogus
128 stdcall -arch=win32 UlAddRef@4(ptr) UlAddRef
128 stdcall -arch=win64 UlAddRef(ptr)
129 stdcall -arch=win32 UlRelease@4(ptr) UlRelease
129 stdcall -arch=win64 UlRelease(ptr)
130 stdcall -arch=win32 SzFindCh@8(str long) shlwapi.StrChrA
130 stdcall -arch=win64 SzFindCh(str long) shlwapi.StrChrA
131 stdcall -arch=win32 SzFindLastCh@8(str long) MAPI32_SzFindLastCh
131 stdcall -arch=win64 SzFindLastCh(str long) MAPI32_SzFindLastCh
132 stdcall -arch=win32 SzFindSz@8(str str) shlwapi.StrStrA
132 stdcall -arch=win64 SzFindSz(str str) shlwapi.StrStrA
133 stdcall -arch=win32 UFromSz@4(str) UFromSz
133 stdcall -arch=win64 UFromSz(str)
135 stdcall -arch=win32 HrGetOneProp@12(ptr long ptr) HrGetOneProp
135 stdcall -arch=win64 HrGetOneProp(ptr long ptr)
136 stdcall -arch=win32 HrSetOneProp@8(ptr ptr) HrSetOneProp
136 stdcall -arch=win64 HrSetOneProp(ptr ptr)
137 stdcall -arch=win32 FPropExists@8(ptr long) FPropExists
137 stdcall -arch=win64 FPropExists(ptr long)
138 stdcall -arch=win32 PpropFindProp@12(ptr long long) PpropFindProp
138 stdcall -arch=win64 PpropFindProp(ptr long long)
139 stdcall -arch=win32 FreePadrlist@4(ptr) FreePadrlist
139 stdcall -arch=win64 FreePadrlist(ptr)
140 stdcall -arch=win32 FreeProws@4(ptr) FreeProws
140 stdcall -arch=win64 FreeProws(ptr)
141 stdcall -arch=win32 HrSzFromEntryID@12(long ptr ptr) HrSzFromEntryID
141 stdcall -arch=win64 HrSzFromEntryID(long ptr ptr)
142 stdcall -arch=win32 HrEntryIDFromSz@12(str ptr ptr) HrEntryIDFromSz
142 stdcall -arch=win64 HrEntryIDFromSz(str ptr ptr)
143 stdcall -arch=win32 HrComposeEID@28(ptr long ptr long ptr ptr ptr) HrComposeEID
143 stdcall -arch=win64 HrComposeEID(ptr long ptr long ptr ptr ptr)
144 stdcall -arch=win32 HrDecomposeEID@28(ptr long ptr ptr ptr ptr ptr) HrDecomposeEID
144 stdcall -arch=win64 HrDecomposeEID(ptr long ptr ptr ptr ptr ptr)
145 stdcall -arch=win32 HrComposeMsgID@24(ptr long ptr long ptr ptr) HrComposeMsgID
145 stdcall -arch=win64 HrComposeMsgID(ptr long ptr long ptr ptr)
146 stdcall -arch=win32 HrDecomposeMsgID@24(ptr str ptr ptr ptr ptr) HrDecomposeMsgID
146 stdcall -arch=win64 HrDecomposeMsgID(ptr str ptr ptr ptr ptr)
147 stdcall -arch=win32 OpenStreamOnFile@24(ptr ptr long ptr ptr ptr) OpenStreamOnFile
147 stdcall -arch=win64 OpenStreamOnFile(ptr ptr long ptr ptr ptr)
148 stdcall -arch=win32 OpenStreamOnFile(ptr ptr long ptr ptr ptr)
149 stdcall -arch=win32 OpenTnefStream@28(ptr ptr str long ptr long ptr) OpenTnefStream
149 stdcall -arch=win64 OpenTnefStream(ptr ptr str long ptr long ptr)
150 stdcall -arch=win32 OpenTnefStream(ptr ptr str long ptr long ptr)
151 stdcall -arch=win32 OpenTnefStreamEx@32(ptr ptr str long ptr long ptr ptr) OpenTnefStreamEx
151 stdcall -arch=win64 OpenTnefStreamEx(ptr ptr str long ptr long ptr ptr)
152 stdcall -arch=win32 OpenTnefStreamEx(ptr ptr str long ptr long ptr ptr)
153 stdcall -arch=win32 GetTnefStreamCodepage@12(ptr ptr ptr) GetTnefStreamCodepage
153 stdcall -arch=win64 GetTnefStreamCodepage(ptr ptr ptr)
154 stdcall -arch=win32 GetTnefStreamCodepage(ptr ptr ptr)
155 stdcall -arch=win32 UlFromSzHex@4(wstr) UlFromSzHex
155 stdcall -arch=win64 UlFromSzHex(wstr)
156 stub UNKOBJ_ScAllocate@12
157 stub UNKOBJ_ScAllocateMore@16
158 stub UNKOBJ_Free@8
159 stub UNKOBJ_FreeRows@8
160 stub UNKOBJ_ScCOAllocate@12
161 stub UNKOBJ_ScCOReallocate@12
162 stub UNKOBJ_COFree@8
163 stub UNKOBJ_ScSzFromIdsAlloc@20
164 stdcall -arch=win32 ScCountNotifications@12(long ptr ptr) ScCountNotifications
164 stdcall -arch=win64 ScCountNotifications(long ptr ptr)
165 stdcall -arch=win32 ScCopyNotifications@16(long ptr ptr ptr) ScCopyNotifications
165 stdcall -arch=win64 ScCopyNotifications(long ptr ptr ptr)
166 stdcall -arch=win32 ScRelocNotifications@20(long ptr ptr ptr ptr) ScRelocNotifications
166 stdcall -arch=win64 ScRelocNotifications(long ptr ptr ptr ptr)
170 stdcall -arch=win32 ScCountProps@12(long ptr ptr) ScCountProps
170 stdcall -arch=win64 ScCountProps(long ptr ptr)
171 stdcall -arch=win32 ScCopyProps@16(long ptr ptr ptr) ScCopyProps
171 stdcall -arch=win64 ScCopyProps(long ptr ptr ptr)
172 stdcall -arch=win32 ScRelocProps@20(long ptr ptr ptr ptr) ScRelocProps
172 stdcall -arch=win64 ScRelocProps(long ptr ptr ptr ptr)
173 stdcall -arch=win32 LpValFindProp@12(long long ptr) LpValFindProp
173 stdcall -arch=win64 LpValFindProp(long long ptr)
174 stdcall -arch=win32 ScDupPropset@16(long ptr ptr ptr) ScDupPropset
174 stdcall -arch=win64 ScDupPropset(long ptr ptr ptr)
175 stdcall FBadRglpszA@8(ptr long) FBadRglpszA
176 stdcall -arch=win32 FBadRglpszW@8(ptr long) FBadRglpszW
176 stdcall -arch=win64 FBadRglpszW(ptr long)
177 stdcall -arch=win32 FBadRowSet@4(ptr) FBadRowSet
177 stdcall -arch=win64 FBadRowSet(ptr)
178 stdcall -arch=win32 FBadRglpNameID@8(ptr long) FBadRglpNameID
178 stdcall -arch=win64 FBadRglpNameID(ptr long)
179 stdcall -arch=win32 FBadPropTag@4(long) FBadPropTag
179 stdcall -arch=win64 FBadPropTag(long)
180 stdcall -arch=win32 FBadRow@4(ptr) FBadRow
180 stdcall -arch=win64 FBadRow(ptr)
181 stdcall -arch=win32 FBadProp@4(ptr) FBadProp
181 stdcall -arch=win64 FBadProp(ptr)
182 stdcall -arch=win32 FBadColumnSet@4(ptr) FBadColumnSet
182 stdcall -arch=win64 FBadColumnSet(ptr)
183 stdcall -arch=win32 RTFSync@12(ptr long ptr) RTFSync
183 stdcall -arch=win64 RTFSync(ptr long ptr)
184 stdcall -arch=win32 RTFSync(ptr long ptr)
185 stdcall -arch=win32 WrapCompressedRTFStream@12(ptr long ptr) WrapCompressedRTFStream
185 stdcall -arch=win64 WrapCompressedRTFStream(ptr long ptr)
186 stdcall -arch=win32 WrapCompressedRTFStream(ptr long ptr)
187 stub __ValidateParameters@8
188 stub __CPPValidateParameters@8
189 stdcall -arch=win32 FBadSortOrderSet@4(ptr) FBadSortOrderSet
189 stdcall -arch=win64 FBadSortOrderSet(ptr)
190 stdcall -arch=win32 FBadEntryList@4(ptr) FBadEntryList
190 stdcall -arch=win64 FBadEntryList(ptr)
191 stdcall -arch=win32 FBadRestriction@4(ptr) FBadRestriction
191 stdcall -arch=win64 FBadRestriction(ptr)
192 stdcall -arch=win32 ScUNCFromLocalPath@12(str ptr long) ScUNCFromLocalPath
192 stdcall -arch=win64 ScUNCFromLocalPath(str ptr long)
193 stdcall -arch=win32 ScLocalPathFromUNC@12(str ptr long) ScLocalPathFromUNC
193 stdcall -arch=win64 ScLocalPathFromUNC(str ptr long)
194 stdcall -arch=win32 HrIStorageFromStream@16(ptr ptr long ptr) HrIStorageFromStream
194 stdcall -arch=win64 HrIStorageFromStream(ptr ptr long ptr)
195 stdcall -arch=win32 HrValidateIPMSubtree@20(ptr long ptr ptr ptr) HrValidateIPMSubtree
195 stdcall -arch=win64 HrValidateIPMSubtree(ptr long ptr ptr ptr)
196 stdcall -arch=win32 OpenIMsgSession@12(ptr long ptr) OpenIMsgSession
196 stdcall -arch=win64 OpenIMsgSession(ptr long ptr)
197 stdcall -arch=win32 CloseIMsgSession@4(ptr) CloseIMsgSession
197 stdcall -arch=win64 CloseIMsgSession(ptr)
198 stdcall -arch=win32 OpenIMsgOnIStg@44(ptr ptr ptr ptr ptr ptr ptr ptr long long ptr) OpenIMsgOnIStg
198 stdcall -arch=win64 OpenIMsgOnIStg(ptr ptr ptr ptr ptr ptr ptr ptr long long ptr)
199 stdcall -arch=win32 SetAttribIMsgOnIStg@16(ptr ptr ptr ptr) SetAttribIMsgOnIStg
199 stdcall -arch=win64 SetAttribIMsgOnIStg(ptr ptr ptr ptr)
200 stdcall -arch=win32 GetAttribIMsgOnIStg@12(ptr ptr ptr) GetAttribIMsgOnIStg
200 stdcall -arch=win64 GetAttribIMsgOnIStg(ptr ptr ptr)
201 stdcall -arch=win32 MapStorageSCode@4(long) MapStorageSCode
201 stdcall -arch=win64 MapStorageSCode(long)
202 stub ScMAPIXFromCMC
203 stdcall ScMAPIXFromSMAPI(long long ptr ptr)
204 stub EncodeID@12
205 stub FDecodeID@12
206 stub CchOfEncoding@4
207 stdcall CbOfEncoded@4(str) CbOfEncoded
208 stdcall MAPISendDocuments(long str str str long)
209 stdcall MAPILogon(long str str long long ptr)
210 stdcall MAPILogoff(ptr long long long)
211 stdcall MAPISendMail(ptr long ptr long long)
212 stdcall MAPISaveMail(ptr long ptr long long str)
213 stdcall MAPIReadMail(ptr long str long long ptr)
214 stdcall MAPIFindNext(ptr long str str long long ptr)
215 stdcall MAPIDeleteMail(ptr long str long long)
217 stdcall MAPIAddress(ptr long str long str long ptr long long ptr ptr)
218 stdcall MAPIDetails(ptr long ptr long long)
219 stdcall MAPIResolveName(ptr long str long long ptr)
220 stub BMAPISendMail
221 stub BMAPISaveMail
222 stub BMAPIReadMail
223 stub BMAPIGetReadMail
224 stub BMAPIFindNext
225 stub BMAPIAddress
226 stub BMAPIGetAddress
227 stub BMAPIDetails
228 stub BMAPIResolveName
229 stdcall cmc_act_on(long ptr long long long ptr)
230 stdcall cmc_free(ptr)
231 stdcall cmc_list(long str long ptr ptr long ptr ptr)
232 stdcall cmc_logoff(long long long ptr)
233 stdcall cmc_logon(str str str str long long long ptr ptr)
234 stdcall cmc_look_up(long ptr long long ptr ptr ptr)
235 stdcall cmc_query_configuration(long long ptr ptr)
236 stdcall cmc_read(long ptr long ptr long ptr)
237 stdcall cmc_send(long ptr long long ptr)
238 stdcall cmc_send_documents(str str str long str str str long)
239 stdcall -arch=win32 HrDispatchNotifications@4(long) HrDispatchNotifications
239 stdcall -arch=win64 HrDispatchNotifications(long)
241 stub HrValidateParameters@8
243 stdcall -arch=win64 HrValidateParametersValist(long ptr)
244 stdcall -arch=win32 ScCreateConversationIndex@16(long ptr ptr ptr) ScCreateConversationIndex
244 stdcall -arch=win64 ScCreateConversationIndex(long ptr ptr ptr)
246 stdcall -arch=win32 HrGetOmiProvidersFlags(long ptr)
247 stdcall -arch=win32 HrGetOmiProvidersFlags@8(long ptr) HrGetOmiProvidersFlags
247 stdcall -arch=win64 HrGetOmiProvidersFlags(long ptr)
248 stdcall -arch=win32 HrSetOmiProvidersFlagsInvalid(long)
249 stdcall -arch=win32 HrSetOmiProvidersFlagsInvalid@4(long) HrSetOmiProvidersFlagsInvalid
249 stdcall -arch=win64 HrSetOmiProvidersFlagsInvalid(long)
250 stdcall -arch=win32 GetOutlookVersion()
251 stdcall -arch=win32 GetOutlookVersion@0() GetOutlookVersion
251 stdcall -arch=win64 GetOutlookVersion()
252 stdcall -arch=win32 FixMAPI()
253 stdcall -arch=win32 FixMAPI@0() FixMAPI
253 stdcall -arch=win64 FixMAPI()
254 stdcall -arch=win32 FGetComponentPath(str str ptr long long)
255 stdcall -arch=win32 FGetComponentPath@20(str str ptr long long) FGetComponentPath
255 stdcall -arch=win64 FGetComponentPath(str str ptr long long)
256 stdcall MAPISendMailW(ptr long ptr long long)
