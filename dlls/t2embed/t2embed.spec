@ stdcall TTCharToUnicode(long ptr long ptr long long)
@ stdcall TTDeleteEmbeddedFont(long long ptr)
@ stdcall TTEmbedFont(long long long ptr ptr ptr ptr ptr long long ptr)
@ stdcall TTEmbedFontFromFileA(long str long long long ptr ptr ptr ptr ptr long long ptr)
@ stdcall TTEnableEmbeddingForFacename(str long)
@ stdcall TTGetEmbeddedFontInfo(long ptr long ptr ptr ptr ptr)
@ stdcall TTGetEmbeddingType(long ptr)
@ stdcall TTIsEmbeddingEnabled(long ptr)
@ stdcall TTIsEmbeddingEnabledForFacename(str ptr)
@ stdcall TTLoadEmbeddedFont(ptr long ptr long ptr ptr ptr wstr str ptr)
@ stdcall TTRunValidationTests(long ptr)
@ stdcall _TTCharToUnicode@24(long ptr long ptr long long) TTCharToUnicode
@ stdcall _TTDeleteEmbeddedFont@12(long long ptr) TTDeleteEmbeddedFont
@ stdcall _TTEmbedFont@44(long long long ptr ptr ptr ptr ptr long long ptr) TTEmbedFont
@ stdcall _TTEmbedFontFromFileA@52(long str long long long ptr ptr ptr ptr ptr long long ptr) TTEmbedFontFromFileA
@ stdcall _TTEnableEmbeddingForFacename@8(str long) TTEnableEmbeddingForFacename
@ stdcall _TTGetEmbeddedFontInfo@28(long ptr long ptr ptr ptr ptr) TTGetEmbeddedFontInfo
@ stdcall _TTGetEmbeddingType@8(long ptr) TTGetEmbeddingType
@ stdcall _TTIsEmbeddingEnabled@8(long ptr) TTIsEmbeddingEnabled
@ stdcall _TTIsEmbeddingEnabledForFacename@8(str ptr) TTIsEmbeddingEnabledForFacename
@ stdcall _TTLoadEmbeddedFont@40(ptr long ptr long ptr ptr ptr wstr str ptr) TTLoadEmbeddedFont
@ stdcall _TTRunValidationTests@8(long ptr) TTRunValidationTests
@ stdcall TTEmbedFontEx(long long long ptr ptr ptr ptr ptr long long ptr)
@ stdcall TTRunValidationTestsEx(long ptr)
@ stdcall TTGetNewFontName(ptr ptr long ptr long)
