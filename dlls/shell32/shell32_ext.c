/*
 * Additional Shell32 Win11 APIs (RunDLL, Printer, StorageItem, SHELL32_* helpers)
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
#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winreg.h"
#include "shlobj.h"
#include "shellapi.h"
#include "shlwapi.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(shell);

extern void WINAPI Control_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show);

/* =========================================================================
 * RunDLL / Printer / Icon / Assoc / FileCopy / Activation APIs
 * ========================================================================= */

void WINAPI Control_RunDLLAsUserW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
    Control_RunDLLW(hwnd, hinst, cmdline, show);
}

HANDLE WINAPI InternalExtractIconListA(HANDLE hinst, LPCSTR filename, int *count)
{
    TRACE("(%p, %s, %p)\n", hinst, debugstr_a(filename), count);
    if (count) *count = 0;
    return NULL;
}

HANDLE WINAPI InternalExtractIconListW(HANDLE hinst, LPCWSTR filename, int *count)
{
    TRACE("(%p, %s, %p)\n", hinst, debugstr_w(filename), count);
    if (count) *count = 0;
    return NULL;
}

void WINAPI PrintersGetCommand_RunDLLA(HWND hwnd, HINSTANCE hinst, LPCSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_a(cmdline), show);
}

void WINAPI PrintersGetCommand_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

BOOL WINAPI SHInvokePrinterCommandA(HWND hwnd, UINT action, LPCSTR buf1, LPCSTR buf2, BOOL modal)
{
    TRACE("(%p, %u, %s, %s, %d)\n", hwnd, action, debugstr_a(buf1), debugstr_a(buf2), modal);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SHInvokePrinterCommandW(HWND hwnd, UINT action, LPCWSTR buf1, LPCWSTR buf2, BOOL modal)
{
    TRACE("(%p, %u, %s, %s, %d)\n", hwnd, action, debugstr_w(buf1), debugstr_w(buf2), modal);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

void WINAPI AppCompat_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI LaunchMSHelp_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI Options_RunDLLA(HWND hwnd, HINSTANCE hinst, LPCSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_a(cmdline), show);
}

void WINAPI Options_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI PrepareDiscForBurnRunDllW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI RunAsNewUser_RunDLLW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI SHCreateLocalServerRunDll(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_w(cmdline), show);
}

