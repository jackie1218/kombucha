100 stdcall DwmpDxGetWindowSharedSurface(ptr int64 ptr long ptr ptr ptr)
101 stdcall DwmpDxUpdateWindowSharedSurface(ptr int64 long ptr ptr)
102 stdcall DwmEnableComposition(long)
103 stdcall -noname DwmpRestartComposition()
104 stdcall -noname DwmpSetColorizationColor(long long long)
105 stdcall -noname DwmpStartOrStopFlip3D()
106 stdcall -noname DwmpIsCompositionCapable(long ptr)
107 stdcall -noname DwmpGetGlobalState(ptr)
108 stdcall -noname DwmpEnableRedirection(long)
109 stdcall -noname DwmpOpenGraphicsStream(ptr ptr)
110 stdcall -noname DwmpCloseGraphicsStream()
112 stdcall -noname DwmpSetGraphicsStreamTransformHint(ptr)
113 stub -noname DwmpActivateLivePreview
114 stub -noname DwmpQueryThumbnailType
115 stub -noname DwmpStartupViaUserInit
118 stub -noname DwmpGetAssessment
119 stub -noname DwmpGetAssessmentUsage
120 stub -noname DwmpSetAssessmentUsage
121 stub -noname DwmpIsSessionDWM
124 stub -noname DwmpRegisterThumbnail
125 stdcall DwmpDxBindSwapChain(ptr ptr long)
126 stdcall DwmpDxUnbindSwapChain(ptr ptr)
127 stdcall DwmpGetColorizationParameters(ptr)
128 stdcall DwmpDxgiIsThreadDesktopComposited(ptr)
129 stub -noname DwmpDxgiDisableRedirection
130 stub -noname DwmpDxgiEnableRedirection
131 stdcall DwmpSetColorizationParameters(ptr long)
132 stdcall -noname DwmpGetCompositionTimingInfoEx(ptr ptr)
133 stdcall DwmGetUnmetTabRequirements(ptr ptr)
134 stub -noname DwmpDxSetContentHostingInformation
135 stdcall DwmpRenderFlick(long int64)
136 stdcall DwmpAllocateSecurityDescriptor(ptr long)
137 stdcall DwmpFreeSecurityDescriptor(ptr)
138 stub @
139 stub @
140 stub @
141 stub @
142 stub @
143 stdcall DwmpEnableDDASupport()
144 stub @
145 stub @
146 stub @
147 stub @
148 stub @
150 stub @
151 stub @
152 stub @
153 stub @
154 stub @
155 stub @
156 stdcall DwmTetherTextContact(long long int64 long)
157 stub @
158 stub @
159 stub @
160 stub @
161 stub @
162 stub @
163 stub @
164 stub @
183 stdcall DwmpUpdateProxyWindowForCapture(ptr ptr)

@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall DwmAttachMilContent(ptr)
@ stdcall DwmDefWindowProc(ptr long ptr ptr ptr)
@ stdcall DwmDetachMilContent(ptr)
@ stdcall DwmEnableBlurBehindWindow(ptr ptr)
@ stdcall DwmEnableMMCSS(long)
@ stdcall DwmExtendFrameIntoClientArea(ptr ptr)
@ stdcall DwmFlush()
@ stdcall DwmGetColorizationColor(ptr ptr)
@ stdcall DwmGetCompositionTimingInfo(ptr ptr)
@ stdcall DwmGetGraphicsStreamClient(long ptr)
@ stdcall DwmGetGraphicsStreamTransformHint(long ptr)
@ stdcall DwmGetTransportAttributes(ptr ptr ptr)
@ stdcall DwmGetWindowAttribute(ptr long ptr long)
@ stdcall DwmInvalidateIconicBitmaps(ptr)
@ stdcall DwmIsCompositionEnabled(ptr)
@ stdcall DwmModifyPreviousDxFrameDuration(ptr long long)
@ stdcall DwmQueryThumbnailSourceSize(ptr ptr)
@ stdcall DwmRegisterThumbnail(ptr ptr ptr)
@ stdcall DwmRenderGesture(long long ptr ptr)
@ stdcall DwmSetDxFrameDuration(ptr long)
@ stdcall DwmSetIconicLivePreviewBitmap(ptr ptr ptr long)
@ stdcall DwmSetIconicThumbnail(ptr ptr long)
@ stdcall DwmSetPresentParameters(ptr ptr)
@ stdcall DwmSetWindowAttribute(ptr long ptr long)
@ stdcall DwmShowContact(long long)
@ stdcall DwmTetherContact(long long int64)
@ stdcall DwmTransitionOwnedWindow(ptr long)
@ stdcall DwmUnregisterThumbnail(ptr)
@ stdcall DwmUpdateThumbnailProperties(ptr ptr)
