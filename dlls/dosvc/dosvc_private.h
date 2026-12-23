/*
 * Delivery Optimization internal declarations
 *
 * Copyright 2026 Kombucha contributors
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

#ifndef __DOSVC_PRIVATE_H__
#define __DOSVC_PRIVATE_H__

#define IDS_DISPLAYNAME 100
#define IDS_DESCRIPTION 101

#ifndef RC_INVOKED

#define COBJMACROS

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "ole2.h"
#include "winhttp.h"
#include "deliveryoptimization.h"
#include "wine/list.h"

extern LONG dosvc_module_ref;

struct do_download;

struct do_manager
{
    IDOManager IDOManager_iface;
    CRITICAL_SECTION cs;
    struct list downloads;
};

extern struct do_manager global_do_manager;
extern IClassFactory dosvc_class_factory;

HRESULT do_download_create(struct do_manager *mgr, IDODownload **out);
void do_manager_shutdown_downloads(struct do_manager *mgr);
struct do_download *do_download_from_entry(struct list *entry);
BOOL do_download_try_addref(struct do_download *dl);
BOOL do_download_matches_category(struct do_download *dl, const DO_DOWNLOAD_ENUM_CATEGORY *category);
void do_download_pause_for_shutdown(IDODownload *iface);
IDODownload *do_download_iface(struct do_download *dl);

#endif /* RC_INVOKED */
#endif /* __DOSVC_PRIVATE_H__ */
