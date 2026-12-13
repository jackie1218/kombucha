2 extern IID_IRichEditOle
3 extern IID_IRichEditOleCallback
4 stdcall CreateTextServices(ptr ptr ptr) riched20.CreateTextServices
5 extern IID_ITextServices riched20.IID_ITextServices
6 extern IID_ITextHost riched20.IID_ITextHost
7 extern IID_ITextHost2 riched20.IID_ITextHost2
8 stdcall REExtendedRegisterClass() riched20.REExtendedRegisterClass
9 stdcall RichEdit10ANSIWndProc(ptr long long long) riched20.RichEdit10ANSIWndProc
10 stdcall RichEditANSIWndProc(ptr long long long) riched20.RichEditANSIWndProc
11 stdcall SetCustomTextOutHandlerEx(ptr long)
12 stdcall -private DllGetVersion(ptr)
13 stdcall RichEditWndProc(ptr long long long)
14 stub RichListBoxWndProc
15 stub RichComboBoxWndProc
17 stdcall MathBuildUp(ptr ptr long)
18 stdcall MathBuildDown(ptr ptr long)
19 stdcall MathTranslate(ptr long)
21 stdcall GetMathAlphanumericCode(long ptr)
22 stdcall GetMathAlphanumeric(long long)
24 extern IID_ITextDocument2
25 extern IID_ITextServices2
26 stdcall -private DllGetActivationFactory(ptr ptr)
32 extern IID_IRicheditWindowlessAccessibility
33 extern IID_IRicheditUiaOverrides
35 stdcall ShutdownTextServices(ptr)
36 stdcall SetTextServicesDpiCalculationOverride(ptr ptr)
37 extern IID_IRicheditUiaNotificationOverrides
@ stdcall -arch=win32 _DisableOleinitCheck@0() DisableOleinitCheck
@ stdcall -arch=win64 DisableOleinitCheck()
