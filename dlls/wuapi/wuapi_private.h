/*
 * Copyright 2008 Hans Leidekker for CodeWeavers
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

extern HRESULT AutomaticUpdates_create( LPVOID *ppObj );
extern HRESULT UpdateSession_create( LPVOID *ppObj );
extern HRESULT UpdateSearcher_create( LPVOID *ppObj );
extern HRESULT UpdateDownloader_create( LPVOID *ppObj );
extern HRESULT UpdateInstaller_create( LPVOID *ppObj );
extern HRESULT SystemInformation_create( LPVOID *ppObj );
extern HRESULT UpdateCollection_create( LPVOID *ppObj );
extern HRESULT StringCollection_create( LPVOID *ppObj );
extern HRESULT CategoryCollection_create( LPVOID *ppObj );
extern HRESULT UpdateExceptionCollection_create( LPVOID *ppObj );
extern HRESULT UpdateHistoryEntryCollection_create( LPVOID *ppObj );
extern HRESULT UpdateServiceManager_create( LPVOID *ppObj );
extern HRESULT WebProxy_create( LPVOID *ppObj );
extern HRESULT WindowsUpdateAgentInfo_create( LPVOID *ppObj );
extern HRESULT InstallationAgent_create( LPVOID *ppObj );
extern HRESULT SearchResult_create( ISearchResult **ppObj );