HRESULT WINAPI AssocElemCreateForKey(REFCLSID clsid, HKEY hkey, REFIID riid, void **ppv)
{
    TRACE("(%s, %p, %s, %p)\n", debugstr_guid(clsid), hkey, debugstr_guid(riid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

UINT WINAPI CallFileCopyHook(HWND hwnd, UINT func, UINT flags, LPCWSTR src_file, DWORD src_attrib,
        LPCWSTR dest_file, DWORD dest_attrib, void *reserved)
{
    TRACE("(%p, %u, %#x, %s, %#lx, %s, %#lx, %p)\n",
          hwnd, func, flags, debugstr_w(src_file), src_attrib, debugstr_w(dest_file), dest_attrib, reserved);
    return IDYES;
}

BOOL WINAPI DAD_DragEnterEx2(HWND hwnd, POINT pt, IDataObject *data_obj)
{
    TRACE("(%p, (%ld,%ld), %p)\n", hwnd, pt.x, pt.y, data_obj);
    return DAD_DragEnterEx(hwnd, pt);
}

HRESULT WINAPI DllGetActivationFactory(void *activatable_class_id, void **factory)
{
    TRACE("(%p, %p)\n", activatable_class_id, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* =========================================================================
 * StorageItem interop APIs
 * ========================================================================= */

HRESULT WINAPI CStorageItem_GetValidatedStorageItemObject(IUnknown *item, DWORD flags,
        REFIID riid, void **ppv)
{
    TRACE("(%p, %#lx, %s, %p)\n", item, flags, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!item || !riid) return E_INVALIDARG;
    return IUnknown_QueryInterface(item, riid, ppv);
}

HRESULT WINAPI CreateStorageItemFromPath_FullTrustCaller(PCWSTR path, DWORD flags,
        REFIID riid, void **ppv)
{
    TRACE("(%s, %#lx, %s, %p)\n", debugstr_w(path), flags, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!path || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromPath_FullTrustCaller_ForPackage(PCWSTR path, DWORD flags,
        PCWSTR package_family, REFIID riid, void **ppv)
{
    TRACE("(%s, %#lx, %s, %s, %p)\n", debugstr_w(path), flags, debugstr_w(package_family),
          debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!path || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromPath_PartialTrustCaller(PCWSTR path, DWORD flags,
        REFIID riid, void **ppv)
{
    TRACE("(%s, %#lx, %s, %p)\n", debugstr_w(path), flags, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!path || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromShellItem_FullTrustCaller(IShellItem *psi, DWORD flags,
        REFIID riid, void **ppv)
{
    TRACE("(%p, %#lx, %s, %p)\n", psi, flags, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!psi || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromShellItem_FullTrustCaller_ForPackage(IShellItem *psi,
        DWORD flags, PCWSTR package_family, REFIID riid, void **ppv)
{
    TRACE("(%p, %#lx, %s, %s, %p)\n", psi, flags, debugstr_w(package_family),
          debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!psi || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromShellItem_FullTrustCaller_ForPackage_WithProcessHandle(
        IShellItem *psi, DWORD flags, PCWSTR package_family, HANDLE process,
        REFIID riid, void **ppv)
{
    TRACE("(%p, %#lx, %s, %p, %s, %p)\n", psi, flags, debugstr_w(package_family),
          process, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!psi || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromShellItem_FullTrustCaller_UseImplicitFlagsAndPackage(
        IShellItem *psi, DWORD flags, REFIID riid, void **ppv)
{
    TRACE("(%p, %#lx, %s, %p)\n", psi, flags, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!psi || !riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI GetSystemPersistedStorageItemList(REFIID riid, void **ppv)
{
    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

/* =========================================================================
 * SH* public/private Shell32 APIs
 * ========================================================================= */

HRESULT WINAPI SHCoCreateInstanceWorker(PCWSTR clsid_str, const CLSID *clsid,
        IUnknown *outer, REFIID riid, void **ppv)
{
    return SHCoCreateInstance(clsid_str, clsid, outer, riid, ppv);
}

HRESULT WINAPI SHCreateCategoryEnum(void *a1, void *a2, void *a3, void *a4, void *a5,
        void *a6, void *a7, void *a8, void *a9, REFIID riid, void **ppv)
{
    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateDefaultPropertiesOp(IShellItem *psi, IFileOperation **ppfo)
{
    TRACE("(%p, %p)\n", psi, ppfo);
    if (!ppfo) return E_POINTER;
    *ppfo = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateDrvExtIcon(LPCWSTR drive, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(drive), debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHEnableServiceObject(REFCLSID clsid, BOOL enable)
{
    TRACE("(%s, %d)\n", debugstr_guid(clsid), enable);
    return S_OK;
}

HRESULT WINAPI SHExecuteErrorMessageBox(HRESULT hr, HWND hwnd, LPCWSTR title,
        LPCWSTR path, LPCWSTR verb)
{
    TRACE("(%#lx, %p, %s, %s, %s)\n", hr, hwnd, debugstr_w(title), debugstr_w(path), debugstr_w(verb));
    return S_OK;
}

HRESULT WINAPI SHOpenOrGetFolderView(HWND hwnd, PCIDLIST_ABSOLUTE pidl, REFIID riid, void **ppv)
{
    TRACE("(%p, %p, %s, %p)\n", hwnd, pidl, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI SHOpenPropSheetW(LPCWSTR caption, HKEY *keys, UINT count, const CLSID *default_page,
        IDataObject *data_obj, IShellBrowser *browser, LPCWSTR start_page)
{
    TRACE("(%s, %p, %u, %s, %p, %p, %s)\n", debugstr_w(caption), keys, count,
          debugstr_guid(default_page), data_obj, browser, debugstr_w(start_page));
    return FALSE;
}

HRESULT WINAPI SHStartNetConnectionDialogW(HWND hwnd, LPCWSTR remote_name, DWORD type)
{
    TRACE("(%p, %s, %#lx)\n", hwnd, debugstr_w(remote_name), type);
    return E_NOTIMPL;
}

HRESULT WINAPI StateRepoNewMenuCache_EnsureCacheAsync(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI StateRepoNewMenuCache_RebuildCacheAsync(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI UsersLibrariesFolderUI_CreateInstance(IUnknown *outer, void *a2,
        REFIID riid, void **ppv)
{
    TRACE("(%p, %p, %s, %p)\n", outer, a2, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* =========================================================================
 * SHELL32_* internal exports
 * ========================================================================= */

HRESULT WINAPI SHELL32_AddToBackIconTable(void *a1, void *a2)
{
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_AddToFrontIconTable(void *a1, void *a2, void *a3, void *a4)
{
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_AreAllItemsAvailable(void *a1, void *a2, void *a3, BOOL *avail)
{
    if (avail) *avail = TRUE;
    return S_OK;
}

HRESULT WINAPI SHELL32_CCommonPlacesFolder_CreateInstance(IUnknown *outer, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI SHELL32_CDBurn_CloseSession(void *a1) { return E_NOTIMPL; }
BOOL WINAPI SHELL32_CDBurn_DriveSupportedForDataBurn(LPCWSTR drive) { return FALSE; }
HRESULT WINAPI SHELL32_CDBurn_Erase(void *a1) { return E_NOTIMPL; }
HRESULT WINAPI SHELL32_CDBurn_GetCDInfo(LPCWSTR drive, DWORD *a2, DWORD *a3)
{
    if (a2) *a2 = 0;
    if (a3) *a3 = 0;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CDBurn_GetLiveFSDiscInfo(LPCWSTR drive, void *a2, void *a3) { return E_NOTIMPL; }
HRESULT WINAPI SHELL32_CDBurn_GetStagingPathOrNormalPath(PCIDLIST_ABSOLUTE pidl, LPWSTR *path)
{
    if (path) *path = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CDBurn_GetTaskInfo(void *a1, void *a2, void *a3, void *a4, void *a5) { return E_NOTIMPL; }
BOOL WINAPI SHELL32_CDBurn_IsBlankDisc(LPCWSTR drive) { return FALSE; }
BOOL WINAPI SHELL32_CDBurn_IsBlankDisc2(LPCWSTR drive) { return FALSE; }
BOOL WINAPI SHELL32_CDBurn_IsLiveFS(LPCWSTR drive, BOOL *is_live)
{
    if (is_live) *is_live = FALSE;
    return FALSE;
}
void WINAPI SHELL32_CDBurn_OnDeviceChange(BOOL added, LPCWSTR drive) {}
void WINAPI SHELL32_CDBurn_OnEject(HWND hwnd, LPCWSTR drive) {}
void WINAPI SHELL32_CDBurn_OnMediaChange(BOOL arrived, LPCWSTR drive) {}

HRESULT WINAPI SHELL32_CDefFolderMenu_Create2Ex(PCIDLIST_ABSOLUTE folder, HWND hwnd, UINT count,
        PCUITEMID_CHILD_ARRAY apidl, IShellFolder *psf, LPFNDFMCALLBACK cb,
        UINT keys_count, const HKEY *keys, IContextMenu **ppcm)
{
    return CDefFolderMenu_Create2(folder, hwnd, count, apidl, psf, cb, keys_count, keys, ppcm);
}

HRESULT WINAPI SHELL32_CDefFolderMenu_MergeMenu(HINSTANCE hinst, UINT id, UINT id_sub, void *qcm)
{
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CDrivesContextMenu_Create(void *a1, void *a2, void *a3, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CDrivesDropTarget_Create(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CDrives_CreateSFVCB(void *a1, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CFSDropTarget_CreateInstance(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CFSFolderCallback_Create(void *a1, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CFillPropertiesTask_CreateInstance(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CLibraryDropTarget_CreateInstance(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CLocationContextMenu_Create(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CLocationFolderUI_CreateInstance(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CMountPoint_DoAutorun(LPCWSTR drive, DWORD flags) { return S_OK; }
HRESULT WINAPI SHELL32_CMountPoint_DoAutorunPrompt(LPCWSTR drive) { return S_OK; }
BOOL WINAPI SHELL32_CMountPoint_IsAutoRunDriveAndEnabledByPolicy(LPCWSTR drive) { return FALSE; }
HRESULT WINAPI SHELL32_CMountPoint_ProcessAutoRunFile(LPCWSTR drive) { return S_OK; }
BOOL WINAPI SHELL32_CMountPoint_WantAutorunUI(LPCWSTR drive) { return FALSE; }
BOOL WINAPI SHELL32_CMountPoint_WantAutorunUIGetReady(LPCWSTR drive) { return FALSE; }

HRESULT WINAPI SHELL32_CNetFolderUI_CreateInstance(IUnknown *outer, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CPL_CategoryIdArrayFromVariant(const VARIANT *var, void *out)
{
    return E_NOTIMPL;
}

BOOL WINAPI SHELL32_CPL_IsLegacyCanonicalNameListedUnderKey(LPCWSTR name, HKEY key)
{
    return FALSE;
}

HRESULT WINAPI SHELL32_CPL_ModifyWowDisplayName(LPWSTR name, UINT cch)
{
    return S_OK;
}

HRESULT WINAPI SHELL32_CRecentDocsContextMenu_CreateInstance(IUnknown *outer, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SHELL32_CTransferConfirmation_CreateInstance(IUnknown *outer, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

UINT WINAPI SHELL32_CallFileCopyHooks(HWND hwnd, UINT func, UINT flags, LPCWSTR src, DWORD src_attr,
        LPCWSTR dst, DWORD dst_attr)
{
    return IDYES;
}

BOOL WINAPI SHELL32_CanDisplayWin8CopyDialog(void) { return FALSE; }
HRESULT WINAPI SHELL32_CloseAutoplayPrompt(LPCWSTR drive) { return S_OK; }
DWORD WINAPI SHELL32_CommandLineFromMsiDescriptor(LPCWSTR desc, LPWSTR cmdline, DWORD *cch)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}
HRESULT WINAPI SHELL32_CopySecondaryTiles(void *a1) { return S_OK; }
HRESULT WINAPI SHELL32_CreateConfirmationInterrupt(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CreateConflictInterrupt(void *a1, void *a2, void *a3, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CreateDefaultOperationDataProvider(REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CreateFileFolderContextMenu(void *a1, void *a2, void *a3, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
BOOL WINAPI SHELL32_CreateLinkInfoW(LPCWSTR path, void **link_info)
{
    if (link_info) *link_info = NULL;
    return FALSE;
}
void WINAPI SHELL32_DestroyLinkInfo(void *link_info) {}
HRESULT WINAPI SHELL32_CreateQosRecorder(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_CreateSharePointView(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_Create_IEnumUICommand(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_EncryptDirectory(LPCWSTR path) { return E_NOTIMPL; }
DWORD WINAPI SHELL32_EncryptedFileKeyInfo(LPCWSTR path, DWORD flags, void **info)
{
    if (info) *info = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
void WINAPI SHELL32_FreeEncryptedFileKeyInfo(void *info) {}
HRESULT WINAPI SHELL32_EnumCommonTasks(void *a1, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GenerateAppID(LPCWSTR exe, LPCWSTR args, LPCWSTR title, LPWSTR *app_id)
{
    if (app_id) *app_id = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetAppIDRoot(LPCWSTR exe, LPCWSTR args, LPCWSTR title, LPWSTR *root)
{
    if (root) *root = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetCommandProviderForFolderType(const GUID *folder_type, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetDPIAdjustedLogicalSize(HWND hwnd, int size, int *adjusted)
{
    if (adjusted) *adjusted = size;
    return S_OK;
}
HRESULT WINAPI SHELL32_GetDiskCleanupPath(LPWSTR buf, UINT cch)
{
    if (buf && cch) buf[0] = 0;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetIconOverlayManager(void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
BOOL WINAPI SHELL32_GetLinkInfoData(const void *link_info, DWORD type, const void **data)
{
    if (data) *data = NULL;
    return FALSE;
}
BOOL WINAPI SHELL32_IsValidLinkInfo(const void *link_info) { return FALSE; }
BOOL WINAPI SHELL32_ResolveLinkInfoW(const void *link_info, LPWSTR resolved, DWORD flags,
        HWND hwnd, DWORD *out_flags, void **new_link_info)
{
    if (new_link_info) *new_link_info = NULL;
    return FALSE;
}
UINT WINAPI SHELL32_GetRatingBucket(UINT rating, UINT *bucket)
{
    UINT b = (rating == 0) ? 0 : (rating < 25) ? 1 : (rating < 50) ? 2 : (rating < 75) ? 3 : (rating < 99) ? 4 : 5;
    if (bucket) *bucket = b;
    return b;
}
HRESULT WINAPI SHELL32_GetSqmableFileName(LPCWSTR path, LPWSTR out, UINT cch)
{
    if (out && cch) out[0] = 0;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetThumbnailAdornerFromFactory(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_GetThumbnailAdornerFromFactory2(void *a1, void *a2, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_HandleUnrecognizedFileSystem(HWND hwnd, void *a2, void *a3, void *a4)
{
    return E_NOTIMPL;
}
BOOL WINAPI SHELL32_IconCacheCreate(void) { return TRUE; }
void WINAPI SHELL32_IconCacheDestroy(void *cache) {}
void WINAPI SHELL32_IconCacheHandleAssociationChanged(void) {}
BOOL WINAPI SHELL32_IconCacheRestore(BOOL restore) { return TRUE; }
void WINAPI SHELL32_IconCache_AboutToExtractIcons(void) {}
void WINAPI SHELL32_IconCache_DoneExtractingIcons(void) {}
BOOL WINAPI SHELL32_IconCache_ExpandEnvAndSearchPath(LPCWSTR path, LPWSTR out, DWORD cch)
{
    if (!path || !out || !cch) return FALSE;
    return ExpandEnvironmentStringsW(path, out, cch) != 0;
}
void WINAPI SHELL32_IconCache_RememberRecentlyExtractedIconsW(LPCWSTR path, int idx, UINT flags,
        HICON large_icon, HICON small_icon) {}
HRESULT WINAPI SHELL32_IconOverlayManagerInit(void) { return S_OK; }
BOOL WINAPI SHELL32_IsGetKeyboardLayoutPresent(void) { return TRUE; }
BOOL WINAPI SHELL32_IsSystemUpgradeInProgress(void) { return FALSE; }
HRESULT WINAPI SHELL32_LegacyEnumSpecialTasksByType(DWORD type, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_LegacyEnumTasks(void *a1, void *a2, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
int WINAPI SHELL32_LookupBackIconIndex(LPCWSTR path, int idx, UINT flags) { return -1; }
int WINAPI SHELL32_LookupFrontIconIndex(LPCWSTR path, int idx, UINT flags) { return -1; }
HRESULT WINAPI SHELL32_NormalizeRating(UINT rating, UINT *normalized)
{
    if (!normalized) return E_INVALIDARG;
    *normalized = (rating == 0) ? 0 : (rating < 25) ? 1 : (rating < 50) ? 25 : (rating < 75) ? 50 : (rating < 99) ? 75 : 99;
    return S_OK;
}
HRESULT WINAPI SHELL32_NotifyLinkTrackingServiceOfMove(HANDLE h1, HANDLE h2, void *a3, void *a4)
{
    return S_OK;
}
HRESULT WINAPI SHELL32_Printers_CreateBindInfo(LPCWSTR printer, DWORD a2, DWORD a3, void *a4, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_Printjob_GetPidl(LPCWSTR printer, void **ppidl)
{
    if (ppidl) *ppidl = NULL;
    return E_NOTIMPL;
}
void WINAPI SHELL32_PurgeSystemIcon(int index) {}
void WINAPI SHELL32_RefreshOverlayImages(void) {}
BOOL WINAPI SHELL32_RegenerateUserEnvironment(void **env, BOOL set_current)
{
    if (env) *env = NULL;
    return TRUE;
}
int WINAPI SHELL32_SHAddSparseIcon(LPCWSTR path, int idx, UINT flags) { return -1; }
HRESULT WINAPI SHELL32_SHCreateByValueOperationInterrupt(void *a1, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SHCreateLocalServer(REFCLSID clsid, DWORD flags, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
DWORD WINAPI SHELL32_SHDuplicateEncryptionInfoFile(LPCWSTR src, LPCWSTR dst, DWORD creation_disp,
        DWORD attr, const SECURITY_ATTRIBUTES *sa)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}
HRESULT WINAPI SHELL32_SHEncryptFile(LPCWSTR path, BOOL encrypt, BOOL recurse, HWND hwnd)
{
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SHFormatDriveAsync(HWND hwnd, UINT drive, UINT fmt_id, UINT options)
{
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SHGetThreadUndoManager(REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
BOOL WINAPI SHELL32_SHGetUserNameW(LPWSTR buf, LPDWORD cch)
{
    return GetUserNameW(buf, cch);
}
BOOL WINAPI SHELL32_SHIsVirtualDevice(LPCWSTR path) { return FALSE; }
HRESULT WINAPI SHELL32_SHLaunchPropSheet(LPCWSTR a1, void *a2, void *a3) { return E_NOTIMPL; }
HRESULT WINAPI SHELL32_SHStartNetConnectionDialogW(HWND hwnd, LPCWSTR remote_name, DWORD type)
{
    return SHStartNetConnectionDialogW(hwnd, remote_name, type);
}
HRESULT WINAPI SHELL32_SHUICommandFromGUID(REFGUID guid, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SendToMenu_InvokeTargetedCommand(void *a1, void *a2, void *a3, void *a4)
{
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SendToMenu_VerifyTargetedCommand(void *a1, void *a2, void *a3, void *a4)
{
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_ShowHideIconOnlyOnDesktop(const GUID *guid) { return S_OK; }
HRESULT WINAPI SHELL32_SimpleRatingToFilterCondition(UINT rating, REFIID riid, void **ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_StampIconForFile(LPCWSTR path, HICON icon, HICON *out_icon)
{
    if (out_icon) *out_icon = NULL;
    return E_NOTIMPL;
}
HRESULT WINAPI SHELL32_SuspendUndo(BOOL suspend) { return S_OK; }
HRESULT WINAPI SHELL32_TryVirtualDiscImageDriveEject(LPCWSTR drive, HWND hwnd, BOOL *ejected)
{
    if (ejected) *ejected = FALSE;
    return S_OK;
}
HRESULT WINAPI SHELL32_VerifySaferTrust(LPCWSTR path, DWORD *trust_level)
{
    if (trust_level) *trust_level = 0;
    return S_OK;
}
