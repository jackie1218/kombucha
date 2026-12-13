/* ARM64EC syscall wrappers for extended win32u syscalls */
#ifdef __arm64ec__

NTSTATUS SYSCALL_API NtBindCompositionSurface( HANDLE surface, const void * luid, HANDLE buffer, ULONG usage, ULONG flags, void * out_info ) { SYSCALL_FUNC( NtBindCompositionSurface ); }
NTSTATUS SYSCALL_API NtCloseCompositionInputSink( HANDLE handle ) { SYSCALL_FUNC( NtCloseCompositionInputSink ); }
NTSTATUS SYSCALL_API NtCompositionInputThread( ULONG arg1, void * arg2, ULONG arg3 ) { SYSCALL_FUNC( NtCompositionInputThread ); }
NTSTATUS SYSCALL_API NtCompositionSetDropTarget( HANDLE handle, void * target, ULONG flags ) { SYSCALL_FUNC( NtCompositionSetDropTarget ); }
NTSTATUS SYSCALL_API NtCompositorNotifyExitWindows( void ) { SYSCALL_FUNC( NtCompositorNotifyExitWindows ); }
NTSTATUS SYSCALL_API NtCompositorNotifyForegroundChanged( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtCompositorNotifyForegroundChanged ); }
NTSTATUS SYSCALL_API NtCompositorUpdateLastInputTime( ULONG time ) { SYSCALL_FUNC( NtCompositorUpdateLastInputTime ); }
NTSTATUS SYSCALL_API NtConfigureInputSpace( ULONG space_id, const void * config, ULONG size ) { SYSCALL_FUNC( NtConfigureInputSpace ); }
NTSTATUS SYSCALL_API NtConfirmCompositionSurfaceIndependentFlipEntry( HANDLE surface, const void * luid, ULONG arg3, ULONG arg4, void * arg5 ) { SYSCALL_FUNC( NtConfirmCompositionSurfaceIndependentFlipEntry ); }
NTSTATUS SYSCALL_API NtCreateCompositionInputSink( const void * params, HANDLE * out_handle ) { SYSCALL_FUNC( NtCreateCompositionInputSink ); }
NTSTATUS SYSCALL_API NtCreateCompositionSurfaceHandle( void * sec_attr, ACCESS_MASK access, HANDLE * out_handle ) { SYSCALL_FUNC( NtCreateCompositionSurfaceHandle ); }
NTSTATUS SYSCALL_API NtCreateImplicitCompositionInputSink( const void * params, HANDLE * out_handle ) { SYSCALL_FUNC( NtCreateImplicitCompositionInputSink ); }
NTSTATUS SYSCALL_API NtDCompositionAddCrossDeviceVisualChild( HANDLE channel, ULONG visual, ULONG child, BOOL insert_above, ULONG ref_visual, ULONG arg6, ULONG arg7 ) { SYSCALL_FUNC( NtDCompositionAddCrossDeviceVisualChild ); }
NTSTATUS SYSCALL_API NtDCompositionBeginFrame( HANDLE conn, const void * params, void * out_frame_id ) { SYSCALL_FUNC( NtDCompositionBeginFrame ); }
NTSTATUS SYSCALL_API NtDCompositionConnectPipe( const void * name, ULONG flags, HANDLE * out_pipe ) { SYSCALL_FUNC( NtDCompositionConnectPipe ); }
NTSTATUS SYSCALL_API NtDCompositionCreateAndBindSharedSection( HANDLE channel, ULONG resource, SIZE_T size, HANDLE * out_section ) { SYSCALL_FUNC( NtDCompositionCreateAndBindSharedSection ); }
NTSTATUS SYSCALL_API NtDCompositionCreateBufferCollection( HANDLE channel, ULONG arg2, void * arg3, ULONG arg4, HANDLE * out_collection ) { SYSCALL_FUNC( NtDCompositionCreateBufferCollection ); }
NTSTATUS SYSCALL_API NtDCompositionCreateDwmChannel( HANDLE * out_channel ) { SYSCALL_FUNC( NtDCompositionCreateDwmChannel ); }
NTSTATUS SYSCALL_API NtDCompositionDiscardFrame( HANDLE conn, const void * frame_id ) { SYSCALL_FUNC( NtDCompositionDiscardFrame ); }
NTSTATUS SYSCALL_API NtDCompositionDuplicateHandleToProcess( HANDLE handle, HANDLE process, HANDLE * out_handle ) { SYSCALL_FUNC( NtDCompositionDuplicateHandleToProcess ); }
NTSTATUS SYSCALL_API NtDCompositionDuplicateSwapchainHandleToDwm( HANDLE swapchain, HANDLE * out_handle ) { SYSCALL_FUNC( NtDCompositionDuplicateSwapchainHandleToDwm ); }
NTSTATUS SYSCALL_API NtDCompositionGetBatchId( HANDLE channel, ULONG type, ULONG * out_batch_id ) { SYSCALL_FUNC( NtDCompositionGetBatchId ); }
NTSTATUS SYSCALL_API NtDCompositionGetChannels( ULONG * count, ULONG max_count, HANDLE * handles, ULONG * out_len ) { SYSCALL_FUNC( NtDCompositionGetChannels ); }
NTSTATUS SYSCALL_API NtDCompositionGetConnectionBatch( HANDLE conn, void * buf, ULONG * size ) { SYSCALL_FUNC( NtDCompositionGetConnectionBatch ); }
NTSTATUS SYSCALL_API NtDCompositionGetDeletedResources( HANDLE channel, void * buf, ULONG max_count, ULONG * out_count ) { SYSCALL_FUNC( NtDCompositionGetDeletedResources ); }
NTSTATUS SYSCALL_API NtDCompositionGetFrameLegacyTokens( HANDLE conn, void * buf, ULONG * size ) { SYSCALL_FUNC( NtDCompositionGetFrameLegacyTokens ); }
NTSTATUS SYSCALL_API NtDCompositionGetFrameSurfaceUpdates( HANDLE conn, void * buf, ULONG * size ) { SYSCALL_FUNC( NtDCompositionGetFrameSurfaceUpdates ); }
NTSTATUS SYSCALL_API NtDCompositionGetMaterialProperty( ULONG prop, void * out_val ) { SYSCALL_FUNC( NtDCompositionGetMaterialProperty ); }
NTSTATUS SYSCALL_API NtDCompositionNotifySuperWetInkWork( ULONG flags ) { SYSCALL_FUNC( NtDCompositionNotifySuperWetInkWork ); }
NTSTATUS SYSCALL_API NtDCompositionReferenceSharedResourceOnDwmChannel( HANDLE channel, HANDLE resource, ULONG type, void * arg4, void * arg5 ) { SYSCALL_FUNC( NtDCompositionReferenceSharedResourceOnDwmChannel ); }
NTSTATUS SYSCALL_API NtDCompositionRegisterThumbnailVisual( HWND hwnd_dest, HWND hwnd_src, ULONG arg3, HANDLE channel, ULONG visual, ULONG arg6, ULONG arg7, ULONG arg8, ULONG arg9 ) { SYSCALL_FUNC( NtDCompositionRegisterThumbnailVisual ); }
NTSTATUS SYSCALL_API NtDCompositionRegisterVirtualDesktopVisual( HANDLE channel, ULONG visual, void * info ) { SYSCALL_FUNC( NtDCompositionRegisterVirtualDesktopVisual ); }
NTSTATUS SYSCALL_API NtDCompositionRemoveCrossDeviceVisualChild( HANDLE channel, ULONG visual, ULONG child, ULONG arg4 ) { SYSCALL_FUNC( NtDCompositionRemoveCrossDeviceVisualChild ); }
NTSTATUS SYSCALL_API NtDCompositionRetireFrame( HANDLE conn, const void * frame_id, void * info ) { SYSCALL_FUNC( NtDCompositionRetireFrame ); }
NTSTATUS SYSCALL_API NtDCompositionSendDwmLpcMessage( void * msg, ULONG size ) { SYSCALL_FUNC( NtDCompositionSendDwmLpcMessage ); }
NTSTATUS SYSCALL_API NtDCompositionSetBlurredWallpaperSurface( HANDLE surface, const RECT * rect ) { SYSCALL_FUNC( NtDCompositionSetBlurredWallpaperSurface ); }
NTSTATUS SYSCALL_API NtDCompositionSetChannelConnectionId( HANDLE channel, ULONG arg2, ULONG arg3, ULONG arg4 ) { SYSCALL_FUNC( NtDCompositionSetChannelConnectionId ); }
NTSTATUS SYSCALL_API NtDCompositionSetChildRootVisual( HANDLE channel, ULONG visual ) { SYSCALL_FUNC( NtDCompositionSetChildRootVisual ); }
NTSTATUS SYSCALL_API NtDCompositionSetDebugCounter( HANDLE channel, ULONG flags ) { SYSCALL_FUNC( NtDCompositionSetDebugCounter ); }
NTSTATUS SYSCALL_API NtDCompositionSetMaterialProperty( ULONG prop, const void * val, ULONG size ) { SYSCALL_FUNC( NtDCompositionSetMaterialProperty ); }
NTSTATUS SYSCALL_API NtDCompositionSubmitDWMBatch( HANDLE channel, void * batch ) { SYSCALL_FUNC( NtDCompositionSubmitDWMBatch ); }
NTSTATUS SYSCALL_API NtDCompositionSuspendAnimations( HANDLE handle, BOOL suspend ) { SYSCALL_FUNC( NtDCompositionSuspendAnimations ); }
NTSTATUS SYSCALL_API NtDCompositionSyncWait( HANDLE sync_obj ) { SYSCALL_FUNC( NtDCompositionSyncWait ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryAnimationScenarioBegin( const void * id, ULONG flags, const void * info ) { SYSCALL_FUNC( NtDCompositionTelemetryAnimationScenarioBegin ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryAnimationScenarioReference( const void * id, ULONG flags, const void * info ) { SYSCALL_FUNC( NtDCompositionTelemetryAnimationScenarioReference ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryAnimationScenarioUnreference( const void * id, ULONG flags, const void * info ) { SYSCALL_FUNC( NtDCompositionTelemetryAnimationScenarioUnreference ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryTouchInteractionBegin( const void * id, ULONG flags, const void * info ) { SYSCALL_FUNC( NtDCompositionTelemetryTouchInteractionBegin ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryTouchInteractionEnd( const void * id ) { SYSCALL_FUNC( NtDCompositionTelemetryTouchInteractionEnd ); }
NTSTATUS SYSCALL_API NtDCompositionTelemetryTouchInteractionUpdate( const void * id, ULONG flags, const void * info ) { SYSCALL_FUNC( NtDCompositionTelemetryTouchInteractionUpdate ); }
NTSTATUS SYSCALL_API NtDCompositionUpdatePointerCapture( HANDLE channel, ULONG flags ) { SYSCALL_FUNC( NtDCompositionUpdatePointerCapture ); }
NTSTATUS SYSCALL_API NtDCompositionWaitForChannel( HANDLE channel, ULONG flags ) { SYSCALL_FUNC( NtDCompositionWaitForChannel ); }
NTSTATUS SYSCALL_API NtDesktopCaptureBits( const void * luid, INT x, INT y, INT width, INT height, ULONG flags, ULONG format, void * bits ) { SYSCALL_FUNC( NtDesktopCaptureBits ); }
NTSTATUS SYSCALL_API NtDuplicateCompositionInputSink( HANDLE src, HANDLE * out_handle ) { SYSCALL_FUNC( NtDuplicateCompositionInputSink ); }
NTSTATUS SYSCALL_API NtDxgkAcquireExclusiveEngineAccess( void * params ) { SYSCALL_FUNC( NtDxgkAcquireExclusiveEngineAccess ); }
NTSTATUS SYSCALL_API NtDxgkCancelPresents( void * params ) { SYSCALL_FUNC( NtDxgkCancelPresents ); }
NTSTATUS SYSCALL_API NtDxgkCheckEngineAccess( void * params ) { SYSCALL_FUNC( NtDxgkCheckEngineAccess ); }
NTSTATUS SYSCALL_API NtDxgkCheckSinglePlaneForMultiPlaneOverlaySupport( void * params ) { SYSCALL_FUNC( NtDxgkCheckSinglePlaneForMultiPlaneOverlaySupport ); }
NTSTATUS SYSCALL_API NtDxgkConnectDoorbell( void * params ) { SYSCALL_FUNC( NtDxgkConnectDoorbell ); }
NTSTATUS SYSCALL_API NtDxgkCreateDoorbell( void * params ) { SYSCALL_FUNC( NtDxgkCreateDoorbell ); }
NTSTATUS SYSCALL_API NtDxgkCreateNativeFence( void * params ) { SYSCALL_FUNC( NtDxgkCreateNativeFence ); }
NTSTATUS SYSCALL_API NtDxgkCreateTrackedWorkload( void * params ) { SYSCALL_FUNC( NtDxgkCreateTrackedWorkload ); }
NTSTATUS SYSCALL_API NtDxgkDDisplayEnum2( void * params ) { SYSCALL_FUNC( NtDxgkDDisplayEnum2 ); }
NTSTATUS SYSCALL_API NtDxgkDestroyDoorbell( void * params ) { SYSCALL_FUNC( NtDxgkDestroyDoorbell ); }
NTSTATUS SYSCALL_API NtDxgkDestroyTrackedWorkload( void * params ) { SYSCALL_FUNC( NtDxgkDestroyTrackedWorkload ); }
NTSTATUS SYSCALL_API NtDxgkDisableProcessDebugBlobCollection( void ) { SYSCALL_FUNC( NtDxgkDisableProcessDebugBlobCollection ); }
NTSTATUS SYSCALL_API NtDxgkDispMgrOperation( void * params ) { SYSCALL_FUNC( NtDxgkDispMgrOperation ); }
NTSTATUS SYSCALL_API NtDxgkDisplayMuxSwitchExecute( void * params ) { SYSCALL_FUNC( NtDxgkDisplayMuxSwitchExecute ); }
NTSTATUS SYSCALL_API NtDxgkDisplayMuxSwitchFinish( void * params ) { SYSCALL_FUNC( NtDxgkDisplayMuxSwitchFinish ); }
NTSTATUS SYSCALL_API NtDxgkDisplayMuxSwitchPrepare( void * params ) { SYSCALL_FUNC( NtDxgkDisplayMuxSwitchPrepare ); }
NTSTATUS SYSCALL_API NtDxgkDisplayPortOperation( void * params ) { SYSCALL_FUNC( NtDxgkDisplayPortOperation ); }
NTSTATUS SYSCALL_API NtDxgkDuplicateHandle( void * params ) { SYSCALL_FUNC( NtDxgkDuplicateHandle ); }
NTSTATUS SYSCALL_API NtDxgkEnableProcessDebugBlobCollection( void ) { SYSCALL_FUNC( NtDxgkEnableProcessDebugBlobCollection ); }
NTSTATUS SYSCALL_API NtDxgkEnumAdapters3( void * desc ) { SYSCALL_FUNC( NtDxgkEnumAdapters3 ); }
NTSTATUS SYSCALL_API NtDxgkEnumProcesses( void * params ) { SYSCALL_FUNC( NtDxgkEnumProcesses ); }
NTSTATUS SYSCALL_API NtDxgkGetAvailableTrackedWorkloadIndex( void * params ) { SYSCALL_FUNC( NtDxgkGetAvailableTrackedWorkloadIndex ); }
NTSTATUS SYSCALL_API NtDxgkGetContextQos( void * params ) { SYSCALL_FUNC( NtDxgkGetContextQos ); }
NTSTATUS SYSCALL_API NtDxgkGetNativeFenceLogDetail( void * params ) { SYSCALL_FUNC( NtDxgkGetNativeFenceLogDetail ); }
NTSTATUS SYSCALL_API NtDxgkGetProcessList( void * params ) { SYSCALL_FUNC( NtDxgkGetProcessList ); }
NTSTATUS SYSCALL_API NtDxgkGetProperties( void * params ) { SYSCALL_FUNC( NtDxgkGetProperties ); }
NTSTATUS SYSCALL_API NtDxgkGetTrackedWorkloadStatistics( void * params ) { SYSCALL_FUNC( NtDxgkGetTrackedWorkloadStatistics ); }
NTSTATUS SYSCALL_API NtDxgkIsFeatureEnabled( void * params ) { SYSCALL_FUNC( NtDxgkIsFeatureEnabled ); }
NTSTATUS SYSCALL_API NtDxgkMapProcessDebugBlob( void * params ) { SYSCALL_FUNC( NtDxgkMapProcessDebugBlob ); }
NTSTATUS SYSCALL_API NtDxgkNotifyWorkSubmission( void * params ) { SYSCALL_FUNC( NtDxgkNotifyWorkSubmission ); }
NTSTATUS SYSCALL_API NtDxgkOpenNativeFenceFromNtHandle( void * params ) { SYSCALL_FUNC( NtDxgkOpenNativeFenceFromNtHandle ); }
NTSTATUS SYSCALL_API NtDxgkOutputDuplPresentToHwQueue( void * params ) { SYSCALL_FUNC( NtDxgkOutputDuplPresentToHwQueue ); }
NTSTATUS SYSCALL_API NtDxgkPinResources( void * params ) { SYSCALL_FUNC( NtDxgkPinResources ); }
NTSTATUS SYSCALL_API NtDxgkRegisterVailProcess( void * params ) { SYSCALL_FUNC( NtDxgkRegisterVailProcess ); }
NTSTATUS SYSCALL_API NtDxgkResetTrackedWorkloadStatistics( void * params ) { SYSCALL_FUNC( NtDxgkResetTrackedWorkloadStatistics ); }
NTSTATUS SYSCALL_API NtDxgkSetContextQosOverride( void * params ) { SYSCALL_FUNC( NtDxgkSetContextQosOverride ); }
NTSTATUS SYSCALL_API NtDxgkSetProperties( void * params ) { SYSCALL_FUNC( NtDxgkSetProperties ); }
NTSTATUS SYSCALL_API NtDxgkSubmitPresentBltToHwQueue( void * params ) { SYSCALL_FUNC( NtDxgkSubmitPresentBltToHwQueue ); }
NTSTATUS SYSCALL_API NtDxgkSubmitPresentToHwQueue( void * params ) { SYSCALL_FUNC( NtDxgkSubmitPresentToHwQueue ); }
NTSTATUS SYSCALL_API NtDxgkUnmapProcessDebugBlob( void * params ) { SYSCALL_FUNC( NtDxgkUnmapProcessDebugBlob ); }
NTSTATUS SYSCALL_API NtDxgkUnpinResources( void * params ) { SYSCALL_FUNC( NtDxgkUnpinResources ); }
NTSTATUS SYSCALL_API NtDxgkUpdateTrackedWorkload( void * params ) { SYSCALL_FUNC( NtDxgkUpdateTrackedWorkload ); }
NTSTATUS SYSCALL_API NtDxgkVailConnect( void ) { SYSCALL_FUNC( NtDxgkVailConnect ); }
NTSTATUS SYSCALL_API NtDxgkVailDisconnect( void ) { SYSCALL_FUNC( NtDxgkVailDisconnect ); }
NTSTATUS SYSCALL_API NtDxgkVailPromoteCompositionSurface( HANDLE surface, void * info ) { SYSCALL_FUNC( NtDxgkVailPromoteCompositionSurface ); }
NTSTATUS SYSCALL_API NtEnableOneCoreTransformMode( void ) { SYSCALL_FUNC( NtEnableOneCoreTransformMode ); }
NTSTATUS SYSCALL_API NtFlipObjectAddContent( HANDLE obj, ULONG type, const void * content, void * out_id ) { SYSCALL_FUNC( NtFlipObjectAddContent ); }
NTSTATUS SYSCALL_API NtFlipObjectAddPoolBuffer( HANDLE obj, const void * luid, HANDLE buffer, ULONG arg4, ULONG arg5, void * out_id ) { SYSCALL_FUNC( NtFlipObjectAddPoolBuffer ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerAcquirePresent( HANDLE obj, ULONG arg2, void * arg3, void * arg4, void * arg5 ) { SYSCALL_FUNC( NtFlipObjectConsumerAcquirePresent ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerAdjustUsageReference( HANDLE obj, const void * id, LONG delta ) { SYSCALL_FUNC( NtFlipObjectConsumerAdjustUsageReference ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerBeginProcessPresent( HANDLE obj, void * arg2, void * arg3 ) { SYSCALL_FUNC( NtFlipObjectConsumerBeginProcessPresent ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerEndProcessPresent( HANDLE obj ) { SYSCALL_FUNC( NtFlipObjectConsumerEndProcessPresent ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerPostMessage( HANDLE obj, const void * msg, ULONG size ) { SYSCALL_FUNC( NtFlipObjectConsumerPostMessage ); }
NTSTATUS SYSCALL_API NtFlipObjectConsumerQueryBufferInfo( HANDLE obj, const void * id, void * info, ULONG size ) { SYSCALL_FUNC( NtFlipObjectConsumerQueryBufferInfo ); }
NTSTATUS SYSCALL_API NtFlipObjectCreate( ACCESS_MASK access, HANDLE * out_handle ) { SYSCALL_FUNC( NtFlipObjectCreate ); }
NTSTATUS SYSCALL_API NtFlipObjectDisconnectEndpoint( HANDLE obj, ULONG endpoint ) { SYSCALL_FUNC( NtFlipObjectDisconnectEndpoint ); }
NTSTATUS SYSCALL_API NtFlipObjectEnablePresentStatisticsType( HANDLE obj, ULONG type, BOOL enable ) { SYSCALL_FUNC( NtFlipObjectEnablePresentStatisticsType ); }
NTSTATUS SYSCALL_API NtFlipObjectOpen( HANDLE src, ACCESS_MASK access, ULONG flags, HANDLE * out_handle ) { SYSCALL_FUNC( NtFlipObjectOpen ); }
NTSTATUS SYSCALL_API NtFlipObjectPresentCancel( HANDLE obj, const void * id ) { SYSCALL_FUNC( NtFlipObjectPresentCancel ); }
NTSTATUS SYSCALL_API NtFlipObjectQueryBufferAvailableEvent( HANDLE obj, const void * id, HANDLE * out_event ) { SYSCALL_FUNC( NtFlipObjectQueryBufferAvailableEvent ); }
NTSTATUS SYSCALL_API NtFlipObjectQueryEndpointConnected( HANDLE obj, ULONG endpoint, BOOL * connected ) { SYSCALL_FUNC( NtFlipObjectQueryEndpointConnected ); }
NTSTATUS SYSCALL_API NtFlipObjectQueryLostEvent( HANDLE obj, HANDLE * out_event ) { SYSCALL_FUNC( NtFlipObjectQueryLostEvent ); }
NTSTATUS SYSCALL_API NtFlipObjectQueryNextMessageToProducer( HANDLE obj, ULONG * out_size ) { SYSCALL_FUNC( NtFlipObjectQueryNextMessageToProducer ); }
NTSTATUS SYSCALL_API NtFlipObjectReadNextMessageToProducer( HANDLE obj, void * buf, ULONG size ) { SYSCALL_FUNC( NtFlipObjectReadNextMessageToProducer ); }
NTSTATUS SYSCALL_API NtFlipObjectRemoveContent( HANDLE obj, const void * id ) { SYSCALL_FUNC( NtFlipObjectRemoveContent ); }
NTSTATUS SYSCALL_API NtFlipObjectRemovePoolBuffer( HANDLE obj, const void * id ) { SYSCALL_FUNC( NtFlipObjectRemovePoolBuffer ); }
NTSTATUS SYSCALL_API NtFlipObjectSetContent( HANDLE obj, ULONG type, const void * id, const void * content, ULONG flags ) { SYSCALL_FUNC( NtFlipObjectSetContent ); }
NTSTATUS SYSCALL_API NtFlipObjectSetMaximumBackchannelQueueDepth( HANDLE obj, ULONG depth ) { SYSCALL_FUNC( NtFlipObjectSetMaximumBackchannelQueueDepth ); }
HANDLE SYSCALL_API NtGdiAddEmbFontToDC( HDC hdc, void ** font_id ) { SYSCALL_FUNC( NtGdiAddEmbFontToDC ); }
HANDLE SYSCALL_API NtGdiAddRemoteFontToDC( HDC hdc, const void * buf, ULONG size, const void * ufis ) { SYSCALL_FUNC( NtGdiAddRemoteFontToDC ); }
BOOL SYSCALL_API NtGdiAddRemoteMMInstanceToDC( HDC hdc, const void * dv, ULONG size ) { SYSCALL_FUNC( NtGdiAddRemoteMMInstanceToDC ); }
BOOL SYSCALL_API NtGdiBRUSHOBJ_DeleteRbrush( void * brush_obj, void * rbrush ) { SYSCALL_FUNC( NtGdiBRUSHOBJ_DeleteRbrush ); }
HANDLE SYSCALL_API NtGdiBRUSHOBJ_hGetColorTransform( void * brush_obj ) { SYSCALL_FUNC( NtGdiBRUSHOBJ_hGetColorTransform ); }
void * SYSCALL_API NtGdiBRUSHOBJ_pvAllocRbrush( void * brush_obj, ULONG size ) { SYSCALL_FUNC( NtGdiBRUSHOBJ_pvAllocRbrush ); }
void * SYSCALL_API NtGdiBRUSHOBJ_pvGetRbrush( void * brush_obj ) { SYSCALL_FUNC( NtGdiBRUSHOBJ_pvGetRbrush ); }
ULONG SYSCALL_API NtGdiBRUSHOBJ_ulGetBrushColor( void * brush_obj ) { SYSCALL_FUNC( NtGdiBRUSHOBJ_ulGetBrushColor ); }
BOOL SYSCALL_API NtGdiBeginGdiRendering( HBITMAP bitmap, BOOL discard, HANDLE * kernel_mode ) { SYSCALL_FUNC( NtGdiBeginGdiRendering ); }
BOOL SYSCALL_API NtGdiCLIPOBJ_bEnum( void * clip_obj, ULONG size, ULONG * data ) { SYSCALL_FUNC( NtGdiCLIPOBJ_bEnum ); }
ULONG SYSCALL_API NtGdiCLIPOBJ_cEnumStart( void * clip_obj, BOOL all, ULONG type, ULONG direction, ULONG limit ) { SYSCALL_FUNC( NtGdiCLIPOBJ_cEnumStart ); }
void * SYSCALL_API NtGdiCLIPOBJ_ppoGetPath( void * clip_obj ) { SYSCALL_FUNC( NtGdiCLIPOBJ_ppoGetPath ); }
BOOL SYSCALL_API NtGdiChangeGhostFont( const void * font_id, BOOL load ) { SYSCALL_FUNC( NtGdiChangeGhostFont ); }
BOOL SYSCALL_API NtGdiCheckBitmapBits( HDC hdc, HANDLE transform, void * bits, ULONG format, DWORD width, DWORD height, DWORD stride, BYTE * result ) { SYSCALL_FUNC( NtGdiCheckBitmapBits ); }
BOOL SYSCALL_API NtGdiColorCorrectPalette( HDC hdc, HPALETTE palette, ULONG first, ULONG count, PALETTEENTRY * entries, ULONG command ) { SYSCALL_FUNC( NtGdiColorCorrectPalette ); }
BOOL SYSCALL_API NtGdiCombineTransform( XFORM * out, const XFORM * x1, const XFORM * x2 ) { SYSCALL_FUNC( NtGdiCombineTransform ); }
NTSTATUS SYSCALL_API NtGdiConfigureOPMProtectedOutput( HANDLE output, const void * params, ULONG size, const void * extra ) { SYSCALL_FUNC( NtGdiConfigureOPMProtectedOutput ); }
BOOL SYSCALL_API NtGdiConvertMetafileRect( HDC hdc, RECTL * rect ) { SYSCALL_FUNC( NtGdiConvertMetafileRect ); }
NTSTATUS SYSCALL_API NtGdiCreateBitmapFromDxSurface( HDC hdc, UINT width, UINT height, DWORD format, HANDLE surface ) { SYSCALL_FUNC( NtGdiCreateBitmapFromDxSurface ); }
NTSTATUS SYSCALL_API NtGdiCreateBitmapFromDxSurface2( HDC hdc, UINT width, UINT height, DWORD format, DWORD subresource, DWORD flags, HANDLE surface ) { SYSCALL_FUNC( NtGdiCreateBitmapFromDxSurface2 ); }
HCOLORSPACE SYSCALL_API NtGdiCreateColorSpace( const LOGCOLORSPACEW * lcs ) { SYSCALL_FUNC( NtGdiCreateColorSpace ); }
HANDLE SYSCALL_API NtGdiCreateColorTransform( HDC hdc, const LOGCOLORSPACEW * lcs, const void * src_profile, ULONG src_size, const void * dst_profile, ULONG dst_size, const void * target_profile, ULONG target_size ) { SYSCALL_FUNC( NtGdiCreateColorTransform ); }
NTSTATUS SYSCALL_API NtGdiCreateOPMProtectedOutput( const LUID * luid, ULONG target_id ) { SYSCALL_FUNC( NtGdiCreateOPMProtectedOutput ); }
NTSTATUS SYSCALL_API NtGdiCreateOPMProtectedOutputs( const UNICODE_STRING * device, ULONG semantics, ULONG max_outputs, ULONG * num_outputs, HANDLE * outputs ) { SYSCALL_FUNC( NtGdiCreateOPMProtectedOutputs ); }
HANDLE SYSCALL_API NtGdiCreateServerMetaFile( DWORD type, ULONG size, const BYTE * data, DWORD mm, DWORD x_ext, DWORD y_ext ) { SYSCALL_FUNC( NtGdiCreateServerMetaFile ); }
HBITMAP SYSCALL_API NtGdiCreateSessionMappedDIBSection( HDC hdc, HANDLE section, DWORD offset, const BITMAPINFO * bmi, DWORD usage, UINT header_size, ULONG flags, ULONG_PTR color_space ) { SYSCALL_FUNC( NtGdiCreateSessionMappedDIBSection ); }
NTSTATUS SYSCALL_API NtGdiDDCCIGetCapabilitiesString( HANDLE monitor, char * buf, DWORD len ) { SYSCALL_FUNC( NtGdiDDCCIGetCapabilitiesString ); }
NTSTATUS SYSCALL_API NtGdiDDCCIGetCapabilitiesStringLength( HANDLE monitor, DWORD * len ) { SYSCALL_FUNC( NtGdiDDCCIGetCapabilitiesStringLength ); }
NTSTATUS SYSCALL_API NtGdiDDCCIGetTimingReport( HANDLE monitor, void * report ) { SYSCALL_FUNC( NtGdiDDCCIGetTimingReport ); }
NTSTATUS SYSCALL_API NtGdiDDCCIGetVCPFeature( HANDLE monitor, ULONG vcp_code, ULONG * type, DWORD * cur_val, DWORD * max_val ) { SYSCALL_FUNC( NtGdiDDCCIGetVCPFeature ); }
NTSTATUS SYSCALL_API NtGdiDDCCISaveCurrentSettings( HANDLE monitor ) { SYSCALL_FUNC( NtGdiDDCCISaveCurrentSettings ); }
NTSTATUS SYSCALL_API NtGdiDDCCISetVCPFeature( HANDLE monitor, ULONG vcp_code, DWORD new_val ) { SYSCALL_FUNC( NtGdiDDCCISetVCPFeature ); }
HANDLE SYSCALL_API NtGdiDdCreateFullscreenSprite( HDC hdc, COLORREF color_key, HANDLE * sprite, HDC * sprite_dc ) { SYSCALL_FUNC( NtGdiDdCreateFullscreenSprite ); }
NTSTATUS SYSCALL_API NtGdiDdDDIAbandonSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIAbandonSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIAcquireSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIAcquireSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIAddSurfaceToSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIAddSurfaceToSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIAdjustFullscreenGamma( void * params ) { SYSCALL_FUNC( NtGdiDdDDIAdjustFullscreenGamma ); }
NTSTATUS SYSCALL_API NtGdiDdDDICacheHybridQueryValue( void * params ) { SYSCALL_FUNC( NtGdiDdDDICacheHybridQueryValue ); }
NTSTATUS SYSCALL_API NtGdiDdDDIChangeVideoMemoryReservation( void * params ) { SYSCALL_FUNC( NtGdiDdDDIChangeVideoMemoryReservation ); }
BOOL SYSCALL_API NtGdiDdDDICheckExclusiveOwnership( void ) { SYSCALL_FUNC( NtGdiDdDDICheckExclusiveOwnership ); }
NTSTATUS SYSCALL_API NtGdiDdDDICheckMonitorPowerState( void * params ) { SYSCALL_FUNC( NtGdiDdDDICheckMonitorPowerState ); }
NTSTATUS SYSCALL_API NtGdiDdDDICheckMultiPlaneOverlaySupport( void * params ) { SYSCALL_FUNC( NtGdiDdDDICheckMultiPlaneOverlaySupport ); }
NTSTATUS SYSCALL_API NtGdiDdDDICheckMultiPlaneOverlaySupport2( void * params ) { SYSCALL_FUNC( NtGdiDdDDICheckMultiPlaneOverlaySupport2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDICheckMultiPlaneOverlaySupport3( void * params ) { SYSCALL_FUNC( NtGdiDdDDICheckMultiPlaneOverlaySupport3 ); }
NTSTATUS SYSCALL_API NtGdiDdDDICheckSharedResourceAccess( void * params ) { SYSCALL_FUNC( NtGdiDdDDICheckSharedResourceAccess ); }
NTSTATUS SYSCALL_API NtGdiDdDDIConfigureSharedResource( void * params ) { SYSCALL_FUNC( NtGdiDdDDIConfigureSharedResource ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateBundleObject( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateBundleObject ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateContext( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateContext ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateContextVirtual( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateContextVirtual ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateHwContext( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateHwContext ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateHwQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateHwQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateOutputDupl( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateOutputDupl ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateOverlay( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateOverlay ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreatePagingQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreatePagingQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateProtectedSession( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateProtectedSession ); }
NTSTATUS SYSCALL_API NtGdiDdDDICreateSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDICreateSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDDisplayEnum( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDDisplayEnum ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyContext( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyContext ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyHwContext( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyHwContext ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyHwQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyHwQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyOutputDupl( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyOutputDupl ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyOverlay( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyOverlay ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyPagingQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyPagingQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDestroyProtectedSession( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDestroyProtectedSession ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDispMgrCreate( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDispMgrCreate ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDispMgrSourceOperation( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDispMgrSourceOperation ); }
NTSTATUS SYSCALL_API NtGdiDdDDIDispMgrTargetOperation( void * params ) { SYSCALL_FUNC( NtGdiDdDDIDispMgrTargetOperation ); }
NTSTATUS SYSCALL_API NtGdiDdDDIEvict( void * params ) { SYSCALL_FUNC( NtGdiDdDDIEvict ); }
NTSTATUS SYSCALL_API NtGdiDdDDIExtractBundleObject( void * params ) { SYSCALL_FUNC( NtGdiDdDDIExtractBundleObject ); }
NTSTATUS SYSCALL_API NtGdiDdDDIFlipOverlay( void * params ) { SYSCALL_FUNC( NtGdiDdDDIFlipOverlay ); }
NTSTATUS SYSCALL_API NtGdiDdDDIFlushHeapTransitions( void * params ) { SYSCALL_FUNC( NtGdiDdDDIFlushHeapTransitions ); }
NTSTATUS SYSCALL_API NtGdiDdDDIFreeGpuVirtualAddress( void * params ) { SYSCALL_FUNC( NtGdiDdDDIFreeGpuVirtualAddress ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetAllocationPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetAllocationPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetCachedHybridQueryValue( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetCachedHybridQueryValue ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetContextInProcessSchedulingPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetContextInProcessSchedulingPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetContextSchedulingPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetContextSchedulingPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetDWMVerticalBlankEvent( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetDWMVerticalBlankEvent ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetDeviceState( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetDeviceState ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetDisplayModeList( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetDisplayModeList ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetMemoryBudgetTarget( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetMemoryBudgetTarget ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetMultiPlaneOverlayCaps( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetMultiPlaneOverlayCaps ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetMultisampleMethodList( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetMultisampleMethodList ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetOverlayState( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetOverlayState ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetPostCompositionCaps( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetPostCompositionCaps ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetPresentHistory( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetPresentHistory ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetPresentQueueEvent( D3DKMT_HANDLE adapter, HANDLE * out_event ) { SYSCALL_FUNC( NtGdiDdDDIGetPresentQueueEvent ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetProcessDeviceRemovalSupport( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetProcessDeviceRemovalSupport ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetProcessSchedulingPriorityBand( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetProcessSchedulingPriorityBand ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetProcessSchedulingPriorityClass( HANDLE process, ULONG * priority_class ) { SYSCALL_FUNC( NtGdiDdDDIGetProcessSchedulingPriorityClass ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetResourcePresentPrivateDriverData( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetResourcePresentPrivateDriverData ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetRuntimeData( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetRuntimeData ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetScanLine( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetScanLine ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetSetSwapChainMetadata( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetSetSwapChainMetadata ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetSharedPrimaryHandle( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetSharedPrimaryHandle ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetSharedResourceAdapterLuid( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetSharedResourceAdapterLuid ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetSharedResourceAdapterLuidFlipManager( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetSharedResourceAdapterLuidFlipManager ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetSwapChainSurfacePhysicalAddress( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetSwapChainSurfacePhysicalAddress ); }
NTSTATUS SYSCALL_API NtGdiDdDDIGetYieldPercentage( void * params ) { SYSCALL_FUNC( NtGdiDdDDIGetYieldPercentage ); }
NTSTATUS SYSCALL_API NtGdiDdDDIInvalidateActiveVidPn( void * params ) { SYSCALL_FUNC( NtGdiDdDDIInvalidateActiveVidPn ); }
NTSTATUS SYSCALL_API NtGdiDdDDIInvalidateCache( void * params ) { SYSCALL_FUNC( NtGdiDdDDIInvalidateCache ); }
NTSTATUS SYSCALL_API NtGdiDdDDILock( void * params ) { SYSCALL_FUNC( NtGdiDdDDILock ); }
NTSTATUS SYSCALL_API NtGdiDdDDILock2( void * params ) { SYSCALL_FUNC( NtGdiDdDDILock2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDIMakeResident( void * params ) { SYSCALL_FUNC( NtGdiDdDDIMakeResident ); }
NTSTATUS SYSCALL_API NtGdiDdDDIMapGpuVirtualAddress( void * params ) { SYSCALL_FUNC( NtGdiDdDDIMapGpuVirtualAddress ); }
NTSTATUS SYSCALL_API NtGdiDdDDIMarkDeviceAsError( void * params ) { SYSCALL_FUNC( NtGdiDdDDIMarkDeviceAsError ); }
NTSTATUS SYSCALL_API NtGdiDdDDINetDispGetNextChunkInfo( HANDLE device, ULONG arg2, ULONG arg3, void * arg4, ULONG arg5, void * arg6, ULONG * arg7 ) { SYSCALL_FUNC( NtGdiDdDDINetDispGetNextChunkInfo ); }
NTSTATUS SYSCALL_API NtGdiDdDDINetDispQueryMiracastDisplayDeviceStatus( const LUID * luid, void * status_info ) { SYSCALL_FUNC( NtGdiDdDDINetDispQueryMiracastDisplayDeviceStatus ); }
NTSTATUS SYSCALL_API NtGdiDdDDINetDispQueryMiracastDisplayDeviceSupport( BOOLEAN * supported ) { SYSCALL_FUNC( NtGdiDdDDINetDispQueryMiracastDisplayDeviceSupport ); }
NTSTATUS SYSCALL_API NtGdiDdDDINetDispStartMiracastDisplayDevice( void * params ) { SYSCALL_FUNC( NtGdiDdDDINetDispStartMiracastDisplayDevice ); }
NTSTATUS SYSCALL_API NtGdiDdDDINetDispStopMiracastDisplayDevice( const LUID * luid, ULONG flags ) { SYSCALL_FUNC( NtGdiDdDDINetDispStopMiracastDisplayDevice ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOfferAllocations( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOfferAllocations ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOpenBundleObjectNtHandleFromName( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOpenBundleObjectNtHandleFromName ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOpenProtectedSessionFromNtHandle( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOpenProtectedSessionFromNtHandle ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOpenSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOpenSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOutputDuplGetFrameInfo( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOutputDuplGetFrameInfo ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOutputDuplGetMetaData( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOutputDuplGetMetaData ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOutputDuplGetPointerShapeData( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOutputDuplGetPointerShapeData ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOutputDuplPresent( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOutputDuplPresent ); }
NTSTATUS SYSCALL_API NtGdiDdDDIOutputDuplReleaseFrame( void * params ) { SYSCALL_FUNC( NtGdiDdDDIOutputDuplReleaseFrame ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPollDisplayChildren( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPollDisplayChildren ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPresent( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPresent ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPresentMultiPlaneOverlay( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPresentMultiPlaneOverlay ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPresentMultiPlaneOverlay2( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPresentMultiPlaneOverlay2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPresentMultiPlaneOverlay3( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPresentMultiPlaneOverlay3 ); }
NTSTATUS SYSCALL_API NtGdiDdDDIPresentRedirected( void * params ) { SYSCALL_FUNC( NtGdiDdDDIPresentRedirected ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryAllocationResidency( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryAllocationResidency ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryClockCalibration( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryClockCalibration ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryFSEBlock( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryFSEBlock ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryProcessOfferInfo( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryProcessOfferInfo ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryProtectedSessionInfoFromNtHandle( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryProtectedSessionInfoFromNtHandle ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryProtectedSessionStatus( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryProtectedSessionStatus ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryRemoteVidPnSourceFromGdiDisplayName( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryRemoteVidPnSourceFromGdiDisplayName ); }
NTSTATUS SYSCALL_API NtGdiDdDDIQueryVidPnExclusiveOwnership( void * params ) { SYSCALL_FUNC( NtGdiDdDDIQueryVidPnExclusiveOwnership ); }
NTSTATUS SYSCALL_API NtGdiDdDDIReclaimAllocations( void * params ) { SYSCALL_FUNC( NtGdiDdDDIReclaimAllocations ); }
NTSTATUS SYSCALL_API NtGdiDdDDIReclaimAllocations2( void * params ) { SYSCALL_FUNC( NtGdiDdDDIReclaimAllocations2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDIReleaseProcessVidPnSourceOwners( HANDLE process ) { SYSCALL_FUNC( NtGdiDdDDIReleaseProcessVidPnSourceOwners ); }
NTSTATUS SYSCALL_API NtGdiDdDDIReleaseSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIReleaseSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIRemoveSurfaceFromSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIRemoveSurfaceFromSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIRender( void * params ) { SYSCALL_FUNC( NtGdiDdDDIRender ); }
NTSTATUS SYSCALL_API NtGdiDdDDIReserveGpuVirtualAddress( void * params ) { SYSCALL_FUNC( NtGdiDdDDIReserveGpuVirtualAddress ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetAllocationPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetAllocationPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetContextInProcessSchedulingPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetContextInProcessSchedulingPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetContextSchedulingPriority( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetContextSchedulingPriority ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetDisplayMode( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetDisplayMode ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetDodIndirectSwapchain( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetDodIndirectSwapchain ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetFSEBlock( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetFSEBlock ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetGammaRamp( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetGammaRamp ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetHwProtectionTeardownRecovery( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetHwProtectionTeardownRecovery ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetMemoryBudgetTarget( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetMemoryBudgetTarget ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetMonitorColorSpaceTransform( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetMonitorColorSpaceTransform ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetProcessDeviceRemovalSupport( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetProcessDeviceRemovalSupport ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetProcessSchedulingPriorityBand( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetProcessSchedulingPriorityBand ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetProcessSchedulingPriorityClass( HANDLE process, ULONG priority_class ) { SYSCALL_FUNC( NtGdiDdDDISetProcessSchedulingPriorityClass ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetStablePowerState( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetStablePowerState ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetStereoEnabled( BOOL enable ) { SYSCALL_FUNC( NtGdiDdDDISetStereoEnabled ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetSyncRefreshCountWaitTarget( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetSyncRefreshCountWaitTarget ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetVidPnSourceHwProtection( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetVidPnSourceHwProtection ); }
NTSTATUS SYSCALL_API NtGdiDdDDISetYieldPercentage( void * params ) { SYSCALL_FUNC( NtGdiDdDDISetYieldPercentage ); }
NTSTATUS SYSCALL_API NtGdiDdDDISharedPrimaryLockNotification( void * params ) { SYSCALL_FUNC( NtGdiDdDDISharedPrimaryLockNotification ); }
NTSTATUS SYSCALL_API NtGdiDdDDISharedPrimaryUnLockNotification( void * params ) { SYSCALL_FUNC( NtGdiDdDDISharedPrimaryUnLockNotification ); }
NTSTATUS SYSCALL_API NtGdiDdDDISignalSynchronizationObject( void * params ) { SYSCALL_FUNC( NtGdiDdDDISignalSynchronizationObject ); }
NTSTATUS SYSCALL_API NtGdiDdDDISignalSynchronizationObjectFromGpu( void * params ) { SYSCALL_FUNC( NtGdiDdDDISignalSynchronizationObjectFromGpu ); }
NTSTATUS SYSCALL_API NtGdiDdDDISignalSynchronizationObjectFromGpu2( void * params ) { SYSCALL_FUNC( NtGdiDdDDISignalSynchronizationObjectFromGpu2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDISubmitCommand( void * params ) { SYSCALL_FUNC( NtGdiDdDDISubmitCommand ); }
NTSTATUS SYSCALL_API NtGdiDdDDISubmitCommandToHwQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDISubmitCommandToHwQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDISubmitSignalSyncObjectsToHwQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDISubmitSignalSyncObjectsToHwQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDISubmitWaitForSyncObjectsToHwQueue( void * params ) { SYSCALL_FUNC( NtGdiDdDDISubmitWaitForSyncObjectsToHwQueue ); }
NTSTATUS SYSCALL_API NtGdiDdDDITrimProcessCommitment( void * params ) { SYSCALL_FUNC( NtGdiDdDDITrimProcessCommitment ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUnOrderedPresentSwapChain( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUnOrderedPresentSwapChain ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUnlock( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUnlock ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUnlock2( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUnlock2 ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUpdateAllocationProperty( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUpdateAllocationProperty ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUpdateGpuVirtualAddress( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUpdateGpuVirtualAddress ); }
NTSTATUS SYSCALL_API NtGdiDdDDIUpdateOverlay( void * params ) { SYSCALL_FUNC( NtGdiDdDDIUpdateOverlay ); }
NTSTATUS SYSCALL_API NtGdiDdDDIWaitForIdle( void * params ) { SYSCALL_FUNC( NtGdiDdDDIWaitForIdle ); }
NTSTATUS SYSCALL_API NtGdiDdDDIWaitForSynchronizationObject( void * params ) { SYSCALL_FUNC( NtGdiDdDDIWaitForSynchronizationObject ); }
NTSTATUS SYSCALL_API NtGdiDdDDIWaitForSynchronizationObjectFromGpu( void * params ) { SYSCALL_FUNC( NtGdiDdDDIWaitForSynchronizationObjectFromGpu ); }
NTSTATUS SYSCALL_API NtGdiDdDDIWaitForVerticalBlankEvent( void * params ) { SYSCALL_FUNC( NtGdiDdDDIWaitForVerticalBlankEvent ); }
NTSTATUS SYSCALL_API NtGdiDdDDIWaitForVerticalBlankEvent2( void * params ) { SYSCALL_FUNC( NtGdiDdDDIWaitForVerticalBlankEvent2 ); }
BOOL SYSCALL_API NtGdiDdDestroyFullscreenSprite( HDC hdc, HANDLE sprite ) { SYSCALL_FUNC( NtGdiDdDestroyFullscreenSprite ); }
BOOL SYSCALL_API NtGdiDdNotifyFullscreenSpriteUpdate( HDC hdc, HANDLE sprite ) { SYSCALL_FUNC( NtGdiDdNotifyFullscreenSpriteUpdate ); }
ULONG SYSCALL_API NtGdiDdQueryVisRgnUniqueness( void ) { SYSCALL_FUNC( NtGdiDdQueryVisRgnUniqueness ); }
BOOL SYSCALL_API NtGdiDeleteColorSpace( HCOLORSPACE hcs ) { SYSCALL_FUNC( NtGdiDeleteColorSpace ); }
BOOL SYSCALL_API NtGdiDeleteColorTransform( HDC hdc, HANDLE transform ) { SYSCALL_FUNC( NtGdiDeleteColorTransform ); }
NTSTATUS SYSCALL_API NtGdiDestroyOPMProtectedOutput( HANDLE output ) { SYSCALL_FUNC( NtGdiDestroyOPMProtectedOutput ); }
NTSTATUS SYSCALL_API NtGdiDestroyPhysicalMonitor( HANDLE monitor ) { SYSCALL_FUNC( NtGdiDestroyPhysicalMonitor ); }
BOOL SYSCALL_API NtGdiDisableUMPDSandboxing( void ) { SYSCALL_FUNC( NtGdiDisableUMPDSandboxing ); }
BOOL SYSCALL_API NtGdiDoBanding( HDC hdc, BOOL start, POINTL * origin, SIZE * size ) { SYSCALL_FUNC( NtGdiDoBanding ); }
INT SYSCALL_API NtGdiDrawEscape( HDC hdc, INT escape, INT in_size, const char * in_data ) { SYSCALL_FUNC( NtGdiDrawEscape ); }
BOOL SYSCALL_API NtGdiDwmCreatedBitmapRemotingOutput( void ) { SYSCALL_FUNC( NtGdiDwmCreatedBitmapRemotingOutput ); }
BOOL SYSCALL_API NtGdiEnableEudc( BOOL enable ) { SYSCALL_FUNC( NtGdiEnableEudc ); }
BOOL SYSCALL_API NtGdiEndGdiRendering( HBITMAP bitmap, BOOL discard, BOOL * kernel_mode, HANDLE arg4 ) { SYSCALL_FUNC( NtGdiEndGdiRendering ); }
BOOL SYSCALL_API NtGdiEngAlphaBlend( void * dest, void * src, void * clip, void * xlo, RECTL * dst_rect, RECTL * src_rect, void * blend ) { SYSCALL_FUNC( NtGdiEngAlphaBlend ); }
BOOL SYSCALL_API NtGdiEngAssociateSurface( HANDLE surf, HANDLE hdev, ULONG hooks ) { SYSCALL_FUNC( NtGdiEngAssociateSurface ); }
BOOL SYSCALL_API NtGdiEngBitBlt( void * dest, void * src, void * mask, void * clip, void * xlo, RECTL * dst_rect, POINTL * src_pt, POINTL * mask_pt, void * brush, POINTL * brush_org, DWORD rop4 ) { SYSCALL_FUNC( NtGdiEngBitBlt ); }
BOOL SYSCALL_API NtGdiEngCheckAbort( void * surf ) { SYSCALL_FUNC( NtGdiEngCheckAbort ); }
void * SYSCALL_API NtGdiEngComputeGlyphSet( INT codepage, INT first_char, INT num_chars ) { SYSCALL_FUNC( NtGdiEngComputeGlyphSet ); }
BOOL SYSCALL_API NtGdiEngCopyBits( void * dest, void * src, void * clip, void * xlo, RECTL * dst_rect, POINTL * src_pt ) { SYSCALL_FUNC( NtGdiEngCopyBits ); }
HBITMAP SYSCALL_API NtGdiEngCreateBitmap( ULONG cx, ULONG cy, LONG width, ULONG format, ULONG flags, void * bits ) { SYSCALL_FUNC( NtGdiEngCreateBitmap ); }
void * SYSCALL_API NtGdiEngCreateClip( void ) { SYSCALL_FUNC( NtGdiEngCreateClip ); }
HBITMAP SYSCALL_API NtGdiEngCreateDeviceBitmap( HANDLE dhs, ULONG cx, ULONG cy, ULONG format ) { SYSCALL_FUNC( NtGdiEngCreateDeviceBitmap ); }
HANDLE SYSCALL_API NtGdiEngCreateDeviceSurface( HANDLE dhs, ULONG cx, ULONG cy, ULONG format ) { SYSCALL_FUNC( NtGdiEngCreateDeviceSurface ); }
HPALETTE SYSCALL_API NtGdiEngCreatePalette( ULONG mode, ULONG count, ULONG * colors, ULONG red_mask, ULONG green_mask, ULONG blue_mask ) { SYSCALL_FUNC( NtGdiEngCreatePalette ); }
BOOL SYSCALL_API NtGdiEngDeleteClip( void * clip ) { SYSCALL_FUNC( NtGdiEngDeleteClip ); }
BOOL SYSCALL_API NtGdiEngDeletePalette( HPALETTE pal ) { SYSCALL_FUNC( NtGdiEngDeletePalette ); }
BOOL SYSCALL_API NtGdiEngDeletePath( void * path ) { SYSCALL_FUNC( NtGdiEngDeletePath ); }
BOOL SYSCALL_API NtGdiEngDeleteSurface( HANDLE surf ) { SYSCALL_FUNC( NtGdiEngDeleteSurface ); }
BOOL SYSCALL_API NtGdiEngEraseSurface( void * surf, RECTL * rect, ULONG color ) { SYSCALL_FUNC( NtGdiEngEraseSurface ); }
BOOL SYSCALL_API NtGdiEngFillPath( void * surf, void * path, void * clip, void * brush, POINTL * brush_org, DWORD mix, ULONG options ) { SYSCALL_FUNC( NtGdiEngFillPath ); }
BOOL SYSCALL_API NtGdiEngGradientFill( void * surf, void * clip, void * xlo, void * verts, ULONG nvert, void * mesh, ULONG nmesh, RECTL * extents, POINTL * dither_org, ULONG mode ) { SYSCALL_FUNC( NtGdiEngGradientFill ); }
BOOL SYSCALL_API NtGdiEngLineTo( void * surf, void * clip, void * brush, LONG x1, LONG y1, LONG x2, LONG y2, RECTL * bounds, DWORD mix ) { SYSCALL_FUNC( NtGdiEngLineTo ); }
void * SYSCALL_API NtGdiEngLockSurface( HANDLE surf ) { SYSCALL_FUNC( NtGdiEngLockSurface ); }
BOOL SYSCALL_API NtGdiEngMarkBandingSurface( HANDLE surf ) { SYSCALL_FUNC( NtGdiEngMarkBandingSurface ); }
BOOL SYSCALL_API NtGdiEngPaint( void * surf, void * clip, void * brush, POINTL * brush_org, DWORD mix ) { SYSCALL_FUNC( NtGdiEngPaint ); }
BOOL SYSCALL_API NtGdiEngPlgBlt( void * dest, void * src, void * mask, void * clip, void * xlo, void * color_adj, POINTL * brush_org, void * pt_fix, RECTL * src_rect, POINTL * mask_pt, ULONG mode ) { SYSCALL_FUNC( NtGdiEngPlgBlt ); }
BOOL SYSCALL_API NtGdiEngStretchBlt( void * dest, void * src, void * mask, void * clip, void * xlo, void * color_adj, POINTL * brush_org, RECTL * dst_rect, RECTL * src_rect, POINTL * mask_pt, ULONG mode ) { SYSCALL_FUNC( NtGdiEngStretchBlt ); }
BOOL SYSCALL_API NtGdiEngStretchBltROP( void * dest, void * src, void * mask, void * clip, void * xlo, void * color_adj, POINTL * brush_org, RECTL * dst_rect, RECTL * src_rect, POINTL * mask_pt, ULONG mode, void * brush, DWORD rop4 ) { SYSCALL_FUNC( NtGdiEngStretchBltROP ); }
BOOL SYSCALL_API NtGdiEngStrokeAndFillPath( void * surf, void * path, void * clip, void * xfo, void * brush_stroke, void * line_attrs, void * brush_fill, POINTL * brush_org, DWORD mix, ULONG options ) { SYSCALL_FUNC( NtGdiEngStrokeAndFillPath ); }
BOOL SYSCALL_API NtGdiEngStrokePath( void * surf, void * path, void * clip, void * xfo, void * brush, POINTL * brush_org, void * line_attrs, DWORD mix ) { SYSCALL_FUNC( NtGdiEngStrokePath ); }
BOOL SYSCALL_API NtGdiEngTextOut( void * surf, void * strobj, void * fontobj, void * clip, RECTL * extra, RECTL * opaque, void * fore_brush, void * opaque_brush, POINTL * brush_org, DWORD mix ) { SYSCALL_FUNC( NtGdiEngTextOut ); }
BOOL SYSCALL_API NtGdiEngTransparentBlt( void * dest, void * src, void * clip, void * xlo, RECTL * dst_rect, RECTL * src_rect, ULONG trans_color, ULONG reserved ) { SYSCALL_FUNC( NtGdiEngTransparentBlt ); }
BOOL SYSCALL_API NtGdiEngUnlockSurface( void * surf ) { SYSCALL_FUNC( NtGdiEngUnlockSurface ); }
INT SYSCALL_API NtGdiEnumObjects( HDC hdc, INT obj_type, ULONG buf_size, void * buf ) { SYSCALL_FUNC( NtGdiEnumObjects ); }
BOOL SYSCALL_API NtGdiEudcLoadUnloadLink( const WCHAR * base_face, UINT base_len, const WCHAR * eudc_path, UINT path_len, INT priority, INT font_link_type, BOOL load ) { SYSCALL_FUNC( NtGdiEudcLoadUnloadLink ); }
ULONG SYSCALL_API NtGdiFONTOBJ_cGetAllGlyphHandles( void * font_obj, ULONG * glyphs ) { SYSCALL_FUNC( NtGdiFONTOBJ_cGetAllGlyphHandles ); }
ULONG SYSCALL_API NtGdiFONTOBJ_cGetGlyphs( void * font_obj, ULONG mode, ULONG count, ULONG * glyphs, void ** data ) { SYSCALL_FUNC( NtGdiFONTOBJ_cGetGlyphs ); }
void * SYSCALL_API NtGdiFONTOBJ_pQueryGlyphAttrs( void * font_obj, ULONG mode ) { SYSCALL_FUNC( NtGdiFONTOBJ_pQueryGlyphAttrs ); }
void * SYSCALL_API NtGdiFONTOBJ_pfdg( void * font_obj ) { SYSCALL_FUNC( NtGdiFONTOBJ_pfdg ); }
void * SYSCALL_API NtGdiFONTOBJ_pifi( void * font_obj ) { SYSCALL_FUNC( NtGdiFONTOBJ_pifi ); }
void * SYSCALL_API NtGdiFONTOBJ_pvTrueTypeFontFile( void * font_obj, ULONG * size ) { SYSCALL_FUNC( NtGdiFONTOBJ_pvTrueTypeFontFile ); }
void * SYSCALL_API NtGdiFONTOBJ_pxoGetXform( void * font_obj ) { SYSCALL_FUNC( NtGdiFONTOBJ_pxoGetXform ); }
BOOL SYSCALL_API NtGdiFONTOBJ_vGetInfo( void * font_obj, ULONG size, void * info ) { SYSCALL_FUNC( NtGdiFONTOBJ_vGetInfo ); }
BOOL SYSCALL_API NtGdiForceUFIMapping( HDC hdc, const void * ufi ) { SYSCALL_FUNC( NtGdiForceUFIMapping ); }
NTSTATUS SYSCALL_API NtGdiFullscreenControl( ULONG control, void * in_buf, ULONG in_size, void * out_buf, ULONG * out_size ) { SYSCALL_FUNC( NtGdiFullscreenControl ); }
NTSTATUS SYSCALL_API NtGdiGetAppliedDeviceGammaRamp( const UNICODE_STRING * device, void * ramp ) { SYSCALL_FUNC( NtGdiGetAppliedDeviceGammaRamp ); }
NTSTATUS SYSCALL_API NtGdiGetCOPPCompatibleOPMInformation( HANDLE output, const void * params, void * info ) { SYSCALL_FUNC( NtGdiGetCOPPCompatibleOPMInformation ); }
NTSTATUS SYSCALL_API NtGdiGetCertificate( const UNICODE_STRING * device, ULONG cert_type, BYTE * cert, ULONG size ) { SYSCALL_FUNC( NtGdiGetCertificate ); }
NTSTATUS SYSCALL_API NtGdiGetCertificateByHandle( HANDLE output, ULONG cert_type, BYTE * cert, ULONG size ) { SYSCALL_FUNC( NtGdiGetCertificateByHandle ); }
NTSTATUS SYSCALL_API NtGdiGetCertificateSize( const UNICODE_STRING * device, ULONG cert_type, ULONG * size ) { SYSCALL_FUNC( NtGdiGetCertificateSize ); }
NTSTATUS SYSCALL_API NtGdiGetCertificateSizeByHandle( HANDLE output, ULONG cert_type, ULONG * size ) { SYSCALL_FUNC( NtGdiGetCertificateSizeByHandle ); }
UINT SYSCALL_API NtGdiGetCharSet( HDC hdc ) { SYSCALL_FUNC( NtGdiGetCharSet ); }
DWORD SYSCALL_API NtGdiGetCharacterPlacementW( HDC hdc, const WCHAR * str, INT count, INT max_extent, GCP_RESULTSW * results, DWORD flags ) { SYSCALL_FUNC( NtGdiGetCharacterPlacementW ); }
HCOLORSPACE SYSCALL_API NtGdiGetColorSpaceforBitmap( HBITMAP bitmap ) { SYSCALL_FUNC( NtGdiGetColorSpaceforBitmap ); }
HDC SYSCALL_API NtGdiGetDCforBitmap( HBITMAP bitmap ) { SYSCALL_FUNC( NtGdiGetDCforBitmap ); }
BOOL SYSCALL_API NtGdiGetDeviceCapsAll( HDC hdc, void * caps ) { SYSCALL_FUNC( NtGdiGetDeviceCapsAll ); }
INT SYSCALL_API NtGdiGetDeviceWidth( HDC hdc ) { SYSCALL_FUNC( NtGdiGetDeviceWidth ); }
HANDLE SYSCALL_API NtGdiGetDhpdev( HANDLE hdev ) { SYSCALL_FUNC( NtGdiGetDhpdev ); }
BOOL SYSCALL_API NtGdiGetETM( HDC hdc, void * etm ) { SYSCALL_FUNC( NtGdiGetETM ); }
BOOL SYSCALL_API NtGdiGetEmbUFI( HDC hdc, void * ufi, void * subset, ULONG * count, ULONG * checksum, ULONG * flags, void * font_id ) { SYSCALL_FUNC( NtGdiGetEmbUFI ); }
BOOL SYSCALL_API NtGdiGetEntry( ULONG index, void * entry ) { SYSCALL_FUNC( NtGdiGetEntry ); }
ULONG SYSCALL_API NtGdiGetEudcTimeStampEx( const WCHAR * base_face, ULONG len, BOOL system ) { SYSCALL_FUNC( NtGdiGetEudcTimeStampEx ); }
BOOL SYSCALL_API NtGdiGetFontResourceInfoInternalW( const WCHAR * files, ULONG cwc, ULONG files_count, UINT buf_size, DWORD * bytes_needed, void * buf, DWORD type ) { SYSCALL_FUNC( NtGdiGetFontResourceInfoInternalW ); }
NTSTATUS SYSCALL_API NtGdiGetGammaRampCapability( HMONITOR monitor ) { SYSCALL_FUNC( NtGdiGetGammaRampCapability ); }
DWORD SYSCALL_API NtGdiGetGlyphIndicesWInternal( HDC hdc, const WCHAR * str, INT count, WORD * indices, DWORD flags, BOOL subset ) { SYSCALL_FUNC( NtGdiGetGlyphIndicesWInternal ); }
INT SYSCALL_API NtGdiGetLinkedUFIs( HDC hdc, void * ufis, INT size ) { SYSCALL_FUNC( NtGdiGetLinkedUFIs ); }
NTSTATUS SYSCALL_API NtGdiGetMonitorID( HMONITOR monitor, DWORD len, WCHAR * id ) { SYSCALL_FUNC( NtGdiGetMonitorID ); }
NTSTATUS SYSCALL_API NtGdiGetNumberOfPhysicalMonitors( HMONITOR monitor, DWORD * count ) { SYSCALL_FUNC( NtGdiGetNumberOfPhysicalMonitors ); }
NTSTATUS SYSCALL_API NtGdiGetOPMInformation( HANDLE output, const void * params, void * info ) { SYSCALL_FUNC( NtGdiGetOPMInformation ); }
NTSTATUS SYSCALL_API NtGdiGetOPMRandomNumber( HANDLE output, void * random_num ) { SYSCALL_FUNC( NtGdiGetOPMRandomNumber ); }
HBITMAP SYSCALL_API NtGdiGetObjectBitmapHandle( HBRUSH brush, UINT * usage ) { SYSCALL_FUNC( NtGdiGetObjectBitmapHandle ); }
ULONG SYSCALL_API NtGdiGetPerBandInfo( HDC hdc, void * info ) { SYSCALL_FUNC( NtGdiGetPerBandInfo ); }
NTSTATUS SYSCALL_API NtGdiGetPhysicalMonitorDescription( HANDLE monitor, DWORD len, WCHAR * desc ) { SYSCALL_FUNC( NtGdiGetPhysicalMonitorDescription ); }
NTSTATUS SYSCALL_API NtGdiGetPhysicalMonitorFromTarget( const LUID * luid, ULONG target_id, DWORD len, void * monitor ) { SYSCALL_FUNC( NtGdiGetPhysicalMonitorFromTarget ); }
NTSTATUS SYSCALL_API NtGdiGetPhysicalMonitors( HMONITOR monitor, DWORD array_size, DWORD * count, void * monitors ) { SYSCALL_FUNC( NtGdiGetPhysicalMonitors ); }
BOOL SYSCALL_API NtGdiGetProcessSessionFonts( HANDLE process, ULONG count, void * ufis, ULONG * needed, ULONG * cookie ) { SYSCALL_FUNC( NtGdiGetProcessSessionFonts ); }
ULONG SYSCALL_API NtGdiGetServerMetaFileBits( HANDLE mf, ULONG size, BYTE * data, DWORD * mm, DWORD * x_ext, DWORD * y_ext, DWORD * type ) { SYSCALL_FUNC( NtGdiGetServerMetaFileBits ); }
NTSTATUS SYSCALL_API NtGdiGetStats( HANDLE process, INT index, INT pid_type, void * results, UINT size ) { SYSCALL_FUNC( NtGdiGetStats ); }
UINT SYSCALL_API NtGdiGetStringBitmapW( HDC hdc, const WCHAR * str, UINT count, void * buf, UINT size ) { SYSCALL_FUNC( NtGdiGetStringBitmapW ); }
NTSTATUS SYSCALL_API NtGdiGetSuggestedOPMProtectedOutputArraySize( const UNICODE_STRING * device, DWORD * size ) { SYSCALL_FUNC( NtGdiGetSuggestedOPMProtectedOutputArraySize ); }
BOOL SYSCALL_API NtGdiGetTextExtent( HDC hdc, const WCHAR * str, INT count, SIZE * size, UINT flags ) { SYSCALL_FUNC( NtGdiGetTextExtent ); }
BOOL SYSCALL_API NtGdiGetUFI( HDC hdc, void * ufi, void * dv, ULONG * dv_size, ULONG * checksum, void * font_id ) { SYSCALL_FUNC( NtGdiGetUFI ); }
BOOL SYSCALL_API NtGdiGetUFIPathname( const void * ufi, ULONG * len, WCHAR * path, ULONG * num_files, DWORD flags, BOOL * force_mem, ULONG * offset, void * font_data, BOOL * is_tt, ULONG * file_size ) { SYSCALL_FUNC( NtGdiGetUFIPathname ); }
BOOL SYSCALL_API NtGdiGetWidthTable( HDC hdc, ULONG special, const WCHAR * wc, ULONG count, USHORT * widths, void * wdata, void * fl ) { SYSCALL_FUNC( NtGdiGetWidthTable ); }
NTSTATUS SYSCALL_API NtGdiHLSurfGetInformation( HANDLE surface, ULONG info_class, void * buf, ULONG * size ) { SYSCALL_FUNC( NtGdiHLSurfGetInformation ); }
NTSTATUS SYSCALL_API NtGdiHLSurfSetInformation( HANDLE surface, ULONG info_class, const void * buf, ULONG size ) { SYSCALL_FUNC( NtGdiHLSurfSetInformation ); }
LONG SYSCALL_API NtGdiHT_Get8BPPFormatPalette( PALETTEENTRY * entries, USHORT red_gamma, USHORT green_gamma, USHORT blue_gamma ) { SYSCALL_FUNC( NtGdiHT_Get8BPPFormatPalette ); }
LONG SYSCALL_API NtGdiHT_Get8BPPMaskPalette( PALETTEENTRY * entries, BOOL use_8bpp, BYTE cm_mask, USHORT red_gamma, USHORT green_gamma, USHORT blue_gamma ) { SYSCALL_FUNC( NtGdiHT_Get8BPPMaskPalette ); }
BOOL SYSCALL_API NtGdiInit( void ) { SYSCALL_FUNC( NtGdiInit ); }
BOOL SYSCALL_API NtGdiInit2( void ) { SYSCALL_FUNC( NtGdiInit2 ); }
BOOL SYSCALL_API NtGdiMakeInfoDC( HDC hdc, BOOL set ) { SYSCALL_FUNC( NtGdiMakeInfoDC ); }
BOOL SYSCALL_API NtGdiMakeObjectUnXferable( HGDIOBJ handle ) { SYSCALL_FUNC( NtGdiMakeObjectUnXferable ); }
BOOL SYSCALL_API NtGdiMakeObjectXferable( HGDIOBJ handle, DWORD pid ) { SYSCALL_FUNC( NtGdiMakeObjectXferable ); }
BOOL SYSCALL_API NtGdiMirrorWindowOrg( HDC hdc ) { SYSCALL_FUNC( NtGdiMirrorWindowOrg ); }
BOOL SYSCALL_API NtGdiMonoBitmap( HBITMAP bitmap ) { SYSCALL_FUNC( NtGdiMonoBitmap ); }
BOOL SYSCALL_API NtGdiPATHOBJ_bEnum( void * path_obj, void * data ) { SYSCALL_FUNC( NtGdiPATHOBJ_bEnum ); }
BOOL SYSCALL_API NtGdiPATHOBJ_bEnumClipLines( void * path_obj, ULONG size, void * cl ) { SYSCALL_FUNC( NtGdiPATHOBJ_bEnumClipLines ); }
BOOL SYSCALL_API NtGdiPATHOBJ_vEnumStart( void * path_obj ) { SYSCALL_FUNC( NtGdiPATHOBJ_vEnumStart ); }
BOOL SYSCALL_API NtGdiPATHOBJ_vEnumStartClipLines( void * path_obj, void * clip, void * surf, void * line_attrs ) { SYSCALL_FUNC( NtGdiPATHOBJ_vEnumStartClipLines ); }
BOOL SYSCALL_API NtGdiPATHOBJ_vGetBounds( void * path_obj, void * rect ) { SYSCALL_FUNC( NtGdiPATHOBJ_vGetBounds ); }
BOOL SYSCALL_API NtGdiPolyPatBlt( HDC hdc, DWORD rop, const void * polys, DWORD count, DWORD mode ) { SYSCALL_FUNC( NtGdiPolyPatBlt ); }
BOOL SYSCALL_API NtGdiPolyTextOutW( HDC hdc, const POLYTEXTW * ppt, INT nstrings, DWORD codepage ) { SYSCALL_FUNC( NtGdiPolyTextOutW ); }
BOOL SYSCALL_API NtGdiQueryFonts( void * font_list, ULONG count, LARGE_INTEGER * time_stamp ) { SYSCALL_FUNC( NtGdiQueryFonts ); }
BOOL SYSCALL_API NtGdiRemoveMergeFont( HDC hdc, const void * ufi ) { SYSCALL_FUNC( NtGdiRemoveMergeFont ); }
BOOL SYSCALL_API NtGdiSTROBJ_bEnum( void * str_obj, ULONG * count, void ** pos ) { SYSCALL_FUNC( NtGdiSTROBJ_bEnum ); }
BOOL SYSCALL_API NtGdiSTROBJ_bEnumPositionsOnly( void * str_obj, ULONG * count, void ** pos ) { SYSCALL_FUNC( NtGdiSTROBJ_bEnumPositionsOnly ); }
BOOL SYSCALL_API NtGdiSTROBJ_bGetAdvanceWidths( void * str_obj, ULONG first, ULONG count, void * widths ) { SYSCALL_FUNC( NtGdiSTROBJ_bGetAdvanceWidths ); }
DWORD SYSCALL_API NtGdiSTROBJ_dwGetCodePage( void * str_obj ) { SYSCALL_FUNC( NtGdiSTROBJ_dwGetCodePage ); }
BOOL SYSCALL_API NtGdiSTROBJ_vEnumStart( void * str_obj ) { SYSCALL_FUNC( NtGdiSTROBJ_vEnumStart ); }
HCOLORSPACE SYSCALL_API NtGdiSetColorSpace( HDC hdc, HCOLORSPACE hcs ) { SYSCALL_FUNC( NtGdiSetColorSpace ); }
BOOL SYSCALL_API NtGdiSetFontXform( HDC hdc, DWORD x_scale, DWORD y_scale ) { SYSCALL_FUNC( NtGdiSetFontXform ); }
INT SYSCALL_API NtGdiSetIcmMode( HDC hdc, ULONG mode, ULONG flags ) { SYSCALL_FUNC( NtGdiSetIcmMode ); }
BOOL SYSCALL_API NtGdiSetLinkedUFIs( HDC hdc, const void * ufis, ULONG count ) { SYSCALL_FUNC( NtGdiSetLinkedUFIs ); }
NTSTATUS SYSCALL_API NtGdiSetOPMSigningKeyAndSequenceNumbers( HANDLE output, const void * params ) { SYSCALL_FUNC( NtGdiSetOPMSigningKeyAndSequenceNumbers ); }
BOOL SYSCALL_API NtGdiSetPUMPDOBJ( HANDLE humpd, BOOL store, HANDLE * prev_humpd, BOOL * wow64 ) { SYSCALL_FUNC( NtGdiSetPUMPDOBJ ); }
NTSTATUS SYSCALL_API NtGdiSetPrivateDeviceGammaRamp( const UNICODE_STRING * device, const void * ramp ) { SYSCALL_FUNC( NtGdiSetPrivateDeviceGammaRamp ); }
BOOL SYSCALL_API NtGdiSetSizeDevice( HDC hdc, INT cx, INT cy ) { SYSCALL_FUNC( NtGdiSetSizeDevice ); }
BOOL SYSCALL_API NtGdiSetUMPDSandboxState( BOOL enable ) { SYSCALL_FUNC( NtGdiSetUMPDSandboxState ); }
BOOL SYSCALL_API NtGdiUMPDEngFreeUserMem( void * mem ) { SYSCALL_FUNC( NtGdiUMPDEngFreeUserMem ); }
BOOL SYSCALL_API NtGdiUnloadPrinterDriver( const WCHAR * driver, ULONG len ) { SYSCALL_FUNC( NtGdiUnloadPrinterDriver ); }
BOOL SYSCALL_API NtGdiUnmapMemFont( void * font ) { SYSCALL_FUNC( NtGdiUnmapMemFont ); }
BOOL SYSCALL_API NtGdiUpdateTransform( HDC hdc ) { SYSCALL_FUNC( NtGdiUpdateTransform ); }
BOOL SYSCALL_API NtGdiWaitForTextReady( void ) { SYSCALL_FUNC( NtGdiWaitForTextReady ); }
BOOL SYSCALL_API NtGdiXFORMOBJ_bApplyXform( void * xfo, ULONG mode, ULONG count, void * in_pts, void * out_pts ) { SYSCALL_FUNC( NtGdiXFORMOBJ_bApplyXform ); }
ULONG SYSCALL_API NtGdiXFORMOBJ_iGetXform( void * xfo, void * xform ) { SYSCALL_FUNC( NtGdiXFORMOBJ_iGetXform ); }
ULONG SYSCALL_API NtGdiXLATEOBJ_cGetPalette( void * xlo, ULONG pal, ULONG count, ULONG * out_pal ) { SYSCALL_FUNC( NtGdiXLATEOBJ_cGetPalette ); }
HANDLE SYSCALL_API NtGdiXLATEOBJ_hGetColorTransform( void * xlo ) { SYSCALL_FUNC( NtGdiXLATEOBJ_hGetColorTransform ); }
ULONG SYSCALL_API NtGdiXLATEOBJ_iXlate( void * xlo, ULONG color ) { SYSCALL_FUNC( NtGdiXLATEOBJ_iXlate ); }
NTSTATUS SYSCALL_API NtHWCursorUpdatePointer( ULONG arg1, ULONG arg2 ) { SYSCALL_FUNC( NtHWCursorUpdatePointer ); }
NTSTATUS SYSCALL_API NtInputSpaceRegionFromPoint( LONG x, LONG y, ULONG flags, void * region, ULONG size ) { SYSCALL_FUNC( NtInputSpaceRegionFromPoint ); }
BOOL SYSCALL_API NtIsOneCoreTransformMode( void ) { SYSCALL_FUNC( NtIsOneCoreTransformMode ); }
NTSTATUS SYSCALL_API NtKSTInitialize( void * arg1, ULONG arg2 ) { SYSCALL_FUNC( NtKSTInitialize ); }
NTSTATUS SYSCALL_API NtKSTWait( void ) { SYSCALL_FUNC( NtKSTWait ); }
NTSTATUS SYSCALL_API NtMITAccessibilityTimerNotification( ULONG timer_id ) { SYSCALL_FUNC( NtMITAccessibilityTimerNotification ); }
NTSTATUS SYSCALL_API NtMITActivateInputProcessing( HANDLE event, void * info ) { SYSCALL_FUNC( NtMITActivateInputProcessing ); }
NTSTATUS SYSCALL_API NtMITConfigureVirtualTouchpad( const void * config, ULONG size ) { SYSCALL_FUNC( NtMITConfigureVirtualTouchpad ); }
NTSTATUS SYSCALL_API NtMITCoreMsgKOpenConnectionTo( ULONG endpoint, HANDLE * out_handle ) { SYSCALL_FUNC( NtMITCoreMsgKOpenConnectionTo ); }
NTSTATUS SYSCALL_API NtMITDeactivateInputProcessing( void ) { SYSCALL_FUNC( NtMITDeactivateInputProcessing ); }
NTSTATUS SYSCALL_API NtMITDisableMouseIntercept( void ) { SYSCALL_FUNC( NtMITDisableMouseIntercept ); }
NTSTATUS SYSCALL_API NtMITDispatchCompletion( HANDLE handle, ULONG status ) { SYSCALL_FUNC( NtMITDispatchCompletion ); }
NTSTATUS SYSCALL_API NtMITEnableMouseIntercept( void * info ) { SYSCALL_FUNC( NtMITEnableMouseIntercept ); }
HANDLE SYSCALL_API NtMITGetCursorUpdateHandle( void ) { SYSCALL_FUNC( NtMITGetCursorUpdateHandle ); }
NTSTATUS SYSCALL_API NtMITInitMinuserThread( void * info ) { SYSCALL_FUNC( NtMITInitMinuserThread ); }
NTSTATUS SYSCALL_API NtMITMinuserSetInputTransformOffset( ULONG id, LONG x, LONG y ) { SYSCALL_FUNC( NtMITMinuserSetInputTransformOffset ); }
NTSTATUS SYSCALL_API NtMITMinuserWindowCreated( HWND hwnd ) { SYSCALL_FUNC( NtMITMinuserWindowCreated ); }
NTSTATUS SYSCALL_API NtMITMinuserWindowDestroyed( HWND hwnd ) { SYSCALL_FUNC( NtMITMinuserWindowDestroyed ); }
NTSTATUS SYSCALL_API NtMITPostMouseInputMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam ) { SYSCALL_FUNC( NtMITPostMouseInputMessage ); }
NTSTATUS SYSCALL_API NtMITPostThreadEventMessage( DWORD tid, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam, ULONG flags ) { SYSCALL_FUNC( NtMITPostThreadEventMessage ); }
NTSTATUS SYSCALL_API NtMITPostWindowEventMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam, ULONG flags ) { SYSCALL_FUNC( NtMITPostWindowEventMessage ); }
NTSTATUS SYSCALL_API NtMITPrepareReceiveInputMessage( HANDLE handle, void * arg2, void * arg3, void * arg4, void * arg5, ULONG arg6 ) { SYSCALL_FUNC( NtMITPrepareReceiveInputMessage ); }
NTSTATUS SYSCALL_API NtMITPrepareSendInputMessage( HANDLE handle, void * arg2, ULONG arg3 ) { SYSCALL_FUNC( NtMITPrepareSendInputMessage ); }
NTSTATUS SYSCALL_API NtMITProcessDelegateCapturedPointers( void * info ) { SYSCALL_FUNC( NtMITProcessDelegateCapturedPointers ); }
NTSTATUS SYSCALL_API NtMITSetForegroundRoutingInfo( const void * info ) { SYSCALL_FUNC( NtMITSetForegroundRoutingInfo ); }
NTSTATUS SYSCALL_API NtMITSetInputCallbacks( const void * callbacks ) { SYSCALL_FUNC( NtMITSetInputCallbacks ); }
NTSTATUS SYSCALL_API NtMITSetInputDelegationMode( ULONG arg1, ULONG arg2, ULONG arg3, ULONG arg4 ) { SYSCALL_FUNC( NtMITSetInputDelegationMode ); }
NTSTATUS SYSCALL_API NtMITSetInputObservationState( ULONG arg1, ULONG arg2, BOOL enable ) { SYSCALL_FUNC( NtMITSetInputObservationState ); }
NTSTATUS SYSCALL_API NtMITSetKeyboardInputRoutingPolicy( ULONG policy ) { SYSCALL_FUNC( NtMITSetKeyboardInputRoutingPolicy ); }
NTSTATUS SYSCALL_API NtMITSetKeyboardOverriderState( BOOL state ) { SYSCALL_FUNC( NtMITSetKeyboardOverriderState ); }
NTSTATUS SYSCALL_API NtMITSetLastInputRecipient( HWND hwnd ) { SYSCALL_FUNC( NtMITSetLastInputRecipient ); }
NTSTATUS SYSCALL_API NtMITSynthesizeKeyboardInput( const void * input, ULONG count, ULONG flags ) { SYSCALL_FUNC( NtMITSynthesizeKeyboardInput ); }
NTSTATUS SYSCALL_API NtMITSynthesizeMouseInput( const void * input, ULONG count, ULONG flags ) { SYSCALL_FUNC( NtMITSynthesizeMouseInput ); }
NTSTATUS SYSCALL_API NtMITSynthesizeTouchInput( const void * input ) { SYSCALL_FUNC( NtMITSynthesizeTouchInput ); }
NTSTATUS SYSCALL_API NtMITUninitMinuserThread( void ) { SYSCALL_FUNC( NtMITUninitMinuserThread ); }
NTSTATUS SYSCALL_API NtMITUpdateInputGlobals( ULONG arg1, ULONG arg2, const void * arg3, ULONG arg4, ULONG arg5 ) { SYSCALL_FUNC( NtMITUpdateInputGlobals ); }
NTSTATUS SYSCALL_API NtMapVisualRelativePoints( HWND hwnd_from, HWND hwnd_to, ULONG arg3, ULONG arg4, ULONG count, const POINT * in_pts, POINT * out_pts ) { SYSCALL_FUNC( NtMapVisualRelativePoints ); }
NTSTATUS SYSCALL_API NtMinGetInputTransform( HWND hwnd, ULONG flags, void * transform ) { SYSCALL_FUNC( NtMinGetInputTransform ); }
NTSTATUS SYSCALL_API NtMinInteropCoreMessagingWithInput( void * params ) { SYSCALL_FUNC( NtMinInteropCoreMessagingWithInput ); }
NTSTATUS SYSCALL_API NtMinQPeekForInput( void * arg1, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7, ULONG arg8, void * arg9 ) { SYSCALL_FUNC( NtMinQPeekForInput ); }
NTSTATUS SYSCALL_API NtMinQSuspendInputProcessing( BOOL suspend ) { SYSCALL_FUNC( NtMinQSuspendInputProcessing ); }
NTSTATUS SYSCALL_API NtMinQUpdateWakeMask( ULONG mask ) { SYSCALL_FUNC( NtMinQUpdateWakeMask ); }
NTSTATUS SYSCALL_API NtModerncoreBeginLayoutUpdate( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreBeginLayoutUpdate ); }
NTSTATUS SYSCALL_API NtModerncoreCreateDCompositionHwndTarget( HWND hwnd, ULONG flags, BOOL topmost, HANDLE * out_target ) { SYSCALL_FUNC( NtModerncoreCreateDCompositionHwndTarget ); }
NTSTATUS SYSCALL_API NtModerncoreCreateGDIHwndTarget( HWND hwnd, ULONG flags, HANDLE * out_target ) { SYSCALL_FUNC( NtModerncoreCreateGDIHwndTarget ); }
NTSTATUS SYSCALL_API NtModerncoreDestroyDCompositionHwndTarget( HWND hwnd, ULONG flags, BOOL topmost ) { SYSCALL_FUNC( NtModerncoreDestroyDCompositionHwndTarget ); }
NTSTATUS SYSCALL_API NtModerncoreDestroyGDIHwndTarget( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreDestroyGDIHwndTarget ); }
NTSTATUS SYSCALL_API NtModerncoreEnableResizeLayoutSynchronization( HWND hwnd, ULONG flags, BOOL enable ) { SYSCALL_FUNC( NtModerncoreEnableResizeLayoutSynchronization ); }
NTSTATUS SYSCALL_API NtModerncoreGetNavigationWindowVisual( HWND hwnd, ULONG flags, HANDLE * out_visual ) { SYSCALL_FUNC( NtModerncoreGetNavigationWindowVisual ); }
NTSTATUS SYSCALL_API NtModerncoreGetResizeDCompositionSynchronizationObject( HWND hwnd, ULONG flags, HANDLE * out_sync ) { SYSCALL_FUNC( NtModerncoreGetResizeDCompositionSynchronizationObject ); }
NTSTATUS SYSCALL_API NtModerncoreGetWindowContentVisual( HWND hwnd, ULONG flags, void * arg3, HANDLE * out_visual ) { SYSCALL_FUNC( NtModerncoreGetWindowContentVisual ); }
NTSTATUS SYSCALL_API NtModerncoreIdleTimerThread( void ) { SYSCALL_FUNC( NtModerncoreIdleTimerThread ); }
BOOL SYSCALL_API NtModerncoreIsResizeLayoutSynchronizationEnabled( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreIsResizeLayoutSynchronizationEnabled ); }
NTSTATUS SYSCALL_API NtModerncoreProcessConnect( HANDLE port, void * info ) { SYSCALL_FUNC( NtModerncoreProcessConnect ); }
NTSTATUS SYSCALL_API NtModerncoreRegisterEnhancedNavigationWindowHandle( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreRegisterEnhancedNavigationWindowHandle ); }
NTSTATUS SYSCALL_API NtModerncoreRegisterNavigationWindowHandle( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreRegisterNavigationWindowHandle ); }
NTSTATUS SYSCALL_API NtModerncoreSetNavigationServiceSid( const void * sid ) { SYSCALL_FUNC( NtModerncoreSetNavigationServiceSid ); }
NTSTATUS SYSCALL_API NtModerncoreUnregisterNavigationWindowHandle( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtModerncoreUnregisterNavigationWindowHandle ); }
NTSTATUS SYSCALL_API NtNotifyPresentToCompositionSurface( HANDLE surface, const void * info ) { SYSCALL_FUNC( NtNotifyPresentToCompositionSurface ); }
NTSTATUS SYSCALL_API NtOpenCompositionSurfaceDirtyRegion( HANDLE surface, const void * luid, void * hrgn, ULONG flags ) { SYSCALL_FUNC( NtOpenCompositionSurfaceDirtyRegion ); }
NTSTATUS SYSCALL_API NtOpenCompositionSurfaceRealizationInfo( HANDLE surface, const void * luid, void * info, ULONG size ) { SYSCALL_FUNC( NtOpenCompositionSurfaceRealizationInfo ); }
NTSTATUS SYSCALL_API NtOpenCompositionSurfaceSectionInfo( HANDLE surface, const void * luid, HANDLE * out_sec, void * info ) { SYSCALL_FUNC( NtOpenCompositionSurfaceSectionInfo ); }
NTSTATUS SYSCALL_API NtOpenCompositionSurfaceSwapChainHandleInfo( HANDLE surface, const void * luid, void * info ) { SYSCALL_FUNC( NtOpenCompositionSurfaceSwapChainHandleInfo ); }
NTSTATUS SYSCALL_API NtQueryCompositionInputIsImplicit( HANDLE handle, BOOL * is_implicit ) { SYSCALL_FUNC( NtQueryCompositionInputIsImplicit ); }
NTSTATUS SYSCALL_API NtQueryCompositionInputQueueAndTransform( HANDLE handle, void * queue_info, void * xform, ULONG flags ) { SYSCALL_FUNC( NtQueryCompositionInputQueueAndTransform ); }
NTSTATUS SYSCALL_API NtQueryCompositionInputSink( HANDLE handle, void * info ) { SYSCALL_FUNC( NtQueryCompositionInputSink ); }
NTSTATUS SYSCALL_API NtQueryCompositionInputSinkLuid( HANDLE handle, LUID * luid ) { SYSCALL_FUNC( NtQueryCompositionInputSinkLuid ); }
NTSTATUS SYSCALL_API NtQueryCompositionInputSinkViewId( HANDLE handle, ULONG * view_id ) { SYSCALL_FUNC( NtQueryCompositionInputSinkViewId ); }
NTSTATUS SYSCALL_API NtQueryCompositionSurfaceBinding( HANDLE surface, void * buf, ULONG * size ) { SYSCALL_FUNC( NtQueryCompositionSurfaceBinding ); }
NTSTATUS SYSCALL_API NtQueryCompositionSurfaceFrameRate( HANDLE surface, void * frame_rate ) { SYSCALL_FUNC( NtQueryCompositionSurfaceFrameRate ); }
NTSTATUS SYSCALL_API NtQueryCompositionSurfaceHDRMetaData( HANDLE surface, const void * luid, ULONG * type, void * metadata, ULONG * size ) { SYSCALL_FUNC( NtQueryCompositionSurfaceHDRMetaData ); }
NTSTATUS SYSCALL_API NtQueryCompositionSurfaceRenderingRealization( HANDLE surface, void * info ) { SYSCALL_FUNC( NtQueryCompositionSurfaceRenderingRealization ); }
NTSTATUS SYSCALL_API NtQueryCompositionSurfaceStatistics( HANDLE surface, void * stats ) { SYSCALL_FUNC( NtQueryCompositionSurfaceStatistics ); }
NTSTATUS SYSCALL_API NtRIMAddInputObserver( void * arg1, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7, HANDLE * out_observer ) { SYSCALL_FUNC( NtRIMAddInputObserver ); }
NTSTATUS SYSCALL_API NtRIMAreSiblingDevices( HANDLE dev1, HANDLE dev2, BOOL * are_siblings ) { SYSCALL_FUNC( NtRIMAreSiblingDevices ); }
NTSTATUS SYSCALL_API NtRIMDeviceIoControl( HANDLE rim, HANDLE device, ULONG ioctl, void * in_buf, ULONG in_size, void * out_buf, ULONG out_size, ULONG * ret_size, BOOL async ) { SYSCALL_FUNC( NtRIMDeviceIoControl ); }
NTSTATUS SYSCALL_API NtRIMEnableMonitorMappingForDevice( HANDLE rim, HANDLE device, HMONITOR monitor ) { SYSCALL_FUNC( NtRIMEnableMonitorMappingForDevice ); }
NTSTATUS SYSCALL_API NtRIMFreeInputBuffer( HANDLE rim, void * buf ) { SYSCALL_FUNC( NtRIMFreeInputBuffer ); }
NTSTATUS SYSCALL_API NtRIMGetDevicePreparsedData( HANDLE rim, HANDLE device, void * buf, ULONG * size ) { SYSCALL_FUNC( NtRIMGetDevicePreparsedData ); }
NTSTATUS SYSCALL_API NtRIMGetDevicePreparsedDataLockfree( HANDLE device, void * buf, ULONG * size ) { SYSCALL_FUNC( NtRIMGetDevicePreparsedDataLockfree ); }
NTSTATUS SYSCALL_API NtRIMGetDeviceProperties( HANDLE rim, HANDLE device, void * props ) { SYSCALL_FUNC( NtRIMGetDeviceProperties ); }
NTSTATUS SYSCALL_API NtRIMGetDevicePropertiesLockfree( HANDLE device, void * props ) { SYSCALL_FUNC( NtRIMGetDevicePropertiesLockfree ); }
NTSTATUS SYSCALL_API NtRIMGetPhysicalDeviceRect( HANDLE rim, HANDLE device, RECT * rect ) { SYSCALL_FUNC( NtRIMGetPhysicalDeviceRect ); }
NTSTATUS SYSCALL_API NtRIMGetSourceProcessId( HANDLE rim, HANDLE device, DWORD * pid ) { SYSCALL_FUNC( NtRIMGetSourceProcessId ); }
NTSTATUS SYSCALL_API NtRIMObserveNextInput( HANDLE observer ) { SYSCALL_FUNC( NtRIMObserveNextInput ); }
NTSTATUS SYSCALL_API NtRIMOnAsyncPnpWorkNotification( HANDLE rim ) { SYSCALL_FUNC( NtRIMOnAsyncPnpWorkNotification ); }
NTSTATUS SYSCALL_API NtRIMOnPnpNotification( HANDLE rim ) { SYSCALL_FUNC( NtRIMOnPnpNotification ); }
NTSTATUS SYSCALL_API NtRIMOnTimerNotification( HANDLE rim ) { SYSCALL_FUNC( NtRIMOnTimerNotification ); }
NTSTATUS SYSCALL_API NtRIMQueryDevicePath( HANDLE device, UNICODE_STRING * path ) { SYSCALL_FUNC( NtRIMQueryDevicePath ); }
NTSTATUS SYSCALL_API NtRIMReadInput( HANDLE rim, void * buf, ULONG size, HANDLE event, void * io_status, void * apc, void * context ) { SYSCALL_FUNC( NtRIMReadInput ); }
NTSTATUS SYSCALL_API NtRIMRegisterForInput( ULONG type, const UNICODE_STRING * name, ULONG flags, void * pnp_cb, void * arg5, HANDLE event, void * arg7, void * arg8, HANDLE * out_handle ) { SYSCALL_FUNC( NtRIMRegisterForInput ); }
NTSTATUS SYSCALL_API NtRIMRegisterForInputEx( ULONG type, const UNICODE_STRING * name, ULONG flags, void * pnp_cb, void * arg5, HANDLE event, void * arg7, void * arg8, ULONG arg9, HANDLE * out_handle ) { SYSCALL_FUNC( NtRIMRegisterForInputEx ); }
NTSTATUS SYSCALL_API NtRIMRemoveInputObserver( HANDLE observer ) { SYSCALL_FUNC( NtRIMRemoveInputObserver ); }
NTSTATUS SYSCALL_API NtRIMSetDeadzoneRotation( ULONG rotation ) { SYSCALL_FUNC( NtRIMSetDeadzoneRotation ); }
NTSTATUS SYSCALL_API NtRIMSetExtendedDeviceProperty( HANDLE device, ULONG prop, const void * value ) { SYSCALL_FUNC( NtRIMSetExtendedDeviceProperty ); }
NTSTATUS SYSCALL_API NtRIMSetTestModeStatus( BOOL enable ) { SYSCALL_FUNC( NtRIMSetTestModeStatus ); }
NTSTATUS SYSCALL_API NtRIMUnregisterForInput( HANDLE rim ) { SYSCALL_FUNC( NtRIMUnregisterForInput ); }
NTSTATUS SYSCALL_API NtRIMUpdateInputObserverRegistration( HANDLE observer, ULONG flags, void * arg3, ULONG arg4 ) { SYSCALL_FUNC( NtRIMUpdateInputObserverRegistration ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceAnalogExclusive( HANDLE surface, BOOL exclusive ) { SYSCALL_FUNC( NtSetCompositionSurfaceAnalogExclusive ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceBufferUsage( HANDLE surface, const void * luid, ULONG usage, ULONG arg4, ULONG arg5 ) { SYSCALL_FUNC( NtSetCompositionSurfaceBufferUsage ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceDirectFlipState( HANDLE surface, const void * luid, BOOL direct, ULONG flags ) { SYSCALL_FUNC( NtSetCompositionSurfaceDirectFlipState ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceFlipAwayFence( HANDLE surface, const void * luid, HANDLE fence, ULONG val_lo, ULONG val_hi ) { SYSCALL_FUNC( NtSetCompositionSurfaceFlipAwayFence ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceIndependentFlipInfo( HANDLE surface, const void * luid, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7, void * arg8 ) { SYSCALL_FUNC( NtSetCompositionSurfaceIndependentFlipInfo ); }
NTSTATUS SYSCALL_API NtSetCompositionSurfaceStatistics( HANDLE surface, const void * luid, const void * stats ) { SYSCALL_FUNC( NtSetCompositionSurfaceStatistics ); }
NTSTATUS SYSCALL_API NtSetCursorInputSpace( ULONG space_id, ULONG flags ) { SYSCALL_FUNC( NtSetCursorInputSpace ); }
NTSTATUS SYSCALL_API NtSetPointerDeviceInputSpace( HANDLE device, ULONG space_id, ULONG flags ) { SYSCALL_FUNC( NtSetPointerDeviceInputSpace ); }
NTSTATUS SYSCALL_API NtSetShellCursorState( ULONG state, ULONG arg2, ULONG arg3 ) { SYSCALL_FUNC( NtSetShellCursorState ); }
NTSTATUS SYSCALL_API NtTokenManagerConfirmOutstandingAnalogToken( void ) { SYSCALL_FUNC( NtTokenManagerConfirmOutstandingAnalogToken ); }
NTSTATUS SYSCALL_API NtTokenManagerCreateCompositionTokenHandle( HANDLE surface, const void * luid, ULONG arg3, ULONG arg4, ULONG arg5, HANDLE * out_token ) { SYSCALL_FUNC( NtTokenManagerCreateCompositionTokenHandle ); }
NTSTATUS SYSCALL_API NtTokenManagerCreateFlipObjectReturnTokenHandle( HANDLE flip_obj, ULONG flags, HANDLE * out_token ) { SYSCALL_FUNC( NtTokenManagerCreateFlipObjectReturnTokenHandle ); }
NTSTATUS SYSCALL_API NtTokenManagerCreateFlipObjectTokenHandle( HANDLE flip_obj, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7, ULONG arg8, HANDLE * out_token ) { SYSCALL_FUNC( NtTokenManagerCreateFlipObjectTokenHandle ); }
NTSTATUS SYSCALL_API NtTokenManagerGetAnalogExclusiveSurfaceUpdates( void * arg1, ULONG arg2, void * arg3, ULONG arg4, ULONG * out_count ) { SYSCALL_FUNC( NtTokenManagerGetAnalogExclusiveSurfaceUpdates ); }
NTSTATUS SYSCALL_API NtTokenManagerGetAnalogExclusiveTokenEvent( HANDLE * out_event ) { SYSCALL_FUNC( NtTokenManagerGetAnalogExclusiveTokenEvent ); }
NTSTATUS SYSCALL_API NtTokenManagerOpenSectionAndEvents( void ** out_section, SIZE_T * out_size, HANDLE * out_event1, HANDLE * out_event2 ) { SYSCALL_FUNC( NtTokenManagerOpenSectionAndEvents ); }
NTSTATUS SYSCALL_API NtTokenManagerThread( HANDLE event ) { SYSCALL_FUNC( NtTokenManagerThread ); }
NTSTATUS SYSCALL_API NtUnBindCompositionSurface( HANDLE surface, const void * luid ) { SYSCALL_FUNC( NtUnBindCompositionSurface ); }
NTSTATUS SYSCALL_API NtUpdateInputSinkTransforms( const void * entries, ULONG count ) { SYSCALL_FUNC( NtUpdateInputSinkTransforms ); }
BOOL SYSCALL_API NtUserAcquireIAMKey( ULONG64 * key ) { SYSCALL_FUNC( NtUserAcquireIAMKey ); }
BOOL SYSCALL_API NtUserAcquireInteractiveControlBackgroundAccess( ULONG dev_id, ULONG arg2, BOOL acquire ) { SYSCALL_FUNC( NtUserAcquireInteractiveControlBackgroundAccess ); }
BOOL SYSCALL_API NtUserAddVisualIdentifier( HWND hwnd, ULONG * out_id ) { SYSCALL_FUNC( NtUserAddVisualIdentifier ); }
BOOL SYSCALL_API NtUserAllowForegroundActivation( void ) { SYSCALL_FUNC( NtUserAllowForegroundActivation ); }
NTSTATUS SYSCALL_API NtUserApplyWindowAction( HWND hwnd, const void * action ) { SYSCALL_FUNC( NtUserApplyWindowAction ); }
BOOL SYSCALL_API NtUserAutoRotateScreen( ULONG orientation ) { SYSCALL_FUNC( NtUserAutoRotateScreen ); }
BOOL SYSCALL_API NtUserBeginLayoutUpdate( HWND hwnd ) { SYSCALL_FUNC( NtUserBeginLayoutUpdate ); }
BOOL SYSCALL_API NtUserBitBltSysBmp( HDC hdc, INT x, INT y, UINT id, DWORD rop ) { SYSCALL_FUNC( NtUserBitBltSysBmp ); }
BOOL SYSCALL_API NtUserBroadcastImeShowStatusChange( HWND hwnd, BOOL show ) { SYSCALL_FUNC( NtUserBroadcastImeShowStatusChange ); }
BOOL SYSCALL_API NtUserBroadcastThemeChangeEvent( ULONG_PTR wparam, LONG_PTR lparam ) { SYSCALL_FUNC( NtUserBroadcastThemeChangeEvent ); }
BOOL SYSCALL_API NtUserCalcMenuBar( HWND hwnd, INT left, INT width, INT top, RECT * rect ) { SYSCALL_FUNC( NtUserCalcMenuBar ); }
ULONG_PTR SYSCALL_API NtUserCallHwndLock( HWND hwnd, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndLock ); }
ULONG_PTR SYSCALL_API NtUserCallHwndLockSafe( HWND hwnd, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndLockSafe ); }
ULONG_PTR SYSCALL_API NtUserCallHwndOpt( HWND hwnd, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndOpt ); }
ULONG_PTR SYSCALL_API NtUserCallHwndParamLock( HWND hwnd, DWORD_PTR param, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndParamLock ); }
ULONG_PTR SYSCALL_API NtUserCallHwndParamLockSafe( HWND hwnd, DWORD_PTR param, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndParamLockSafe ); }
ULONG_PTR SYSCALL_API NtUserCallHwndSafe( HWND hwnd, DWORD code ) { SYSCALL_FUNC( NtUserCallHwndSafe ); }
BOOL SYSCALL_API NtUserCanBrokerForceForeground( DWORD pid ) { SYSCALL_FUNC( NtUserCanBrokerForceForeground ); }
BOOL SYSCALL_API NtUserCancelQueueEventCompletionPacket( void ) { SYSCALL_FUNC( NtUserCancelQueueEventCompletionPacket ); }
NTSTATUS SYSCALL_API NtUserCheckAccessForIntegrityLevel( DWORD pid, ULONG level, ULONG * result ) { SYSCALL_FUNC( NtUserCheckAccessForIntegrityLevel ); }
BOOL SYSCALL_API NtUserCheckImeShowStatusInThread( HWND hwnd ) { SYSCALL_FUNC( NtUserCheckImeShowStatusInThread ); }
NTSTATUS SYSCALL_API NtUserCitSetInfo( const void * info, ULONG size ) { SYSCALL_FUNC( NtUserCitSetInfo ); }
BOOL SYSCALL_API NtUserClearWakeMask( void ) { SYSCALL_FUNC( NtUserClearWakeMask ); }
BOOL SYSCALL_API NtUserClearWindowState( HWND hwnd, ULONG state ) { SYSCALL_FUNC( NtUserClearWindowState ); }
BOOL SYSCALL_API NtUserCompositionInputSinkLuidFromPoint( HWND hwnd, LONG x, LONG y, LUID * luid, ULONG * flags ) { SYSCALL_FUNC( NtUserCompositionInputSinkLuidFromPoint ); }
BOOL SYSCALL_API NtUserCompositionInputSinkViewInstanceIdFromPoint( const POINT * pt, ULONG * view_id ) { SYSCALL_FUNC( NtUserCompositionInputSinkViewInstanceIdFromPoint ); }
NTSTATUS SYSCALL_API NtUserConfigureActivationObject( HANDLE obj, ULONG arg2, ULONG arg3, void * arg4, ULONG arg5 ) { SYSCALL_FUNC( NtUserConfigureActivationObject ); }
BOOL SYSCALL_API NtUserConfirmResizeCommit( HWND hwnd ) { SYSCALL_FUNC( NtUserConfirmResizeCommit ); }
NTSTATUS SYSCALL_API NtUserConsoleControl( ULONG control, void * info, ULONG size ) { SYSCALL_FUNC( NtUserConsoleControl ); }
HANDLE SYSCALL_API NtUserConvertMemHandle( const void * data, ULONG size ) { SYSCALL_FUNC( NtUserConvertMemHandle ); }
BOOL SYSCALL_API NtUserConvertPrimaryPointerToMouseDrag( void ) { SYSCALL_FUNC( NtUserConvertPrimaryPointerToMouseDrag ); }
BOOL SYSCALL_API NtUserConvertToInterceptWindow( HWND hwnd ) { SYSCALL_FUNC( NtUserConvertToInterceptWindow ); }
ULONG SYSCALL_API NtUserCreateActivationGroup( ULONG flags ) { SYSCALL_FUNC( NtUserCreateActivationGroup ); }
NTSTATUS SYSCALL_API NtUserCreateActivationObject( ULONG flags, const void * info, HANDLE * out_obj ) { SYSCALL_FUNC( NtUserCreateActivationObject ); }
NTSTATUS SYSCALL_API NtUserCreateBaseWindow( void * params, ULONG flags, HWND * out_hwnd ) { SYSCALL_FUNC( NtUserCreateBaseWindow ); }
NTSTATUS SYSCALL_API NtUserCreateLayoutSyncForHwnd( HWND hwnd, HANDLE * out_sync ) { SYSCALL_FUNC( NtUserCreateLayoutSyncForHwnd ); }
ULONG SYSCALL_API NtUserCreateLocalMemHandle( HANDLE hmem, void * buf, ULONG size, ULONG * needed ) { SYSCALL_FUNC( NtUserCreateLocalMemHandle ); }
HANDLE SYSCALL_API NtUserCreatePalmRejectionDelayZone( HWND hwnd, const RECT * rect, ULONG arg3, ULONG arg4, ULONG arg5 ) { SYSCALL_FUNC( NtUserCreatePalmRejectionDelayZone ); }
HANDLE SYSCALL_API NtUserCreateSyntheticPointerDevice2( ULONG pointer_type, ULONG max_count ) { SYSCALL_FUNC( NtUserCreateSyntheticPointerDevice2 ); }
NTSTATUS SYSCALL_API NtUserCreateSystemThreads( void ) { SYSCALL_FUNC( NtUserCreateSystemThreads ); }
ULONG SYSCALL_API NtUserCreateWindowGroup( HWND hwnd ) { SYSCALL_FUNC( NtUserCreateWindowGroup ); }
BOOL SYSCALL_API NtUserCsDdeUninitialize( HANDLE inst ) { SYSCALL_FUNC( NtUserCsDdeUninitialize ); }
NTSTATUS SYSCALL_API NtUserCtxDisplayIOCtl( ULONG ioctl, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserCtxDisplayIOCtl ); }
ULONG SYSCALL_API NtUserDWP_GetEnabledPopupOffset( HWND hwnd ) { SYSCALL_FUNC( NtUserDWP_GetEnabledPopupOffset ); }
UINT SYSCALL_API NtUserDdeInitialize( HANDLE * inst, HWND * hwnd, ULONG * mon_flags, DWORD cmd, void * user_ctx ) { SYSCALL_FUNC( NtUserDdeInitialize ); }
BOOL SYSCALL_API NtUserDefSetText( HWND hwnd, const UNICODE_STRING * str ) { SYSCALL_FUNC( NtUserDefSetText ); }
BOOL SYSCALL_API NtUserDeferredDesktopRotation( void ) { SYSCALL_FUNC( NtUserDeferredDesktopRotation ); }
BOOL SYSCALL_API NtUserDelegateCapturePointers( HWND hwnd, const UINT * pointers, UINT count ) { SYSCALL_FUNC( NtUserDelegateCapturePointers ); }
BOOL SYSCALL_API NtUserDelegateInput( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6 ) { SYSCALL_FUNC( NtUserDelegateInput ); }
BOOL SYSCALL_API NtUserDeleteWindowGroup( ULONG group_id ) { SYSCALL_FUNC( NtUserDeleteWindowGroup ); }
BOOL SYSCALL_API NtUserDestroyActivationGroup( ULONG group_id ) { SYSCALL_FUNC( NtUserDestroyActivationGroup ); }
NTSTATUS SYSCALL_API NtUserDestroyActivationObject( HANDLE obj ) { SYSCALL_FUNC( NtUserDestroyActivationObject ); }
BOOL SYSCALL_API NtUserDestroyPalmRejectionDelayZone( HANDLE zone ) { SYSCALL_FUNC( NtUserDestroyPalmRejectionDelayZone ); }
BOOL SYSCALL_API NtUserDirectedYield( DWORD tid ) { SYSCALL_FUNC( NtUserDirectedYield ); }
BOOL SYSCALL_API NtUserDisableImmersiveOwner( HWND hwnd ) { SYSCALL_FUNC( NtUserDisableImmersiveOwner ); }
BOOL SYSCALL_API NtUserDoInitMessagePumpHook( void ) { SYSCALL_FUNC( NtUserDoInitMessagePumpHook ); }
BOOL SYSCALL_API NtUserDoMenuOperation( void * params ) { SYSCALL_FUNC( NtUserDoMenuOperation ); }
BOOL SYSCALL_API NtUserDoSoundConnect( void ) { SYSCALL_FUNC( NtUserDoSoundConnect ); }
BOOL SYSCALL_API NtUserDoSoundDisconnect( void ) { SYSCALL_FUNC( NtUserDoSoundDisconnect ); }
BOOL SYSCALL_API NtUserDoUninitMessagePumpHook( void ) { SYSCALL_FUNC( NtUserDoUninitMessagePumpHook ); }
BOOL SYSCALL_API NtUserDownlevelTouchpad( ULONG arg1, void * arg2 ) { SYSCALL_FUNC( NtUserDownlevelTouchpad ); }
NTSTATUS SYSCALL_API NtUserDrainThreadCoreMessagingCompletions( void ) { SYSCALL_FUNC( NtUserDrainThreadCoreMessagingCompletions ); }
NTSTATUS SYSCALL_API NtUserDrainThreadCoreMessagingCompletions2( ULONG flags ) { SYSCALL_FUNC( NtUserDrainThreadCoreMessagingCompletions2 ); }
BOOL SYSCALL_API NtUserDrawAnimatedRects( HWND hwnd, INT id_ani, const RECT * from, const RECT * to ) { SYSCALL_FUNC( NtUserDrawAnimatedRects ); }
BOOL SYSCALL_API NtUserDrawCaption( HWND hwnd, HDC hdc, const RECT * rect, UINT flags ) { SYSCALL_FUNC( NtUserDrawCaption ); }
HANDLE SYSCALL_API NtUserDwmGetRemoteSessionOcclusionEvent( void ) { SYSCALL_FUNC( NtUserDwmGetRemoteSessionOcclusionEvent ); }
BOOL SYSCALL_API NtUserDwmGetRemoteSessionOcclusionState( void ) { SYSCALL_FUNC( NtUserDwmGetRemoteSessionOcclusionState ); }
ULONG SYSCALL_API NtUserDwmGetThreadDesktopID( DWORD tid ) { SYSCALL_FUNC( NtUserDwmGetThreadDesktopID ); }
NTSTATUS SYSCALL_API NtUserDwmKernelShutdown( void ) { SYSCALL_FUNC( NtUserDwmKernelShutdown ); }
NTSTATUS SYSCALL_API NtUserDwmKernelStartup( void ) { SYSCALL_FUNC( NtUserDwmKernelStartup ); }
BOOL SYSCALL_API NtUserDwmLockScreenUpdates( BOOL lock ) { SYSCALL_FUNC( NtUserDwmLockScreenUpdates ); }
BOOL SYSCALL_API NtUserDwmValidateWindow( HWND hwnd, HANDLE surface ) { SYSCALL_FUNC( NtUserDwmValidateWindow ); }
BOOL SYSCALL_API NtUserEnableIAMAccess( ULONG_PTR key, BOOL enable ) { SYSCALL_FUNC( NtUserEnableIAMAccess ); }
BOOL SYSCALL_API NtUserEnableModernAppWindowKeyboardIntercept( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserEnableModernAppWindowKeyboardIntercept ); }
BOOL SYSCALL_API NtUserEnablePerMonitorMenuScaling( void ) { SYSCALL_FUNC( NtUserEnablePerMonitorMenuScaling ); }
BOOL SYSCALL_API NtUserEnableResizeLayoutSynchronization( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserEnableResizeLayoutSynchronization ); }
BOOL SYSCALL_API NtUserEnableShellWindowManagementBehavior( ULONG behavior, BOOL enable ) { SYSCALL_FUNC( NtUserEnableShellWindowManagementBehavior ); }
BOOL SYSCALL_API NtUserEnableSoftwareCursorForScreenCapture( BOOL enable ) { SYSCALL_FUNC( NtUserEnableSoftwareCursorForScreenCapture ); }
BOOL SYSCALL_API NtUserEnableSynchronizedLayout( BOOL enable ) { SYSCALL_FUNC( NtUserEnableSynchronizedLayout ); }
BOOL SYSCALL_API NtUserEnableTouchPad( BOOL enable ) { SYSCALL_FUNC( NtUserEnableTouchPad ); }
BOOL SYSCALL_API NtUserEnableWindowGroupPolicy( BOOL enable ) { SYSCALL_FUNC( NtUserEnableWindowGroupPolicy ); }
BOOL SYSCALL_API NtUserEnableWindowResizeOptimization( HWND hwnd, ULONG flags, BOOL enable ) { SYSCALL_FUNC( NtUserEnableWindowResizeOptimization ); }
BOOL SYSCALL_API NtUserEnableWindowShellWindowManagementBehavior( HWND hwnd, ULONG behavior, BOOL enable ) { SYSCALL_FUNC( NtUserEnableWindowShellWindowManagementBehavior ); }
BOOL SYSCALL_API NtUserEnterMoveSizeLoop( HWND hwnd, LONG x, LONG y, UINT hit_test ) { SYSCALL_FUNC( NtUserEnterMoveSizeLoop ); }
BOOL SYSCALL_API NtUserEvent( void * event_info ) { SYSCALL_FUNC( NtUserEvent ); }
BOOL SYSCALL_API NtUserFillWindow( HWND parent, HWND hwnd, HDC hdc, HBRUSH brush ) { SYSCALL_FUNC( NtUserFillWindow ); }
BOOL SYSCALL_API NtUserForceEnableNumpadTranslation( BOOL enable ) { SYSCALL_FUNC( NtUserForceEnableNumpadTranslation ); }
BOOL SYSCALL_API NtUserForceWindowToDpiForTest( HWND hwnd, UINT dpi ) { SYSCALL_FUNC( NtUserForceWindowToDpiForTest ); }
BOOL SYSCALL_API NtUserFrostCrashedWindow( HWND hwnd, HWND ghost ) { SYSCALL_FUNC( NtUserFrostCrashedWindow ); }
LONG SYSCALL_API NtUserFunctionalizeDisplayConfig( UINT num_paths, void * paths, UINT num_modes, void * modes, UINT flags, void * topology ) { SYSCALL_FUNC( NtUserFunctionalizeDisplayConfig ); }
BOOL SYSCALL_API NtUserGetAltTabInfo( HWND hwnd, INT item, void * info, WCHAR * item_text, UINT cch_text, BOOL ansi ) { SYSCALL_FUNC( NtUserGetAltTabInfo ); }
DWORD SYSCALL_API NtUserGetAppImeLevel( HWND hwnd ) { SYSCALL_FUNC( NtUserGetAppImeLevel ); }
ULONG_PTR SYSCALL_API NtUserGetCPD( HWND hwnd, DWORD options, ULONG_PTR data ) { SYSCALL_FUNC( NtUserGetCPD ); }
HANDLE SYSCALL_API NtUserGetClassIcoCur( HWND hwnd, INT index ) { SYSCALL_FUNC( NtUserGetClassIcoCur ); }
BOOL SYSCALL_API NtUserGetClipboardAccessToken( HANDLE * out_token, ACCESS_MASK access ) { SYSCALL_FUNC( NtUserGetClipboardAccessToken ); }
BOOL SYSCALL_API NtUserGetComboBoxInfo( HWND hwnd, COMBOBOXINFO * info ) { SYSCALL_FUNC( NtUserGetComboBoxInfo ); }
HBRUSH SYSCALL_API NtUserGetControlBrush( HWND hwnd, HDC hdc, UINT type ) { SYSCALL_FUNC( NtUserGetControlBrush ); }
HBRUSH SYSCALL_API NtUserGetControlColor( HWND parent, HWND hwnd, HDC hdc, UINT type ) { SYSCALL_FUNC( NtUserGetControlColor ); }
BOOL SYSCALL_API NtUserGetDCompositionHwndBitmap( HWND hwnd, HBITMAP * out_bitmap ) { SYSCALL_FUNC( NtUserGetDCompositionHwndBitmap ); }
BOOL SYSCALL_API NtUserGetDManipHookInitFunction( WCHAR * module_name, WCHAR * func_name ) { SYSCALL_FUNC( NtUserGetDManipHookInitFunction ); }
BOOL SYSCALL_API NtUserGetDesktopVisualTransform( void * transform ) { SYSCALL_FUNC( NtUserGetDesktopVisualTransform ); }
ULONG SYSCALL_API NtUserGetDeviceChangeInfo( void ) { SYSCALL_FUNC( NtUserGetDeviceChangeInfo ); }
BOOL SYSCALL_API NtUserGetDwmCursorShape( HANDLE cursor, void * info, void * buf, ULONG * size ) { SYSCALL_FUNC( NtUserGetDwmCursorShape ); }
BOOL SYSCALL_API NtUserGetExtendedPointerDeviceProperty( HANDLE device, void * prop ) { SYSCALL_FUNC( NtUserGetExtendedPointerDeviceProperty ); }
BOOL SYSCALL_API NtUserGetGestureExtArgs( HANDLE gesture_info, ULONG size, void * extra ) { SYSCALL_FUNC( NtUserGetGestureExtArgs ); }
DWORD SYSCALL_API NtUserGetGuiResources( HANDLE process, DWORD flags ) { SYSCALL_FUNC( NtUserGetGuiResources ); }
BOOL SYSCALL_API NtUserGetHDevName( HANDLE hdev, WCHAR * name ) { SYSCALL_FUNC( NtUserGetHDevName ); }
BOOL SYSCALL_API NtUserGetHimetricScaleFactorFromPixelLocation( LONG x, LONG y, LONG * scale_x, LONG * scale_y, HMONITOR * mon ) { SYSCALL_FUNC( NtUserGetHimetricScaleFactorFromPixelLocation ); }
BOOL SYSCALL_API NtUserGetIMEShowStatus( void ) { SYSCALL_FUNC( NtUserGetIMEShowStatus ); }
BOOL SYSCALL_API NtUserGetImeHotKey( DWORD id, UINT * modifiers, UINT * vkey, HKL * hkl ) { SYSCALL_FUNC( NtUserGetImeHotKey ); }
BOOL SYSCALL_API NtUserGetImeInfoEx( void * info, ULONG type ) { SYSCALL_FUNC( NtUserGetImeInfoEx ); }
NTSTATUS SYSCALL_API NtUserGetInputContainerId( HWND hwnd, ULONG flags, void * id, ULONG size ) { SYSCALL_FUNC( NtUserGetInputContainerId ); }
HANDLE SYSCALL_API NtUserGetInputEvent( DWORD flags ) { SYSCALL_FUNC( NtUserGetInputEvent ); }
BOOL SYSCALL_API NtUserGetInputLocaleInfo( HKL hkl, void * info ) { SYSCALL_FUNC( NtUserGetInputLocaleInfo ); }
BOOL SYSCALL_API NtUserGetInteractiveControlDeviceInfo( ULONG dev_id, void * info ) { SYSCALL_FUNC( NtUserGetInteractiveControlDeviceInfo ); }
BOOL SYSCALL_API NtUserGetInteractiveControlInfo( ULONG dev_id, void * info ) { SYSCALL_FUNC( NtUserGetInteractiveControlInfo ); }
BOOL SYSCALL_API NtUserGetInteractiveCtrlSupportedWaveforms( ULONG dev_id, ULONG * count, void * waveforms ) { SYSCALL_FUNC( NtUserGetInteractiveCtrlSupportedWaveforms ); }
INT SYSCALL_API NtUserGetKeyboardType( INT type ) { SYSCALL_FUNC( NtUserGetKeyboardType ); }
BOOL SYSCALL_API NtUserGetLatestInputMessageData( void * data ) { SYSCALL_FUNC( NtUserGetLatestInputMessageData ); }
DWORD SYSCALL_API NtUserGetListBoxInfo( HWND hwnd ) { SYSCALL_FUNC( NtUserGetListBoxInfo ); }
ULONG SYSCALL_API NtUserGetMinuserIdForBaseWindow( HWND hwnd ) { SYSCALL_FUNC( NtUserGetMinuserIdForBaseWindow ); }
HWND SYSCALL_API NtUserGetModernAppWindow( HWND hwnd ) { SYSCALL_FUNC( NtUserGetModernAppWindow ); }
BOOL SYSCALL_API NtUserGetOemBitmapSize( UINT id, SIZE * size ) { SYSCALL_FUNC( NtUserGetOemBitmapSize ); }
BOOL SYSCALL_API NtUserGetOwnerTransformedMonitorRect( HWND hwnd, HMONITOR monitor, ULONG flags, RECT * rect ) { SYSCALL_FUNC( NtUserGetOwnerTransformedMonitorRect ); }
BOOL SYSCALL_API NtUserGetPhysicalDeviceRect( HANDLE device, RECT * rect ) { SYSCALL_FUNC( NtUserGetPhysicalDeviceRect ); }
BOOL SYSCALL_API NtUserGetPointerDeviceInputSpace( HANDLE device, ULONG * space_id ) { SYSCALL_FUNC( NtUserGetPointerDeviceInputSpace ); }
BOOL SYSCALL_API NtUserGetPointerFrameTimes( UINT pointer_id, UINT count, ULONG64 * times ) { SYSCALL_FUNC( NtUserGetPointerFrameTimes ); }
UINT SYSCALL_API NtUserGetPointerIdForPromotion( void ) { SYSCALL_FUNC( NtUserGetPointerIdForPromotion ); }
BOOL SYSCALL_API NtUserGetPointerProprietaryId( HANDLE device, GUID * id ) { SYSCALL_FUNC( NtUserGetPointerProprietaryId ); }
BOOL SYSCALL_API NtUserGetPrecisionTouchPadConfiguration( void * config ) { SYSCALL_FUNC( NtUserGetPrecisionTouchPadConfiguration ); }
HANDLE SYSCALL_API NtUserGetProp2( HWND hwnd, ATOM atom ) { SYSCALL_FUNC( NtUserGetProp2 ); }
HANDLE SYSCALL_API NtUserGetQueueIocp( void ) { SYSCALL_FUNC( NtUserGetQueueIocp ); }
DWORD SYSCALL_API NtUserGetQueueStatusReadonly( UINT flags ) { SYSCALL_FUNC( NtUserGetQueueStatusReadonly ); }
BOOL SYSCALL_API NtUserGetRawPointerDeviceData( UINT pointer_id, UINT history_count, UINT prop_count, const void * props, LONG * values ) { SYSCALL_FUNC( NtUserGetRawPointerDeviceData ); }
BOOL SYSCALL_API NtUserGetResizeDCompositionSynchronizationObject( HWND hwnd, HANDLE * out_sync ) { SYSCALL_FUNC( NtUserGetResizeDCompositionSynchronizationObject ); }
ULONG SYSCALL_API NtUserGetSharedWindowData( HWND hwnd, ULONG index, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserGetSharedWindowData ); }
BOOL SYSCALL_API NtUserGetSuppressedWindowActions( void * actions ) { SYSCALL_FUNC( NtUserGetSuppressedWindowActions ); }
ULONG SYSCALL_API NtUserGetSysMenuOffset( HWND hwnd ) { SYSCALL_FUNC( NtUserGetSysMenuOffset ); }
BOOL SYSCALL_API NtUserGetSystemContentRects( ULONG * count, RECT * rects ) { SYSCALL_FUNC( NtUserGetSystemContentRects ); }
BOOL SYSCALL_API NtUserGetTouchValidationStatus( HWND hwnd ) { SYSCALL_FUNC( NtUserGetTouchValidationStatus ); }
BOOL SYSCALL_API NtUserGetUniformSpaceMapping( ULONG space_id, void * mapping ) { SYSCALL_FUNC( NtUserGetUniformSpaceMapping ); }
void * SYSCALL_API NtUserGetWOWClass( HINSTANCE inst, const UNICODE_STRING * name ) { SYSCALL_FUNC( NtUserGetWOWClass ); }
BOOL SYSCALL_API NtUserGetWinStationInfo( void * info ) { SYSCALL_FUNC( NtUserGetWinStationInfo ); }
BOOL SYSCALL_API NtUserGetWindowCompositionInfo( HWND hwnd, void * info ) { SYSCALL_FUNC( NtUserGetWindowCompositionInfo ); }
ULONG SYSCALL_API NtUserGetWindowGroupId( HWND hwnd ) { SYSCALL_FUNC( NtUserGetWindowGroupId ); }
NTSTATUS SYSCALL_API NtUserGetWindowTrackInfoAsync( void * info ) { SYSCALL_FUNC( NtUserGetWindowTrackInfoAsync ); }
BOOL SYSCALL_API NtUserHandleDelegatedInput( HWND hwnd, void * input ) { SYSCALL_FUNC( NtUserHandleDelegatedInput ); }
BOOL SYSCALL_API NtUserHandleSystemThreadCreationFailure( void ) { SYSCALL_FUNC( NtUserHandleSystemThreadCreationFailure ); }
NTSTATUS SYSCALL_API NtUserHardErrorControl( ULONG cmd, HANDLE thread, void * result ) { SYSCALL_FUNC( NtUserHardErrorControl ); }
BOOL SYSCALL_API NtUserHideCursorNoCapture( void ) { SYSCALL_FUNC( NtUserHideCursorNoCapture ); }
BOOL SYSCALL_API NtUserHidePointerContactVisualization( BOOL hide ) { SYSCALL_FUNC( NtUserHidePointerContactVisualization ); }
BOOL SYSCALL_API NtUserHwndQueryRedirectionInfo( HWND hwnd, ULONG type, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserHwndQueryRedirectionInfo ); }
BOOL SYSCALL_API NtUserHwndSetRedirectionInfo( HWND hwnd, ULONG type, const void * buf, ULONG size ) { SYSCALL_FUNC( NtUserHwndSetRedirectionInfo ); }
BOOL SYSCALL_API NtUserImpersonateDdeClientWindow( HWND client, HWND server ) { SYSCALL_FUNC( NtUserImpersonateDdeClientWindow ); }
BOOL SYSCALL_API NtUserInitAnsiOem( char * oem_to_ansi, char * ansi_to_oem ) { SYSCALL_FUNC( NtUserInitAnsiOem ); }
DWORD SYSCALL_API NtUserInitTask( DWORD arg1, DWORD arg2, const UNICODE_STRING * arg3, const UNICODE_STRING * arg4, DWORD arg5, DWORD arg6, DWORD arg7, DWORD arg8, DWORD arg9, DWORD arg10, DWORD arg11, DWORD arg12 ) { SYSCALL_FUNC( NtUserInitTask ); }
NTSTATUS SYSCALL_API NtUserInitThreadCoreMessagingIocp( HANDLE iocp ) { SYSCALL_FUNC( NtUserInitThreadCoreMessagingIocp ); }
NTSTATUS SYSCALL_API NtUserInitThreadCoreMessagingIocp2( HANDLE iocp, ULONG flags ) { SYSCALL_FUNC( NtUserInitThreadCoreMessagingIocp2 ); }
NTSTATUS SYSCALL_API NtUserInitialize( DWORD version, HANDLE power_event ) { SYSCALL_FUNC( NtUserInitialize ); }
HANDLE SYSCALL_API NtUserInitializeGenericHidInjection( const void * info, ULONG size ) { SYSCALL_FUNC( NtUserInitializeGenericHidInjection ); }
HANDLE SYSCALL_API NtUserInitializeInputDeviceInjection( ULONG max_count, ULONG mode, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7 ) { SYSCALL_FUNC( NtUserInitializeInputDeviceInjection ); }
HANDLE SYSCALL_API NtUserInitializePointerDeviceInjection( ULONG type, ULONG max_count, HANDLE monitor, ULONG flags, ULONG arg5 ) { SYSCALL_FUNC( NtUserInitializePointerDeviceInjection ); }
HANDLE SYSCALL_API NtUserInitializePointerDeviceInjectionEx( ULONG type, ULONG max_count, HANDLE monitor, ULONG flags, ULONG arg5, ULONG arg6 ) { SYSCALL_FUNC( NtUserInitializePointerDeviceInjectionEx ); }
BOOL SYSCALL_API NtUserInitializeUserModeMenus( void ) { SYSCALL_FUNC( NtUserInitializeUserModeMenus ); }
BOOL SYSCALL_API NtUserInjectDeviceInput( HANDLE device, const void * info, ULONG count ) { SYSCALL_FUNC( NtUserInjectDeviceInput ); }
BOOL SYSCALL_API NtUserInjectGenericHidInput( HANDLE device, const void * report, ULONG size ) { SYSCALL_FUNC( NtUserInjectGenericHidInput ); }
BOOL SYSCALL_API NtUserInjectGesture( HWND hwnd, ULONG id, ULONG flags, ULONG count, const void * info ) { SYSCALL_FUNC( NtUserInjectGesture ); }
BOOL SYSCALL_API NtUserInjectKeyboardInput( const void * inputs, UINT count ) { SYSCALL_FUNC( NtUserInjectKeyboardInput ); }
BOOL SYSCALL_API NtUserInjectMouseInput( const void * inputs, UINT count ) { SYSCALL_FUNC( NtUserInjectMouseInput ); }
BOOL SYSCALL_API NtUserInjectPointerInput( HANDLE device, const void * info, UINT count ) { SYSCALL_FUNC( NtUserInjectPointerInput ); }
BOOL SYSCALL_API NtUserInjectTouchInput( UINT count, const void * contacts ) { SYSCALL_FUNC( NtUserInjectTouchInput ); }
BOOL SYSCALL_API NtUserInjectTouchpadAction( const void * action, ULONG size ) { SYSCALL_FUNC( NtUserInjectTouchpadAction ); }
BOOL SYSCALL_API NtUserInteractiveControlQueryUsage( ULONG dev_id, ULONG page, ULONG usage, void * val, ULONG size ) { SYSCALL_FUNC( NtUserInteractiveControlQueryUsage ); }
BOOL SYSCALL_API NtUserInternalStartMoveSize( HWND hwnd, LONG x, LONG y, UINT flags ) { SYSCALL_FUNC( NtUserInternalStartMoveSize ); }
INT SYSCALL_API NtUserInternalToUnicode( UINT vkey, UINT scancode, const BYTE * state, WCHAR * buf, INT buf_len, UINT flags ) { SYSCALL_FUNC( NtUserInternalToUnicode ); }
BOOL SYSCALL_API NtUserIsInterceptWindow( HWND hwnd, BOOL * is_intercept ) { SYSCALL_FUNC( NtUserIsInterceptWindow ); }
BOOL SYSCALL_API NtUserIsQueueAttached( void ) { SYSCALL_FUNC( NtUserIsQueueAttached ); }
BOOL SYSCALL_API NtUserIsResizeLayoutSynchronizationEnabled( HWND hwnd ) { SYSCALL_FUNC( NtUserIsResizeLayoutSynchronizationEnabled ); }
BOOL SYSCALL_API NtUserIsWindowBroadcastingDpiToChildren( HWND hwnd ) { SYSCALL_FUNC( NtUserIsWindowBroadcastingDpiToChildren ); }
BOOL SYSCALL_API NtUserIsWindowGDIScaledDpiMessageEnabled( HWND hwnd ) { SYSCALL_FUNC( NtUserIsWindowGDIScaledDpiMessageEnabled ); }
BOOL SYSCALL_API NtUserLW_LoadFonts( BOOL remote ) { SYSCALL_FUNC( NtUserLW_LoadFonts ); }
BOOL SYSCALL_API NtUserLayoutCompleted( HWND hwnd ) { SYSCALL_FUNC( NtUserLayoutCompleted ); }
BOOL SYSCALL_API NtUserLinkDpiCursor( HCURSOR cursor, HCURSOR dpi_cursor, UINT dpi ) { SYSCALL_FUNC( NtUserLinkDpiCursor ); }
BOOL SYSCALL_API NtUserLoadCursorsAndIcons( void ) { SYSCALL_FUNC( NtUserLoadCursorsAndIcons ); }
HKL SYSCALL_API NtUserLoadKeyboardLayoutEx( HANDLE file, ULONG off_table, void * tables, HKL hkl, const UNICODE_STRING * pwsz_klid, ULONG klid, ULONG flags, ULONG arg8 ) { SYSCALL_FUNC( NtUserLoadKeyboardLayoutEx ); }
BOOL SYSCALL_API NtUserLoadUserApiHook( void ) { SYSCALL_FUNC( NtUserLoadUserApiHook ); }
BOOL SYSCALL_API NtUserLockCursor( BOOL lock ) { SYSCALL_FUNC( NtUserLockCursor ); }
BOOL SYSCALL_API NtUserLockSetForegroundWindow( UINT lock_code ) { SYSCALL_FUNC( NtUserLockSetForegroundWindow ); }
BOOL SYSCALL_API NtUserLockWorkStation( void ) { SYSCALL_FUNC( NtUserLockWorkStation ); }
BOOL SYSCALL_API NtUserLogicalToPhysicalDpiPointForWindow( HWND hwnd, POINT * pt ) { SYSCALL_FUNC( NtUserLogicalToPhysicalDpiPointForWindow ); }
BOOL SYSCALL_API NtUserLogicalToPhysicalPoint( HWND hwnd, POINT * pt ) { SYSCALL_FUNC( NtUserLogicalToPhysicalPoint ); }
BOOL SYSCALL_API NtUserMNDragLeave( void ) { SYSCALL_FUNC( NtUserMNDragLeave ); }
BOOL SYSCALL_API NtUserMNDragOver( const POINT * pt, void * drag_info ) { SYSCALL_FUNC( NtUserMNDragOver ); }
BOOL SYSCALL_API NtUserMagControl( ULONG cmd, void * data ) { SYSCALL_FUNC( NtUserMagControl ); }
BOOL SYSCALL_API NtUserMagGetContextInformation( HWND hwnd, ULONG type, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserMagGetContextInformation ); }
BOOL SYSCALL_API NtUserMagSetContextInformation( HWND hwnd, ULONG type, const void * buf, ULONG size ) { SYSCALL_FUNC( NtUserMagSetContextInformation ); }
void * SYSCALL_API NtUserMapDesktopObject( HANDLE handle ) { SYSCALL_FUNC( NtUserMapDesktopObject ); }
BOOL SYSCALL_API NtUserMapPointsByVisualIdentifier( HWND hwnd, ULONG visual_id, ULONG flags, ULONG count, POINT * pts ) { SYSCALL_FUNC( NtUserMapPointsByVisualIdentifier ); }
BOOL SYSCALL_API NtUserMarkWindowForRawMouse( HWND hwnd ) { SYSCALL_FUNC( NtUserMarkWindowForRawMouse ); }
NTSTATUS SYSCALL_API NtUserMinInitialize( void * params ) { SYSCALL_FUNC( NtUserMinInitialize ); }
BOOL SYSCALL_API NtUserMinMaximize( HWND hwnd, UINT cmd, BOOL keep_hidden ) { SYSCALL_FUNC( NtUserMinMaximize ); }
BOOL SYSCALL_API NtUserModifyWindowTouchCapability( HWND hwnd, ULONG flags, BOOL enable ) { SYSCALL_FUNC( NtUserModifyWindowTouchCapability ); }
BOOL SYSCALL_API NtUserNavigateFocus( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserNavigateFocus ); }
BOOL SYSCALL_API NtUserNlsKbdSendIMENotification( ULONG arg1, ULONG arg2 ) { SYSCALL_FUNC( NtUserNlsKbdSendIMENotification ); }
BOOL SYSCALL_API NtUserNotifyOverlayWindow( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserNotifyOverlayWindow ); }
NTSTATUS SYSCALL_API NtUserNotifyProcessCreate( DWORD pid, DWORD parent_tid, ULONG_PTR data, ULONG flags ) { SYSCALL_FUNC( NtUserNotifyProcessCreate ); }
BOOL SYSCALL_API NtUserPaintDesktop( HDC hdc ) { SYSCALL_FUNC( NtUserPaintDesktop ); }
BOOL SYSCALL_API NtUserPaintMenuBar( HWND hwnd, HDC hdc, INT left, INT width, INT top, BOOL active ) { SYSCALL_FUNC( NtUserPaintMenuBar ); }
BOOL SYSCALL_API NtUserPaintMonitor( HMONITOR monitor, HDC hdc, const RECT * clip ) { SYSCALL_FUNC( NtUserPaintMonitor ); }
BOOL SYSCALL_API NtUserPhysicalToLogicalDpiPointForWindow( HWND hwnd, POINT * pt ) { SYSCALL_FUNC( NtUserPhysicalToLogicalDpiPointForWindow ); }
BOOL SYSCALL_API NtUserPhysicalToLogicalPoint( HWND hwnd, POINT * pt ) { SYSCALL_FUNC( NtUserPhysicalToLogicalPoint ); }
BOOL SYSCALL_API NtUserPlayEventSound( const UNICODE_STRING * sound ) { SYSCALL_FUNC( NtUserPlayEventSound ); }
BOOL SYSCALL_API NtUserPostKeyboardInputMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam ) { SYSCALL_FUNC( NtUserPostKeyboardInputMessage ); }
NTSTATUS SYSCALL_API NtUserPrepareForLogoff( void ) { SYSCALL_FUNC( NtUserPrepareForLogoff ); }
NTSTATUS SYSCALL_API NtUserProcessConnect( HANDLE process, void * info, ULONG size ) { SYSCALL_FUNC( NtUserProcessConnect ); }
BOOL SYSCALL_API NtUserProcessInkFeedbackCommand( HWND hwnd, ULONG cmd, const void * data ) { SYSCALL_FUNC( NtUserProcessInkFeedbackCommand ); }
BOOL SYSCALL_API NtUserPromoteMouseInPointer( BOOL promote ) { SYSCALL_FUNC( NtUserPromoteMouseInPointer ); }
BOOL SYSCALL_API NtUserPromotePointer( UINT pointer_id, DWORD msg ) { SYSCALL_FUNC( NtUserPromotePointer ); }
NTSTATUS SYSCALL_API NtUserQueryActivationObject( HANDLE obj, void * info ) { SYSCALL_FUNC( NtUserQueryActivationObject ); }
HWND SYSCALL_API NtUserQueryBSDRWindow( void ) { SYSCALL_FUNC( NtUserQueryBSDRWindow ); }
NTSTATUS SYSCALL_API NtUserQueryInformationThread( HANDLE thread, ULONG info_class, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserQueryInformationThread ); }
BOOL SYSCALL_API NtUserQuerySendMessage( MSG * msg ) { SYSCALL_FUNC( NtUserQuerySendMessage ); }
BOOL SYSCALL_API NtUserRaiseLowerShellWindow( HWND hwnd, BOOL raise ) { SYSCALL_FUNC( NtUserRaiseLowerShellWindow ); }
BOOL SYSCALL_API NtUserRealInternalGetMessage( MSG * msg, HWND hwnd, UINT first, UINT last, UINT flags, BOOL ansi ) { SYSCALL_FUNC( NtUserRealInternalGetMessage ); }
DWORD SYSCALL_API NtUserRealWaitMessageEx( DWORD flags, UINT timeout ) { SYSCALL_FUNC( NtUserRealWaitMessageEx ); }
BOOL SYSCALL_API NtUserReassociateQueueEventCompletionPacket( void ) { SYSCALL_FUNC( NtUserReassociateQueueEventCompletionPacket ); }
BOOL SYSCALL_API NtUserRedrawFrame( HWND hwnd ) { SYSCALL_FUNC( NtUserRedrawFrame ); }
BOOL SYSCALL_API NtUserRedrawFrameAndHook( HWND hwnd ) { SYSCALL_FUNC( NtUserRedrawFrameAndHook ); }
BOOL SYSCALL_API NtUserRedrawTitle( HWND hwnd, UINT flags ) { SYSCALL_FUNC( NtUserRedrawTitle ); }
BOOL SYSCALL_API NtUserRegisterBSDRWindow( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserRegisterBSDRWindow ); }
BOOL SYSCALL_API NtUserRegisterCloakedNotification( HWND hwnd, BOOL register_notif ) { SYSCALL_FUNC( NtUserRegisterCloakedNotification ); }
NTSTATUS SYSCALL_API NtUserRegisterCoreMessagingEndPoint( HANDLE endpoint, ULONG flags ) { SYSCALL_FUNC( NtUserRegisterCoreMessagingEndPoint ); }
BOOL SYSCALL_API NtUserRegisterDManipHook( void ) { SYSCALL_FUNC( NtUserRegisterDManipHook ); }
BOOL SYSCALL_API NtUserRegisterEdgy( HWND hwnd, ULONG flags, BOOL enable ) { SYSCALL_FUNC( NtUserRegisterEdgy ); }
BOOL SYSCALL_API NtUserRegisterErrorReportingDialog( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserRegisterErrorReportingDialog ); }
BOOL SYSCALL_API NtUserRegisterForCustomDockTargets( HWND hwnd ) { SYSCALL_FUNC( NtUserRegisterForCustomDockTargets ); }
BOOL SYSCALL_API NtUserRegisterForTooltipDismissNotification( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserRegisterForTooltipDismissNotification ); }
BOOL SYSCALL_API NtUserRegisterGhostWindow( HWND hwnd, HWND ghost ) { SYSCALL_FUNC( NtUserRegisterGhostWindow ); }
BOOL SYSCALL_API NtUserRegisterLPK( ULONG flags ) { SYSCALL_FUNC( NtUserRegisterLPK ); }
BOOL SYSCALL_API NtUserRegisterLogonProcess( DWORD pid, BOOL register_proc ) { SYSCALL_FUNC( NtUserRegisterLogonProcess ); }
BOOL SYSCALL_API NtUserRegisterManipulationThread( HANDLE thread ) { SYSCALL_FUNC( NtUserRegisterManipulationThread ); }
BOOL SYSCALL_API NtUserRegisterPointerDeviceNotifications( HWND hwnd, BOOL notify_range ) { SYSCALL_FUNC( NtUserRegisterPointerDeviceNotifications ); }
BOOL SYSCALL_API NtUserRegisterPointerInputTarget( HWND hwnd, DWORD pointer_type, ULONG flags, BOOL register_target ) { SYSCALL_FUNC( NtUserRegisterPointerInputTarget ); }
BOOL SYSCALL_API NtUserRegisterPrecisionTouchpadWindow( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserRegisterPrecisionTouchpadWindow ); }
BOOL SYSCALL_API NtUserRegisterServicesProcess( DWORD pid ) { SYSCALL_FUNC( NtUserRegisterServicesProcess ); }
NTSTATUS SYSCALL_API NtUserRegisterSessionPort( HANDLE port ) { SYSCALL_FUNC( NtUserRegisterSessionPort ); }
BOOL SYSCALL_API NtUserRegisterShellHookWindow( HWND hwnd ) { SYSCALL_FUNC( NtUserRegisterShellHookWindow ); }
BOOL SYSCALL_API NtUserRegisterShellPTPListener( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserRegisterShellPTPListener ); }
BOOL SYSCALL_API NtUserRegisterSiblingFrostWindow( HWND hwnd, HWND sibling ) { SYSCALL_FUNC( NtUserRegisterSiblingFrostWindow ); }
BOOL SYSCALL_API NtUserRegisterSystemThread( DWORD flags ) { SYSCALL_FUNC( NtUserRegisterSystemThread ); }
BOOL SYSCALL_API NtUserRegisterTasklist( HWND hwnd ) { SYSCALL_FUNC( NtUserRegisterTasklist ); }
BOOL SYSCALL_API NtUserRegisterTouchHitTestingWindow( HWND hwnd, ULONG value ) { SYSCALL_FUNC( NtUserRegisterTouchHitTestingWindow ); }
BOOL SYSCALL_API NtUserRegisterTouchpadCapableWindow( HWND hwnd, BOOL capable ) { SYSCALL_FUNC( NtUserRegisterTouchpadCapableWindow ); }
BOOL SYSCALL_API NtUserRegisterUserApiHook( const UNICODE_STRING * dll_name, const UNICODE_STRING * func_name, ULONG flags, void * arg4 ) { SYSCALL_FUNC( NtUserRegisterUserApiHook ); }
BOOL SYSCALL_API NtUserRegisterUserHungAppHandlers( void * handler, HANDLE event ) { SYSCALL_FUNC( NtUserRegisterUserHungAppHandlers ); }
BOOL SYSCALL_API NtUserRegisterWindowArrangementCallout( HWND hwnd, BOOL register_callout ) { SYSCALL_FUNC( NtUserRegisterWindowArrangementCallout ); }
BOOL SYSCALL_API NtUserReleaseDwmHitTestWaiters( void ) { SYSCALL_FUNC( NtUserReleaseDwmHitTestWaiters ); }
NTSTATUS SYSCALL_API NtUserRemoteConnect( void * info, ULONG size, void * out_info ) { SYSCALL_FUNC( NtUserRemoteConnect ); }
ULONG SYSCALL_API NtUserRemoteConnectState( void ) { SYSCALL_FUNC( NtUserRemoteConnectState ); }
NTSTATUS SYSCALL_API NtUserRemoteConsoleShadowStop( void ) { SYSCALL_FUNC( NtUserRemoteConsoleShadowStop ); }
NTSTATUS SYSCALL_API NtUserRemoteDisconnect( void ) { SYSCALL_FUNC( NtUserRemoteDisconnect ); }
NTSTATUS SYSCALL_API NtUserRemoteNotify( void * info ) { SYSCALL_FUNC( NtUserRemoteNotify ); }
NTSTATUS SYSCALL_API NtUserRemotePassthruDisable( void ) { SYSCALL_FUNC( NtUserRemotePassthruDisable ); }
NTSTATUS SYSCALL_API NtUserRemotePassthruEnable( void ) { SYSCALL_FUNC( NtUserRemotePassthruEnable ); }
NTSTATUS SYSCALL_API NtUserRemoteReconnect( void * info ) { SYSCALL_FUNC( NtUserRemoteReconnect ); }
NTSTATUS SYSCALL_API NtUserRemoteRedrawRectangle( INT left, INT top, INT right, INT bottom ) { SYSCALL_FUNC( NtUserRemoteRedrawRectangle ); }
NTSTATUS SYSCALL_API NtUserRemoteRedrawScreen( void ) { SYSCALL_FUNC( NtUserRemoteRedrawScreen ); }
NTSTATUS SYSCALL_API NtUserRemoteShadowCleanup( void * info, ULONG size ) { SYSCALL_FUNC( NtUserRemoteShadowCleanup ); }
NTSTATUS SYSCALL_API NtUserRemoteShadowSetup( void ) { SYSCALL_FUNC( NtUserRemoteShadowSetup ); }
NTSTATUS SYSCALL_API NtUserRemoteShadowStart( void * info, ULONG size ) { SYSCALL_FUNC( NtUserRemoteShadowStart ); }
NTSTATUS SYSCALL_API NtUserRemoteShadowStop( void ) { SYSCALL_FUNC( NtUserRemoteShadowStop ); }
NTSTATUS SYSCALL_API NtUserRemoteStopScreenUpdates( void ) { SYSCALL_FUNC( NtUserRemoteStopScreenUpdates ); }
NTSTATUS SYSCALL_API NtUserRemoteThinwireStats( void * stats ) { SYSCALL_FUNC( NtUserRemoteThinwireStats ); }
BOOL SYSCALL_API NtUserRemoveInjectionDevice( HANDLE device ) { SYSCALL_FUNC( NtUserRemoveInjectionDevice ); }
BOOL SYSCALL_API NtUserRemoveQueueCompletion( void ) { SYSCALL_FUNC( NtUserRemoveQueueCompletion ); }
BOOL SYSCALL_API NtUserRemoveVisualIdentifier( HWND hwnd ) { SYSCALL_FUNC( NtUserRemoveVisualIdentifier ); }
BOOL SYSCALL_API NtUserReportInertia( ULONG arg1, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, void * arg6 ) { SYSCALL_FUNC( NtUserReportInertia ); }
BOOL SYSCALL_API NtUserRequestLowLatencyProfile( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserRequestLowLatencyProfile ); }
BOOL SYSCALL_API NtUserRequestMoveSizeOperation( HWND hwnd, ULONG op ) { SYSCALL_FUNC( NtUserRequestMoveSizeOperation ); }
BOOL SYSCALL_API NtUserResetDblClk( void ) { SYSCALL_FUNC( NtUserResetDblClk ); }
HDESK SYSCALL_API NtUserResolveDesktopForWOW( UNICODE_STRING * desktop_name ) { SYSCALL_FUNC( NtUserResolveDesktopForWOW ); }
BOOL SYSCALL_API NtUserRestoreWindowDpiChanges( HWND hwnd ) { SYSCALL_FUNC( NtUserRestoreWindowDpiChanges ); }
BOOL SYSCALL_API NtUserSBGetParms( HWND hwnd, INT bar, void * sb_info, SCROLLINFO * info ) { SYSCALL_FUNC( NtUserSBGetParms ); }
INT SYSCALL_API NtUserScaleSystemMetricForDPIWithoutCache( INT index, UINT dpi ) { SYSCALL_FUNC( NtUserScaleSystemMetricForDPIWithoutCache ); }
BOOL SYSCALL_API NtUserSendEventMessage( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam ) { SYSCALL_FUNC( NtUserSendEventMessage ); }
BOOL SYSCALL_API NtUserSendInteractiveControlHapticsReport( ULONG dev_id, ULONG size, const void * report ) { SYSCALL_FUNC( NtUserSendInteractiveControlHapticsReport ); }
BOOL SYSCALL_API NtUserSetActivationFilter( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserSetActivationFilter ); }
BOOL SYSCALL_API NtUserSetActiveProcessForMonitor( HWND hwnd, HMONITOR monitor ) { SYSCALL_FUNC( NtUserSetActiveProcessForMonitor ); }
BOOL SYSCALL_API NtUserSetAdditionalPowerThrottlingProcess( HANDLE process, ULONG mask, ULONG state ) { SYSCALL_FUNC( NtUserSetAdditionalPowerThrottlingProcess ); }
BOOL SYSCALL_API NtUserSetAppImeLevel( HWND hwnd, DWORD level ) { SYSCALL_FUNC( NtUserSetAppImeLevel ); }
BOOL SYSCALL_API NtUserSetAutoRotation( BOOL enable ) { SYSCALL_FUNC( NtUserSetAutoRotation ); }
BOOL SYSCALL_API NtUserSetBridgeWindowChild( HWND bridge, HWND child ) { SYSCALL_FUNC( NtUserSetBridgeWindowChild ); }
BOOL SYSCALL_API NtUserSetBrokeredForeground( HWND hwnd ) { SYSCALL_FUNC( NtUserSetBrokeredForeground ); }
BOOL SYSCALL_API NtUserSetCalibrationData( HANDLE device, ULONG count, const void * data, ULONG flags ) { SYSCALL_FUNC( NtUserSetCalibrationData ); }
BOOL SYSCALL_API NtUserSetCancelRotationDelayHintWindow( HWND hwnd ) { SYSCALL_FUNC( NtUserSetCancelRotationDelayHintWindow ); }
BOOL SYSCALL_API NtUserSetChildWindowNoActivate( HWND hwnd ) { SYSCALL_FUNC( NtUserSetChildWindowNoActivate ); }
BOOL SYSCALL_API NtUserSetCoreWindow( HWND hwnd, BOOL is_core ) { SYSCALL_FUNC( NtUserSetCoreWindow ); }
BOOL SYSCALL_API NtUserSetCoreWindowPartner( HWND hwnd, HWND partner, ULONG flags ) { SYSCALL_FUNC( NtUserSetCoreWindowPartner ); }
BOOL SYSCALL_API NtUserSetCoveredWindowStates( const void * states, ULONG count, ULONG flags ) { SYSCALL_FUNC( NtUserSetCoveredWindowStates ); }
BOOL SYSCALL_API NtUserSetCursorContents( HCURSOR cursor, const ICONINFO * info ) { SYSCALL_FUNC( NtUserSetCursorContents ); }
BOOL SYSCALL_API NtUserSetCursorIconDataEx( HCURSOR cursor, UNICODE_STRING * module, UNICODE_STRING * res_name, struct cursoricon_desc * desc, ULONG flags ) { SYSCALL_FUNC( NtUserSetCursorIconDataEx ); }
BOOL SYSCALL_API NtUserSetDesktopColorTransform( const void * transform ) { SYSCALL_FUNC( NtUserSetDesktopColorTransform ); }
BOOL SYSCALL_API NtUserSetDesktopVisualInputSink( HANDLE sink, ULONG flags ) { SYSCALL_FUNC( NtUserSetDesktopVisualInputSink ); }
BOOL SYSCALL_API NtUserSetDialogControlDpiChangeBehavior( HWND hwnd, ULONG mask, ULONG values ) { SYSCALL_FUNC( NtUserSetDialogControlDpiChangeBehavior ); }
BOOL SYSCALL_API NtUserSetDialogPointer( HWND hwnd, void * ptr ) { SYSCALL_FUNC( NtUserSetDialogPointer ); }
BOOL SYSCALL_API NtUserSetDialogSystemMenu( HWND hwnd ) { SYSCALL_FUNC( NtUserSetDialogSystemMenu ); }
BOOL SYSCALL_API NtUserSetDisplayAutoRotationPreferences( DWORD prefs ) { SYSCALL_FUNC( NtUserSetDisplayAutoRotationPreferences ); }
BOOL SYSCALL_API NtUserSetDisplayMapping( HANDLE device, HMONITOR monitor ) { SYSCALL_FUNC( NtUserSetDisplayMapping ); }
BOOL SYSCALL_API NtUserSetDoubleClickTime( UINT interval ) { SYSCALL_FUNC( NtUserSetDoubleClickTime ); }
BOOL SYSCALL_API NtUserSetDpiForWindow( HWND hwnd, UINT dpi ) { SYSCALL_FUNC( NtUserSetDpiForWindow ); }
BOOL SYSCALL_API NtUserSetFallbackForeground( HWND hwnd, BOOL enable ) { SYSCALL_FUNC( NtUserSetFallbackForeground ); }
BOOL SYSCALL_API NtUserSetFeatureReportResponse( HANDLE device, ULONG report_id, ULONG response ) { SYSCALL_FUNC( NtUserSetFeatureReportResponse ); }
NTSTATUS SYSCALL_API NtUserSetForegroundRedirectionForActivationObject( HANDLE obj, DWORD pid ) { SYSCALL_FUNC( NtUserSetForegroundRedirectionForActivationObject ); }
BOOL SYSCALL_API NtUserSetForegroundWindowForApplication( HWND hwnd ) { SYSCALL_FUNC( NtUserSetForegroundWindowForApplication ); }
BOOL SYSCALL_API NtUserSetFullscreenMagnifierOffsetsDWMUpdated( ULONG arg1, ULONG arg2, ULONG arg3 ) { SYSCALL_FUNC( NtUserSetFullscreenMagnifierOffsetsDWMUpdated ); }
BOOL SYSCALL_API NtUserSetGUISystemInformation( ULONG info_class, const void * buf, ULONG size ) { SYSCALL_FUNC( NtUserSetGUISystemInformation ); }
BOOL SYSCALL_API NtUserSetGestureConfig( HWND hwnd, DWORD reserved, UINT count, const void * config, UINT size ) { SYSCALL_FUNC( NtUserSetGestureConfig ); }
BOOL SYSCALL_API NtUserSetImeHotKey( DWORD id, UINT modifiers, UINT vkey, HKL hkl, DWORD action ) { SYSCALL_FUNC( NtUserSetImeHotKey ); }
BOOL SYSCALL_API NtUserSetImeInfoEx( const void * info ) { SYSCALL_FUNC( NtUserSetImeInfoEx ); }
BOOL SYSCALL_API NtUserSetImeOwnerWindow( HWND ime_hwnd, HWND owner_hwnd ) { SYSCALL_FUNC( NtUserSetImeOwnerWindow ); }
NTSTATUS SYSCALL_API NtUserSetInformationThread( HANDLE thread, ULONG info_class, const void * buf, ULONG size ) { SYSCALL_FUNC( NtUserSetInformationThread ); }
BOOL SYSCALL_API NtUserSetInputServiceState( ULONG service, BOOL enable ) { SYSCALL_FUNC( NtUserSetInputServiceState ); }
BOOL SYSCALL_API NtUserSetInteractiveControlFocus( ULONG dev_id, ULONG arg2, HWND hwnd ) { SYSCALL_FUNC( NtUserSetInteractiveControlFocus ); }
BOOL SYSCALL_API NtUserSetInteractiveCtrlRotationAngle( ULONG dev_id, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5 ) { SYSCALL_FUNC( NtUserSetInteractiveCtrlRotationAngle ); }
NTSTATUS SYSCALL_API NtUserSetJobUILimits( HANDLE job, ULONG limits ) { SYSCALL_FUNC( NtUserSetJobUILimits ); }
BOOL SYSCALL_API NtUserSetMagnificationDesktopMagnifierOffsetsDWMUpdated( const void * offsets ) { SYSCALL_FUNC( NtUserSetMagnificationDesktopMagnifierOffsetsDWMUpdated ); }
BOOL SYSCALL_API NtUserSetManipulationInputTarget( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6 ) { SYSCALL_FUNC( NtUserSetManipulationInputTarget ); }
BOOL SYSCALL_API NtUserSetMaxTouchpadSensitivity( BOOL enable ) { SYSCALL_FUNC( NtUserSetMaxTouchpadSensitivity ); }
BOOL SYSCALL_API NtUserSetMenuFlagRtoL( HMENU menu ) { SYSCALL_FUNC( NtUserSetMenuFlagRtoL ); }
BOOL SYSCALL_API NtUserSetModernAppWindow( HWND hwnd, HWND modern_hwnd ) { SYSCALL_FUNC( NtUserSetModernAppWindow ); }
BOOL SYSCALL_API NtUserSetMonitorWorkArea( HMONITOR monitor, const RECT * rect ) { SYSCALL_FUNC( NtUserSetMonitorWorkArea ); }
BOOL SYSCALL_API NtUserSetMouseInputRateLimitingTimer( ULONG interval ) { SYSCALL_FUNC( NtUserSetMouseInputRateLimitingTimer ); }
BOOL SYSCALL_API NtUserSetMsgBox( HWND hwnd ) { SYSCALL_FUNC( NtUserSetMsgBox ); }
BOOL SYSCALL_API NtUserSetPrecisionTouchPadConfiguration( const void * config ) { SYSCALL_FUNC( NtUserSetPrecisionTouchPadConfiguration ); }
BOOL SYSCALL_API NtUserSetProcessInteractionFlags( DWORD pid, ULONG mask, ULONG flags ) { SYSCALL_FUNC( NtUserSetProcessInteractionFlags ); }
BOOL SYSCALL_API NtUserSetProcessLaunchForegroundPolicy( DWORD pid, ULONG policy ) { SYSCALL_FUNC( NtUserSetProcessLaunchForegroundPolicy ); }
BOOL SYSCALL_API NtUserSetProcessMousewheelRoutingMode( DWORD mode ) { SYSCALL_FUNC( NtUserSetProcessMousewheelRoutingMode ); }
BOOL SYSCALL_API NtUserSetProcessRestrictionExemption( BOOL exempt ) { SYSCALL_FUNC( NtUserSetProcessRestrictionExemption ); }
BOOL SYSCALL_API NtUserSetProcessUIAccessZorder( void ) { SYSCALL_FUNC( NtUserSetProcessUIAccessZorder ); }
BOOL SYSCALL_API NtUserSetProp2( HWND hwnd, ATOM atom, HANDLE data ) { SYSCALL_FUNC( NtUserSetProp2 ); }
BOOL SYSCALL_API NtUserSetSensorPresence( BOOL present ) { SYSCALL_FUNC( NtUserSetSensorPresence ); }
BOOL SYSCALL_API NtUserSetSharedWindowData( HWND hwnd, ULONG index, const void * data ) { SYSCALL_FUNC( NtUserSetSharedWindowData ); }
BOOL SYSCALL_API NtUserSetShellChangeNotifyHWND( HWND hwnd ) { SYSCALL_FUNC( NtUserSetShellChangeNotifyHWND ); }
BOOL SYSCALL_API NtUserSetShellSpecialWindow( HWND hwnd, ULONG type ) { SYSCALL_FUNC( NtUserSetShellSpecialWindow ); }
BOOL SYSCALL_API NtUserSetSysMenu( HWND hwnd ) { SYSCALL_FUNC( NtUserSetSysMenu ); }
BOOL SYSCALL_API NtUserSetSystemContentRects( ULONG count, const RECT * rects ) { SYSCALL_FUNC( NtUserSetSystemContentRects ); }
BOOL SYSCALL_API NtUserSetSystemCursor( HCURSOR cursor, DWORD id ) { SYSCALL_FUNC( NtUserSetSystemCursor ); }
BOOL SYSCALL_API NtUserSetTSFEventState( ULONG state ) { SYSCALL_FUNC( NtUserSetTSFEventState ); }
BOOL SYSCALL_API NtUserSetTargetForResourceBrokering( HWND hwnd, DWORD pid ) { SYSCALL_FUNC( NtUserSetTargetForResourceBrokering ); }
BOOL SYSCALL_API NtUserSetThreadLayoutHandles( HKL hkl, HANDLE layout ) { SYSCALL_FUNC( NtUserSetThreadLayoutHandles ); }
BOOL SYSCALL_API NtUserSetThreadQueueMergeSetting( DWORD tid, ULONG flags ) { SYSCALL_FUNC( NtUserSetThreadQueueMergeSetting ); }
DWORD SYSCALL_API NtUserSetThreadState( DWORD state, DWORD mask ) { SYSCALL_FUNC( NtUserSetThreadState ); }
NTSTATUS SYSCALL_API NtUserSetUserObjectCapability( HANDLE obj, ULONG cap, const void * data, ULONG size ) { SYSCALL_FUNC( NtUserSetUserObjectCapability ); }
BOOL SYSCALL_API NtUserSetVisible( HWND hwnd, BOOL visible ) { SYSCALL_FUNC( NtUserSetVisible ); }
BOOL SYSCALL_API NtUserSetWaitForQueueAttach( BOOL wait ) { SYSCALL_FUNC( NtUserSetWaitForQueueAttach ); }
BOOL SYSCALL_API NtUserSetWatermarkStrings( const void * strings ) { SYSCALL_FUNC( NtUserSetWatermarkStrings ); }
BOOL SYSCALL_API NtUserSetWindowArrangement( HWND hwnd, ULONG flags, const RECT * rect, ULONG arg4 ) { SYSCALL_FUNC( NtUserSetWindowArrangement ); }
BOOL SYSCALL_API NtUserSetWindowCompositionTransition( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6, void * arg7 ) { SYSCALL_FUNC( NtUserSetWindowCompositionTransition ); }
BOOL SYSCALL_API NtUserSetWindowDisplayAffinity( HWND hwnd, DWORD affinity ) { SYSCALL_FUNC( NtUserSetWindowDisplayAffinity ); }
BOOL SYSCALL_API NtUserSetWindowGroup( HWND hwnd, ULONG group_id ) { SYSCALL_FUNC( NtUserSetWindowGroup ); }
NTSTATUS SYSCALL_API NtUserSetWindowMessageCapability( HWND hwnd, ULONG cap, const void * data, ULONG size ) { SYSCALL_FUNC( NtUserSetWindowMessageCapability ); }
BOOL SYSCALL_API NtUserSetWindowShowState( HWND hwnd, ULONG state, ULONG flags, ULONG arg4 ) { SYSCALL_FUNC( NtUserSetWindowShowState ); }
BOOL SYSCALL_API NtUserSetWindowState( HWND hwnd, ULONG state ) { SYSCALL_FUNC( NtUserSetWindowState ); }
BOOL SYSCALL_API NtUserSetWindowStationUser( HWINSTA winsta, const LUID * luid, const void * sid, ULONG sid_len ) { SYSCALL_FUNC( NtUserSetWindowStationUser ); }
HHOOK SYSCALL_API NtUserSetWindowsHookAW( INT id, HOOKPROC proc, BOOL ansi ) { SYSCALL_FUNC( NtUserSetWindowsHookAW ); }
BOOL SYSCALL_API NtUserShellForegroundBoostProcess( HANDLE process, ULONG flags ) { SYSCALL_FUNC( NtUserShellForegroundBoostProcess ); }
BOOL SYSCALL_API NtUserShellHandwritingDelegateInput( HWND hwnd, ULONG arg2, void * arg3 ) { SYSCALL_FUNC( NtUserShellHandwritingDelegateInput ); }
BOOL SYSCALL_API NtUserShellHandwritingHandleDelegatedInput( HWND hwnd, void * arg2 ) { SYSCALL_FUNC( NtUserShellHandwritingHandleDelegatedInput ); }
BOOL SYSCALL_API NtUserShellHandwritingUndelegateInput( HWND hwnd, ULONG arg2 ) { SYSCALL_FUNC( NtUserShellHandwritingUndelegateInput ); }
BOOL SYSCALL_API NtUserShellMigrateWindow( HWND hwnd, HMONITOR monitor, ULONG flags ) { SYSCALL_FUNC( NtUserShellMigrateWindow ); }
BOOL SYSCALL_API NtUserShellRegisterHotKey( HWND hwnd, INT id, UINT modifiers, UINT vkey, ULONG flags ) { SYSCALL_FUNC( NtUserShellRegisterHotKey ); }
BOOL SYSCALL_API NtUserShellSetWindowPos( HWND hwnd, HWND after, INT x, INT y, INT cx, INT cy ) { SYSCALL_FUNC( NtUserShellSetWindowPos ); }
BOOL SYSCALL_API NtUserShowStartGlass( ULONG flags ) { SYSCALL_FUNC( NtUserShowStartGlass ); }
BOOL SYSCALL_API NtUserShutdownBlockReasonCreate( HWND hwnd, const WCHAR * reason, DWORD len ) { SYSCALL_FUNC( NtUserShutdownBlockReasonCreate ); }
BOOL SYSCALL_API NtUserShutdownReasonDestroy( HWND hwnd ) { SYSCALL_FUNC( NtUserShutdownReasonDestroy ); }
BOOL SYSCALL_API NtUserSignalRedirectionStartComplete( void ) { SYSCALL_FUNC( NtUserSignalRedirectionStartComplete ); }
BOOL SYSCALL_API NtUserSlicerControl( HWND hwnd, ULONG cmd, void * buf, ULONG size ) { SYSCALL_FUNC( NtUserSlicerControl ); }
BOOL SYSCALL_API NtUserStopAndEndInertia( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserStopAndEndInertia ); }
BOOL SYSCALL_API NtUserSuppressWindowActions( HWND hwnd, ULONG actions ) { SYSCALL_FUNC( NtUserSuppressWindowActions ); }
BOOL SYSCALL_API NtUserSwapMouseButton( BOOL swap ) { SYSCALL_FUNC( NtUserSwapMouseButton ); }
BOOL SYSCALL_API NtUserSwitchToThisWindow( HWND hwnd, BOOL alt_tab ) { SYSCALL_FUNC( NtUserSwitchToThisWindow ); }
NTSTATUS SYSCALL_API NtUserTestForInteractiveUser( const LUID * luid ) { SYSCALL_FUNC( NtUserTestForInteractiveUser ); }
BOOL SYSCALL_API NtUserThreadMessageQueueAttached( DWORD tid ) { SYSCALL_FUNC( NtUserThreadMessageQueueAttached ); }
BOOL SYSCALL_API NtUserTraceLoggingSendMixedModeTelemetry( void ) { SYSCALL_FUNC( NtUserTraceLoggingSendMixedModeTelemetry ); }
BOOL SYSCALL_API NtUserTransformPoint( POINT * pt, const void * src_ctx, const void * dst_ctx, const void * extra ) { SYSCALL_FUNC( NtUserTransformPoint ); }
BOOL SYSCALL_API NtUserTransformRect( RECT * rect, const void * src_ctx, const void * dst_ctx, const void * extra ) { SYSCALL_FUNC( NtUserTransformRect ); }
BOOL SYSCALL_API NtUserUndelegateInput( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserUndelegateInput ); }
BOOL SYSCALL_API NtUserUnloadKeyboardLayout( HKL hkl ) { SYSCALL_FUNC( NtUserUnloadKeyboardLayout ); }
NTSTATUS SYSCALL_API NtUserUnregisterSessionPort( void ) { SYSCALL_FUNC( NtUserUnregisterSessionPort ); }
BOOL SYSCALL_API NtUserUnregisterUserApiHook( void ) { SYSCALL_FUNC( NtUserUnregisterUserApiHook ); }
BOOL SYSCALL_API NtUserUpdateClientRect( HWND hwnd ) { SYSCALL_FUNC( NtUserUpdateClientRect ); }
BOOL SYSCALL_API NtUserUpdateDefaultDesktopThumbnail( HWND hwnd, const RECT * dst, const RECT * src, ULONG flags, ULONG arg5 ) { SYSCALL_FUNC( NtUserUpdateDefaultDesktopThumbnail ); }
BOOL SYSCALL_API NtUserUpdateInstance( HANDLE inst, ULONG * mon_flags, DWORD cmd ) { SYSCALL_FUNC( NtUserUpdateInstance ); }
BOOL SYSCALL_API NtUserUpdatePerUserImmEnabling( void ) { SYSCALL_FUNC( NtUserUpdatePerUserImmEnabling ); }
BOOL SYSCALL_API NtUserUpdatePerUserSystemParameters( DWORD flags ) { SYSCALL_FUNC( NtUserUpdatePerUserSystemParameters ); }
BOOL SYSCALL_API NtUserUpdateWindowInputSinkHints( HWND hwnd, ULONG hints ) { SYSCALL_FUNC( NtUserUpdateWindowInputSinkHints ); }
BOOL SYSCALL_API NtUserUpdateWindowTrackingInfo( HWND hwnd, const void * info, ULONG flags ) { SYSCALL_FUNC( NtUserUpdateWindowTrackingInfo ); }
BOOL SYSCALL_API NtUserUpdateWindows( HWND hwnd, ULONG flags ) { SYSCALL_FUNC( NtUserUpdateWindows ); }
BOOL SYSCALL_API NtUserUserHandleGrantAccess( HANDLE handle, HANDLE job, BOOL grant ) { SYSCALL_FUNC( NtUserUserHandleGrantAccess ); }
NTSTATUS SYSCALL_API NtUserUserPowerCalloutWorker( void ) { SYSCALL_FUNC( NtUserUserPowerCalloutWorker ); }
BOOL SYSCALL_API NtUserValidateHandleSecure( HANDLE handle ) { SYSCALL_FUNC( NtUserValidateHandleSecure ); }
BOOL SYSCALL_API NtUserValidateTimerCallback( LPARAM lparam ) { SYSCALL_FUNC( NtUserValidateTimerCallback ); }
BOOL SYSCALL_API NtUserWOWCleanup( HANDLE arg1, ULONG arg2 ) { SYSCALL_FUNC( NtUserWOWCleanup ); }
BOOL SYSCALL_API NtUserWOWModuleUnload( HANDLE module ) { SYSCALL_FUNC( NtUserWOWModuleUnload ); }
DWORD SYSCALL_API NtUserWaitAvailableMessageEx( DWORD flags, UINT timeout ) { SYSCALL_FUNC( NtUserWaitAvailableMessageEx ); }
DWORD SYSCALL_API NtUserWaitForMsgAndEvent( HANDLE event ) { SYSCALL_FUNC( NtUserWaitForMsgAndEvent ); }
BOOL SYSCALL_API NtUserWaitForRedirectionStartComplete( void ) { SYSCALL_FUNC( NtUserWaitForRedirectionStartComplete ); }
BOOL SYSCALL_API NtUserWakeRITForShutdown( void ) { SYSCALL_FUNC( NtUserWakeRITForShutdown ); }
HWND SYSCALL_API NtUserWindowFromPhysicalPoint( LONG x, LONG y ) { SYSCALL_FUNC( NtUserWindowFromPhysicalPoint ); }
BOOL SYSCALL_API NtUserYieldTask( void ) { SYSCALL_FUNC( NtUserYieldTask ); }
BOOL SYSCALL_API NtUserZapActiveAndFocus( void ) { SYSCALL_FUNC( NtUserZapActiveAndFocus ); }
NTSTATUS SYSCALL_API NtValidateCompositionSurfaceHandle( HANDLE surface, LUID * out_luid ) { SYSCALL_FUNC( NtValidateCompositionSurfaceHandle ); }
NTSTATUS SYSCALL_API NtVisualCaptureBits( HANDLE channel, ULONG visual, INT x, INT y, INT width, INT height, ULONG flags, ULONG format, void * bits ) { SYSCALL_FUNC( NtVisualCaptureBits ); }

#endif /* __arm64ec__ */
