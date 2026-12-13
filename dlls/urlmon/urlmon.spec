# Up until Windows 2000 these APIs have hardcoded ordinals.
# Keep it that way for compatibility.
1 stdcall CDLGetLongPathNameA(str str long)
2 stdcall CDLGetLongPathNameW(wstr wstr long)
# IsJITInProgress has a hardcoded ordinal on WinME and Windows 2000
3 stdcall IsJITInProgress()

@ stdcall AsyncGetClassBits(ptr wstr wstr long long wstr ptr long ptr long long)
@ stdcall AsyncInstallDistributionUnit(wstr wstr wstr long long wstr ptr ptr long)
@ stdcall BindAsyncMoniker(ptr long ptr ptr ptr)
@ stdcall CAuthenticateHostUI_CreateInstance(ptr ptr ptr)
@ stdcall CORPolicyProvider(ptr)
@ stdcall CoGetClassObjectFromURL(ptr wstr long long wstr ptr long ptr ptr ptr)
@ stdcall CoInstall(ptr long ptr ptr ptr)
@ stdcall CoInternetCanonicalizeIUri(ptr long ptr)
@ stdcall CoInternetCombineIUri(ptr ptr long ptr long)
@ stdcall CoInternetCombineUrl(wstr wstr long ptr long ptr long)
@ stdcall CoInternetCombineUrlEx(ptr wstr long ptr long)
@ stdcall CoInternetCompareUrl(wstr wstr long)
@ stdcall CoInternetCreateSecurityManager(ptr ptr long)
@ stdcall CoInternetCreateZoneManager(ptr ptr long)
@ stdcall CoInternetFeatureSettingsChanged()
@ stdcall CoInternetGetMobileBrowserAppCompatMode(ptr)
@ stdcall CoInternetGetMobileBrowserForceDesktopMode(ptr)
@ stdcall CoInternetGetProtocolFlags(wstr ptr long)
@ stdcall CoInternetGetSecurityUrl(wstr ptr long long)
@ stdcall CoInternetGetSecurityUrlEx(ptr ptr long long)
@ stdcall CoInternetGetSession(long ptr long)
@ stdcall CoInternetIsFeatureEnabled(long long)
@ stdcall CoInternetIsFeatureEnabledForIUri(long long ptr ptr)
@ stdcall CoInternetIsFeatureEnabledForUrl(long long wstr ptr)
@ stdcall CoInternetIsFeatureZoneElevationEnabled(wstr wstr ptr long)
@ stdcall CoInternetParseIUri(ptr long long ptr long ptr long)
@ stdcall CoInternetParseUrl(wstr long long ptr long ptr long)
@ stdcall CoInternetQueryInfo(wstr long long ptr long ptr long)
@ stdcall CoInternetSetFeatureEnabled(long long long)
@ stdcall CoInternetSetMobileBrowserAppCompatMode(long)
@ stdcall CoInternetSetMobileBrowserForceDesktopMode(long)
@ stdcall CompareSecurityIds(ptr long ptr long long)
@ stdcall CompatFlagsFromClsid(ptr ptr ptr)
@ stdcall CopyBindInfo(ptr ptr)
@ stdcall CopyStgMedium(ptr ptr)
@ stdcall CreateAsyncBindCtx(long ptr ptr ptr)
@ stdcall CreateAsyncBindCtxEx(ptr long ptr ptr ptr long)
@ stdcall CreateFormatEnumerator(long ptr ptr)
@ stdcall CreateIUriBuilder(ptr long long ptr) iertutil.CreateIUriBuilder
@ stdcall CreateURLMoniker(ptr wstr ptr)
@ stdcall CreateURLMonikerEx(ptr wstr ptr long)
@ stdcall CreateURLMonikerEx2(ptr ptr ptr long)
@ stdcall CreateUri(wstr long long ptr) iertutil.CreateUri
@ stdcall CreateUriFromMultiByteString(str long long long long ptr) iertutil.CreateUriFromMultiByteString
@ stdcall CreateUriPriv(wstr wstr long long wstr long long ptr) iertutil.CreateUriPriv
@ stdcall CreateUriWithFragment(wstr wstr long long ptr) iertutil.CreateUriWithFragment
@ stdcall -private DllCanUnloadNow()
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllInstall(long wstr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllRegisterServerEx()
@ stdcall -private DllUnregisterServer()
@ stdcall Extract(ptr str)
@ stdcall FaultInIEFeature(long ptr ptr long)
@ stdcall FileBearsMarkOfTheWeb(wstr ptr)
@ stdcall FindMediaType(str ptr)
@ stdcall FindMediaTypeClass(ptr str ptr long)
@ stdcall FindMimeFromData(ptr wstr ptr long wstr long ptr long)
@ stdcall GetAddSitesFileUrl(ptr)
@ stdcall GetClassFileOrMime(ptr wstr ptr long wstr long ptr)
@ stdcall GetClassURL(wstr ptr)
@ stdcall GetComponentIDFromCLSSPEC(ptr ptr)
@ stdcall GetIDNFlagsForUri(ptr)
@ stdcall GetIUriPriv(ptr ptr)
@ stdcall GetIUriPriv2(ptr ptr) iertutil.GetIUriPriv2
@ stdcall GetLabelsFromNamedHost(wstr long ptr ptr ptr)
@ stdcall GetMarkOfTheWeb(str str long ptr)
@ stdcall GetPortFromUrlScheme(long ptr) iertutil.GetPortFromUrlScheme
@ stdcall GetPropertyFromName(wstr ptr) iertutil.GetPropertyFromName
@ stdcall GetPropertyName(long) iertutil.GetPropertyName
@ stdcall GetSoftwareUpdateInfo(wstr ptr)
@ stdcall GetUrlmonThreadNotificationHwnd()
@ stdcall GetZoneFromAlternateDataStreamEx(wstr ptr)
@ stdcall HlinkGoBack(ptr)
@ stdcall HlinkGoForward(ptr)
@ stdcall HlinkNavigateMoniker(ptr ptr)
@ stdcall HlinkNavigateString(ptr wstr)
@ stdcall HlinkSimpleNavigateToMoniker(ptr wstr wstr ptr ptr ptr long long)
@ stdcall HlinkSimpleNavigateToString(wstr wstr wstr ptr ptr ptr long long)
@ stdcall IECompatLogCSSFix(wstr wstr long)
@ stdcall IEGetUserPrivateNamespaceName()
@ stdcall IEInstallScope(ptr)
@ stdcall IntlPercentEncodeNormalize(wstr long ptr ptr) iertutil.IntlPercentEncodeNormalize
@ stdcall IsAsyncMoniker(ptr)
@ stdcall IsDWORDProperty(long) iertutil.IsDWORDProperty
@ stdcall IsIntranetAvailable()
@ stdcall IsLoggingEnabledA(str)
@ stdcall IsLoggingEnabledW(wstr)
@ stdcall IsStringProperty(long) iertutil.IsStringProperty
@ stdcall IsValidURL(ptr wstr long)
@ stdcall MkParseDisplayNameEx(ptr wstr ptr ptr)
@ stdcall ObtainUserAgentString(long str ptr)
@ stdcall PrivateCoInstall(ptr long ptr ptr ptr)
@ stdcall QueryAssociations(long long wstr ptr)
@ stdcall QueryClsidAssociation(long wstr ptr)
@ stdcall RegisterBindStatusCallback(ptr ptr ptr long)
@ stdcall RegisterFormatEnumerator(ptr ptr long)
@ stdcall RegisterMediaTypeClass(ptr long ptr ptr long)
@ stdcall RegisterMediaTypes(long ptr ptr)
@ stdcall RegisterWebPlatformPermanentSecurityManager(ptr)
@ stdcall ReleaseBindInfo(ptr)
@ stdcall RestrictHTTP2(long)
@ stdcall RevokeBindStatusCallback(ptr ptr)
@ stdcall RevokeFormatEnumerator(ptr ptr)
@ stdcall SetAccessForIEAppContainer(long long long)
@ stdcall SetSoftwareUpdateAdvertisementState(wstr long long long)
@ stdcall ShouldDisplayPunycodeForUri(ptr)
@ stdcall ShouldShowIntranetWarningSecband(long)
@ stdcall ShowTrustAlertDialog(long ptr ptr wstr)
@ stdcall URLDownloadA(ptr str str long ptr)
@ stdcall URLDownloadToCacheFileA(ptr str str long long ptr)
@ stdcall URLDownloadToCacheFileW(ptr wstr wstr long long ptr)
@ stdcall URLDownloadToFileA(ptr str str long ptr)
@ stdcall URLDownloadToFileW(ptr wstr wstr long ptr)
@ stdcall URLDownloadW(ptr wstr wstr long ptr)
@ stdcall URLOpenBlockingStreamA(ptr str ptr long ptr)
@ stdcall URLOpenBlockingStreamW(ptr wstr ptr long ptr)
@ stdcall URLOpenPullStreamA(ptr str long ptr)
@ stdcall URLOpenPullStreamW(ptr wstr long ptr)
@ stdcall URLOpenStreamA(ptr str long ptr)
@ stdcall URLOpenStreamW(ptr wstr long ptr)
@ stdcall UnregisterWebPlatformPermanentSecurityManager()
@ stdcall UrlMkBuildVersion()
@ stdcall UrlMkGetSessionOption(long ptr long ptr long)
@ stdcall UrlMkSetSessionOption(long ptr long long)
@ stdcall UrlmonCleanupCurrentThread()
@ stdcall WriteHitLogging(ptr)
@ stdcall ZonesReInit(long)

108 stdcall @() IsInternetESCEnabledLocal
111 stdcall @(wstr) IsProtectedModeURL
328 stdcall @(ptr ptr) propsys.VariantCompare
329 stdcall @(ptr ptr) propsys.VariantToGUID
331 stdcall @(ptr long ptr) propsys.InitPropVariantFromBuffer
335 stdcall @(ptr long ptr) propsys.InitVariantFromBuffer
350 stdcall @(ptr ptr) propsys.PropVariantToGUID
362 stdcall @(ptr ptr) propsys.InitVariantFromGUIDAsString
363 stdcall @(long long ptr) propsys.InitVariantFromResource
387 stdcall @(ptr long) propsys.VariantToUInt32WithDefault
410 stdcall @(long long) LogSqmBits
414 stdcall @(long long) LogSqmIncrement
423 stdcall @(long long long long) LogSqmUXCommandOffsetInternal
444 stdcall @(long long long) MapUriToBrowserEmulationState
445 stdcall -noname MapBrowserEmulationModeToUserAgent(ptr ptr)
446 stdcall @(long) CoInternetGetBrowserProfile
455 stdcall @() FlushUrlmonZonesCache
