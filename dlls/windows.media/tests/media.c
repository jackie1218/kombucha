/*
 * Copyright (C) 2022 Mohamad Al-Jaf
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */
#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_Media_ClosedCaptioning
#define WIDL_using_Windows_Media_Core
#define WIDL_using_Windows_Media_Transcoding
#include "windows.foundation.h"
#include "windows.ui.h"
#include "windows.media.closedcaptioning.h"
#include "windows.media.transcoding.h"
#include "windows.media.core.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
static const GUID IID_IMediaPlaybackSource_test =
    {0xef9dc2bc, 0x9317, 0x4696, {0xb0, 0x51, 0x2b, 0xad, 0x64, 0x31, 0x77, 0xb5}};

#define check_interface( obj, iid, exp ) check_interface_( __LINE__, obj, iid, exp )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr, expected_hr;

    expected_hr = supported ? S_OK : E_NOINTERFACE;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_( __FILE__, line )( hr == expected_hr || broken(hr == E_NOINTERFACE ), "Got hr %#lx, expected %#lx.\n", hr, expected_hr );
    if (SUCCEEDED(hr))
        IUnknown_Release( unk );
}

static void test_CaptionStatics(void)
{
    static const WCHAR *caption_properties_name = L"Windows.Media.ClosedCaptioning.ClosedCaptionProperties";
    IClosedCaptionPropertiesStatics *caption_statics;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;
    /* Properties */
    ClosedCaptionColor color;
    ClosedCaptionOpacity opacity;
    ClosedCaptionSize size;
    ClosedCaptionStyle style;
    ClosedCaptionEdgeEffect effect;
    Color computed_color;

    hr = WindowsCreateString( caption_properties_name, wcslen( caption_properties_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( caption_properties_name ));
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IClosedCaptionPropertiesStatics, (void **)&caption_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    color = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_FontColor( caption_statics, &color );
    ok( hr == S_OK, "get_FontColor returned %#lx\n", hr );
    ok( color == ClosedCaptionColor_Default, "expected default font color, got %d\n", color );

    hr = IClosedCaptionPropertiesStatics_get_ComputedFontColor( caption_statics, &computed_color );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedFontColor returned %#lx\n", hr );
    hr = IClosedCaptionPropertiesStatics_get_ComputedFontColor( caption_statics, NULL );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedFontColor returned %#lx\n", hr );

    opacity = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_FontOpacity( caption_statics, &opacity );
    ok( hr == S_OK, "get_FontOpacity returned %#lx\n", hr );
    ok( opacity == ClosedCaptionOpacity_Default, "expected default font opacity, got %d\n", opacity );

    size = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_FontSize( caption_statics, &size );
    ok( hr == S_OK, "get_FontSize returned %#lx\n", hr );
    ok( size == ClosedCaptionSize_Default, "expected default font size, got %d\n", size );

    style = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_FontStyle( caption_statics, &style );
    ok( hr == S_OK, "get_FontStyle returned %#lx\n", hr );
    ok( style == ClosedCaptionStyle_Default, "expected default font style, got %d\n", style );

    effect = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_FontEffect( caption_statics, &effect );
    ok( hr == S_OK, "get_FontEffect returned %#lx\n", hr );
    ok( effect == ClosedCaptionEdgeEffect_Default, "expected default font effect, got %d\n", effect );

    color = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_BackgroundColor( caption_statics, &color );
    ok( hr == S_OK, "get_BackgroundColor returned %#lx\n", hr );
    ok( color == ClosedCaptionColor_Default, "expected default background color, got %d\n", color );

    hr = IClosedCaptionPropertiesStatics_get_ComputedBackgroundColor( caption_statics, &computed_color );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedBackgroundColor returned %#lx\n", hr );
    hr = IClosedCaptionPropertiesStatics_get_ComputedBackgroundColor( caption_statics, NULL );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedBackgroundColor returned %#lx\n", hr );

    opacity = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_BackgroundOpacity( caption_statics, &opacity );
    ok( hr == S_OK, "get_BackgroundOpacity returned %#lx\n", hr );
    ok( opacity == ClosedCaptionOpacity_Default, "expected default background opacity, got %d\n", opacity );

    color = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_RegionColor( caption_statics, &color );
    ok( hr == S_OK, "get_RegionColor returned %#lx\n", hr );
    ok( color == ClosedCaptionColor_Default, "expected default region color, got %d\n", color );

    hr = IClosedCaptionPropertiesStatics_get_ComputedRegionColor( caption_statics, &computed_color );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedRegionColor returned %#lx\n", hr );
    hr = IClosedCaptionPropertiesStatics_get_ComputedRegionColor( caption_statics, NULL );
    todo_wine ok( hr == E_INVALIDARG, "get_ComputedRegionColor returned %#lx\n", hr );

    opacity = 0xdeadbeef;
    hr = IClosedCaptionPropertiesStatics_get_RegionOpacity( caption_statics, &opacity );
    ok( hr == S_OK, "get_RegionOpacity returned %#lx\n", hr );
    ok( opacity == ClosedCaptionOpacity_Default, "expected default region opacity, got %d\n", opacity );

    ref = IClosedCaptionPropertiesStatics_Release( caption_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_MediaTranscoderStatics(void)
{
    static const WCHAR *media_transcoder_name = L"Windows.Media.Transcoding.MediaTranscoder";
    IMediaTranscoder *media_transcoder = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    IInspectable *inspectable = (void *)0xdeadbeef;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( media_transcoder_name, wcslen( media_transcoder_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        WindowsDeleteString( str );
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( media_transcoder_name ));
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );
    check_interface( factory, &IID_IMediaTranscoder, FALSE );

    hr = RoActivateInstance( str, &inspectable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    hr = IInspectable_QueryInterface( inspectable, &IID_IMediaTranscoder, (void **)&media_transcoder );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( media_transcoder, &IID_IAgileObject, TRUE );

    ref = IMediaTranscoder_Release( media_transcoder );
    ok( ref == 1, "got ref %ld.\n", ref );
    ref = IInspectable_Release( inspectable );
    ok( ref == 0, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_MediaCore(void)
{
    IMediaSourceStatics *ms_statics = NULL;
    IMediaSource2 *ms2 = NULL;
    IMediaSource3 *ms3 = NULL;
    IMediaSource4 *ms4 = NULL;
    IClosable *closable = NULL;
    IAsyncAction *open_act = NULL;
    IObservableVector_TimedTextSource *ext_tt = NULL;
    ITimedTextSourceStatics *tts_statics = NULL;
    ITimedTextSource *tts = NULL;
    ITimedTextStyle *style = NULL;
    ITimedTextStyle3 *style3 = NULL;
    ITimedTextRuby *ruby = NULL;
    ITimedMetadataTrackFactory *tmt_factory = NULL;
    ITimedMetadataTrack *track = NULL;
    IMediaTrack *mtrack = NULL;
    ITimedTextCue *cue = NULL;
    IMediaCue *mcue = NULL;
    ITimedTextLine *line = NULL;
    IVector_TimedTextLine *lines = NULL;
    IVectorView_IMediaCue *cues = NULL;
    IInspectable *inst = NULL;
    IUnknown *unk = NULL;
    MediaSourceState state;
    TimedTextDouble font_size;
    TimedTextWeight font_weight;
    Color fg;
    UINT32 count;
    HSTRING str, id_str, lang_str;
    HRESULT hr;

    /* MediaSource */
    hr = WindowsCreateString( RuntimeClass_Windows_Media_Core_MediaSource,
                              wcslen( RuntimeClass_Windows_Media_Core_MediaSource ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IMediaSourceStatics, (void **)&ms_statics );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "MediaSourceStatics hr %#lx\n", hr );
    if (hr == REGDB_E_CLASSNOTREG) return;

    hr = IMediaSourceStatics_CreateFromUri( ms_statics, NULL, &ms2 );
    ok( hr == S_OK && ms2 != NULL, "CreateFromUri failed: %#lx\n", hr );
    if (ms2)
    {
        hr = IMediaSource2_QueryInterface( ms2, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker should fail: %#lx\n", hr );

        hr = IMediaSource2_QueryInterface( ms2, &IID_IMediaPlaybackSource_test, (void **)&unk );
        ok( hr == S_OK && unk != NULL, "QI IMediaPlaybackSource failed: %#lx\n", hr );
        if (unk) IUnknown_Release( unk );

        hr = IMediaSource2_get_ExternalTimedTextSources( ms2, &ext_tt );
        ok( hr == S_OK && ext_tt != NULL, "get_ExternalTimedTextSources failed: %#lx\n", hr );
        if (ext_tt) IObservableVector_TimedTextSource_Release( ext_tt );

        hr = IMediaSource2_QueryInterface( ms2, &IID_IMediaSource3, (void **)&ms3 );
        ok( hr == S_OK && ms3 != NULL, "QI IMediaSource3 failed: %#lx\n", hr );
        hr = IMediaSource2_QueryInterface( ms2, &IID_IMediaSource4, (void **)&ms4 );
        ok( hr == S_OK && ms4 != NULL, "QI IMediaSource4 failed: %#lx\n", hr );
        if (ms3 && ms4)
        {
            hr = IMediaSource3_get_State( ms3, &state );
            ok( hr == S_OK && state == MediaSourceState_Initial, "initial state %d\n", state );
            hr = IMediaSource4_OpenAsync( ms4, &open_act );
            ok( hr == S_OK && open_act != NULL, "OpenAsync failed: %#lx\n", hr );
            if (open_act) IAsyncAction_Release( open_act );
            hr = IMediaSource3_get_State( ms3, &state );
            ok( hr == S_OK && state == MediaSourceState_Opened, "opened state %d\n", state );
        }
        hr = IMediaSource2_QueryInterface( ms2, &IID_IClosable, (void **)&closable );
        ok( hr == S_OK && closable != NULL, "QI IClosable failed: %#lx\n", hr );
        if (closable)
        {
            hr = IClosable_Close( closable );
            ok( hr == S_OK, "Close failed: %#lx\n", hr );
            IClosable_Release( closable );
        }
        if (ms3)
        {
            hr = IMediaSource3_get_State( ms3, &state );
            ok( hr == S_OK && state == MediaSourceState_Closed, "closed state %d\n", state );
            IMediaSource3_Release( ms3 );
        }
        if (ms4) IMediaSource4_Release( ms4 );
        IMediaSource2_Release( ms2 );
    }
    IMediaSourceStatics_Release( ms_statics );

    /* TimedTextSource */
    hr = WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextSource,
                              wcslen( RuntimeClass_Windows_Media_Core_TimedTextSource ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_ITimedTextSourceStatics, (void **)&tts_statics );
    WindowsDeleteString( str );
    ok( hr == S_OK && tts_statics != NULL, "TimedTextSourceStatics failed: %#lx\n", hr );
    if (tts_statics)
    {
        hr = ITimedTextSourceStatics_CreateFromUri( tts_statics, NULL, &tts );
        ok( hr == S_OK && tts != NULL, "CreateFromUri failed: %#lx\n", hr );
        if (tts) ITimedTextSource_Release( tts );
        ITimedTextSourceStatics_Release( tts_statics );
    }

    /* TimedTextStyle defaults */
    hr = WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextStyle,
                              wcslen( RuntimeClass_Windows_Media_Core_TimedTextStyle ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK && inst != NULL, "Activate TimedTextStyle failed: %#lx\n", hr );
    if (inst)
    {
        hr = IInspectable_QueryInterface( inst, &IID_ITimedTextStyle, (void **)&style );
        ok( hr == S_OK && style != NULL, "QI ITimedTextStyle failed: %#lx\n", hr );
        if (style)
        {
            hr = ITimedTextStyle_get_FontSize( style, &font_size );
            ok( hr == S_OK && font_size.Value == 100.0 && font_size.Unit == TimedTextUnit_Percentage,
                "font_size %f unit %d\n", font_size.Value, font_size.Unit );
            hr = ITimedTextStyle_get_FontWeight( style, &font_weight );
            ok( hr == S_OK && font_weight == TimedTextWeight_Normal, "weight %d\n", font_weight );
            hr = ITimedTextStyle_get_Foreground( style, &fg );
            ok( hr == S_OK && fg.A == 255 && fg.R == 255 && fg.G == 255 && fg.B == 255, "fg rgba\n" );
            hr = ITimedTextStyle_QueryInterface( style, &IID_ITimedTextStyle3, (void **)&style3 );
            ok( hr == S_OK && style3 != NULL, "QI ITimedTextStyle3 failed: %#lx\n", hr );
            if (style3)
            {
                hr = ITimedTextStyle3_get_Ruby( style3, &ruby );
                ok( hr == S_OK && ruby != NULL, "get_Ruby failed: %#lx\n", hr );
                if (ruby) ITimedTextRuby_Release( ruby );
                ITimedTextStyle3_Release( style3 );
            }
            ITimedTextStyle_Release( style );
        }
        IInspectable_Release( inst );
    }

    /* TimedMetadataTrack + TimedTextCue + TimedTextLine */
    hr = WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedMetadataTrack,
                              wcslen( RuntimeClass_Windows_Media_Core_TimedMetadataTrack ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_ITimedMetadataTrackFactory, (void **)&tmt_factory );
    WindowsDeleteString( str );
    ok( hr == S_OK && tmt_factory != NULL, "TimedMetadataTrackFactory failed: %#lx\n", hr );
    if (tmt_factory)
    {
        WindowsCreateString( L"track1", 6, &id_str );
        WindowsCreateString( L"en-US", 5, &lang_str );
        hr = ITimedMetadataTrackFactory_Create( tmt_factory, id_str, lang_str, TimedMetadataKind_Subtitle, &track );
        WindowsDeleteString( id_str );
        WindowsDeleteString( lang_str );
        ok( hr == S_OK && track != NULL, "Create TimedMetadataTrack failed: %#lx\n", hr );
        if (track)
        {
            hr = ITimedMetadataTrack_QueryInterface( track, &IID_IMediaTrack, (void **)&mtrack );
            ok( hr == S_OK && mtrack != NULL, "QI IMediaTrack failed: %#lx\n", hr );
            if (mtrack) IMediaTrack_Release( mtrack );

            WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextCue,
                                 wcslen( RuntimeClass_Windows_Media_Core_TimedTextCue ), &str );
            hr = RoActivateInstance( str, &inst );
            WindowsDeleteString( str );
            ok( hr == S_OK && inst != NULL, "Activate TimedTextCue failed: %#lx\n", hr );
            if (inst)
            {
                IInspectable_QueryInterface( inst, &IID_ITimedTextCue, (void **)&cue );
                IInspectable_QueryInterface( inst, &IID_IMediaCue, (void **)&mcue );
                IInspectable_Release( inst );
            }
            if (cue && mcue)
            {
                WindowsCreateString( RuntimeClass_Windows_Media_Core_TimedTextLine,
                                     wcslen( RuntimeClass_Windows_Media_Core_TimedTextLine ), &str );
                hr = RoActivateInstance( str, &inst );
                WindowsDeleteString( str );
                if (SUCCEEDED(hr) && inst)
                {
                    IInspectable_QueryInterface( inst, &IID_ITimedTextLine, (void **)&line );
                    IInspectable_Release( inst );
                }
                if (line)
                {
                    hr = ITimedTextCue_get_Lines( cue, &lines );
                    ok( hr == S_OK && lines != NULL, "get_Lines failed: %#lx\n", hr );
                    if (lines)
                    {
                        hr = IVector_TimedTextLine_Append( lines, line );
                        ok( hr == S_OK, "Append line failed: %#lx\n", hr );
                        IVector_TimedTextLine_Release( lines );
                    }
                    ITimedTextLine_Release( line );
                }
                hr = ITimedMetadataTrack_AddCue( track, mcue );
                ok( hr == S_OK, "AddCue failed: %#lx\n", hr );
                hr = ITimedMetadataTrack_get_Cues( track, &cues );
                ok( hr == S_OK && cues != NULL, "get_Cues failed: %#lx\n", hr );
                if (cues)
                {
                    count = 0;
                    hr = IVectorView_IMediaCue_get_Size( cues, &count );
                    ok( hr == S_OK && count == 1, "cues size %u hr %#lx\n", count, hr );
                    IVectorView_IMediaCue_Release( cues );
                }
                IMediaCue_Release( mcue );
                ITimedTextCue_Release( cue );
            }
            ITimedMetadataTrack_Release( track );
        }
        ITimedMetadataTrackFactory_Release( tmt_factory );
    }
}

START_TEST(media)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_CaptionStatics();
    test_MediaTranscoderStatics();
    test_MediaCore();

    RoUninitialize();
}
