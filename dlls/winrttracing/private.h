/*
 * Copyright 2026 Wine contributors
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

#ifndef __WINE_WINRTTRACING_PRIVATE_H
#define __WINE_WINRTTRACING_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "wine/debug.h"
#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Foundation_Diagnostics
#define WIDL_using_Windows_Storage
#include "windows.foundation.diagnostics.h"

extern IActivationFactory *logging_channel_factory;
extern IActivationFactory *logging_channel_options_factory;
extern IActivationFactory *logging_fields_factory;
extern IActivationFactory *logging_options_factory;
extern IActivationFactory *logging_activity_factory;
extern IActivationFactory *file_logging_session_factory;
extern IActivationFactory *logging_session_factory;

/* Internal callback interface for attaching sessions to channels */
typedef void (*tracing_session_record_fn)( void *ctx, LoggingLevel level, const WCHAR *channel_name,
                                           const WCHAR *event_name, const WCHAR *details );

HRESULT tracing_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out );
HRESULT tracing_copy_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids );
HRESULT tracing_make_hstring( const WCHAR *str, HSTRING *out );

HRESULT logging_channel_attach_session( ILoggingChannel *channel, void *session_ctx,
                                        tracing_session_record_fn record_fn, LoggingLevel max_level );
HRESULT logging_channel_detach_session( ILoggingChannel *channel, void *session_ctx );
const WCHAR *logging_fields_get_summary( ILoggingFields *fields );
HRESULT logging_activity_create_internal( HSTRING name, ILoggingChannel *channel, LoggingLevel level,
                                          ILoggingActivity **out );

HRESULT tracing_completed_storage_file_op_create( IStorageFile *file, HRESULT error_hr,
                                                  IAsyncOperation_StorageFile **out );

#endif
