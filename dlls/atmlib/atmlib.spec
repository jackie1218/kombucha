@ stdcall ATMAddFont(str long str str) ATMAddFontA
@ stdcall ATMAddFontA(str long str str)
@ stdcall ATMAddFontEx(str long str str long) ATMAddFontExA
@ stdcall ATMAddFontExA(str long str str long)
@ stdcall ATMAddFontExW(wstr long wstr wstr long)
@ stdcall ATMAddFontW(wstr long wstr wstr)
@ stdcall ATMBBoxBaseXYShowText(ptr long long long str long ptr long long ptr long long) ATMBBoxBaseXYShowTextA
@ stdcall ATMBBoxBaseXYShowTextA(ptr long long long str long ptr long long ptr long long)
@ stdcall ATMBBoxBaseXYShowTextW(ptr long long long wstr long ptr long long ptr long long)
@ stdcall ATMBeginFontChange()
@ stdcall ATMClient(long)
@ stdcall ATMEndFontChange()
@ stdcall ATMEnumFonts(ptr ptr) ATMEnumFontsA
@ stdcall ATMEnumFontsA(ptr ptr)
@ stdcall ATMEnumFontsW(ptr ptr)
@ stdcall ATMEnumMMFonts(ptr ptr long) ATMEnumMMFontsA
@ stdcall ATMEnumMMFontsA(ptr ptr long)
@ stdcall ATMEnumMMFontsW(ptr ptr long)
@ stdcall ATMFinish()
@ stdcall ATMFontAvailable(str long long long long ptr) ATMFontAvailableA
@ stdcall ATMFontAvailableA(str long long long long ptr)
@ stdcall ATMFontAvailableW(wstr long long long long ptr)
@ stdcall ATMFontSelected(ptr)
@ stdcall ATMFontStatus(str long str str) ATMFontStatusA
@ stdcall ATMFontStatusA(str long str str)
@ stdcall ATMFontStatusW(wstr long wstr wstr)
@ stdcall ATMForceFontChange()
@ stdcall ATMGetBuildStr(str)
@ stdcall ATMGetBuildStrA(str long)
@ stdcall ATMGetBuildStrW(wstr long)
@ stdcall ATMGetFontBBox(ptr ptr)
@ stdcall ATMGetFontInfo(str long ptr ptr ptr) ATMGetFontInfoA
@ stdcall ATMGetFontInfoA(str long ptr ptr ptr)
@ stdcall ATMGetFontInfoW(wstr long ptr ptr ptr)
@ stdcall ATMGetFontPaths(str ptr) ATMGetFontPathsA
@ stdcall ATMGetFontPathsA(str ptr)
@ stdcall ATMGetFontPathsW(wstr ptr)
@ stdcall ATMGetGlyphList(ptr ptr ptr) ATMGetGlyphListA
@ stdcall ATMGetGlyphListA(ptr ptr ptr)
@ stdcall ATMGetGlyphListW(ptr ptr ptr)
@ stdcall ATMGetMenuName(ptr str) ATMGetMenuNameA
@ stdcall ATMGetMenuNameA(ptr str)
@ stdcall ATMGetMenuNameW(ptr wstr)
@ stdcall ATMGetNtmFields(ptr ptr ptr) ATMGetNtmFieldsA
@ stdcall ATMGetNtmFieldsA(ptr ptr ptr)
@ stdcall ATMGetNtmFieldsW(ptr ptr ptr)
@ stdcall ATMGetOutline(ptr long ptr ptr ptr ptr ptr ptr) ATMGetOutlineA
@ stdcall ATMGetOutlineA(ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall ATMGetOutlineW(ptr long ptr ptr ptr ptr ptr ptr)
@ stdcall ATMGetPostScriptName(ptr str) ATMGetPostScriptNameA
@ stdcall ATMGetPostScriptNameA(ptr str)
@ stdcall ATMGetPostScriptNameW(ptr wstr)
@ stdcall ATMGetVersion()
@ stdcall ATMGetVersionEx(ptr) ATMGetVersionExA
@ stdcall ATMGetVersionExA(ptr)
@ stdcall ATMGetVersionExW(ptr)
@ stdcall ATMInstallSubstFontA(str str)
@ stdcall ATMInstallSubstFontW(wstr wstr)
@ stdcall ATMMakePFM(str str str str) ATMMakePFMA
@ stdcall ATMMakePFMA(str str str str)
@ stdcall ATMMakePFMW(wstr wstr wstr wstr)
@ stdcall ATMMakePSS(str str str long) ATMMakePSSA
@ stdcall ATMMakePSSA(str str str long)
@ stdcall ATMMakePSSW(wstr wstr wstr long)
@ stdcall ATMProperlyLoaded()
@ stdcall ATMRemoveFont(str long) ATMRemoveFontA
@ stdcall ATMRemoveFontA(str long)
@ stdcall ATMRemoveFontW(wstr long)
@ stdcall ATMRemoveSubstFontA(str)
@ stdcall ATMRemoveSubstFontW(wstr)
@ stdcall ATMSelectEncoding(ptr long)
@ stdcall ATMSelectObject(ptr ptr long ptr)
@ stdcall ATMSetFlags(long long)
@ stdcall ATMXYShowText(ptr long long str long ptr long long long) ATMXYShowTextA
@ stdcall ATMXYShowTextA(ptr long long str long ptr long long long)
@ stdcall ATMXYShowTextW(ptr long long wstr long ptr long long long)
