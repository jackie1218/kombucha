/*
 * Extensible Storage Engine (ESENT) exported API layer (esent.dll)
 *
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

#include "esent_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(esent);

/* Exported global debugger extension table */
void *rgEDBGGlobals[16] = { 0 };

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && !reserved)
        esent_engine_shutdown();
    return TRUE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    return S_OK;
}

/* =========================================================================
 * Helper: convert ANSI multi-sz index key ("+Col1\0-Col2\0\0") to WCHAR
 * ========================================================================= */

static WCHAR *convert_multisz_a_to_w(const char *src, unsigned long cb_src, unsigned long *out_chars)
{
    WCHAR *dst;
    unsigned long i = 0, out_pos = 0;

    if (!src || cb_src == 0)
    {
        *out_chars = 0;
        return NULL;
    }

    dst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (cb_src + 2) * sizeof(WCHAR));
    if (!dst)
    {
        *out_chars = 0;
        return NULL;
    }

    while (i < cb_src)
    {
        if (src[i] == '\0')
        {
            dst[out_pos++] = 0;
            i++;
            if (i < cb_src && src[i] == '\0')
            {
                dst[out_pos++] = 0;
                break;
            }
        }
        else
        {
            unsigned long start = i;
            int wlen;
            while (i < cb_src && src[i] != '\0')
                i++;
            wlen = MultiByteToWideChar(CP_ACP, 0, src + start, (int)(i - start),
                                       dst + out_pos, (int)(cb_src - out_pos + 1));
            if (wlen > 0)
                out_pos += (unsigned long)wlen;
        }
    }
    dst[out_pos] = 0;
    *out_chars = out_pos;
    return dst;
}

/* =========================================================================
 * Debug Extension Exports
 * ========================================================================= */

HRESULT WINAPI DebugExtensionInitialize(ULONG *version, ULONG *flags)
{
    if (!version || !flags)
        return E_INVALIDARG;
    *version = 0x000a0000;
    *flags = 0;
    return S_OK;
}

void WINAPI DebugExtensionNotify(ULONG notify, ULONG64 argument)
{
    TRACE("(%lu, %I64u)\n", notify, argument);
}

void WINAPI DebugExtensionUninitialize(void)
{
    TRACE("()\n");
}

HRESULT WINAPI ese(void *client, const char *args)
{
    TRACE("(%p, %s)\n", client, debugstr_a(args));
    return S_OK;
}

/* =========================================================================
 * Instance & Init / Term / System Parameters
 * ========================================================================= */

JET_ERR JET_API JetCreateInstanceA(JET_INSTANCE *pinstance, const char *szInstanceName)
{
    WCHAR *wname = esent_ansi_to_wide(szInstanceName);
    JET_ERR err = esent_create_instance(pinstance, wname, wname, 0);
    HeapFree(GetProcessHeap(), 0, wname);
    return err;
}

JET_ERR JET_API JetCreateInstanceW(JET_INSTANCE *pinstance, const WCHAR *szInstanceName)
{
    return esent_create_instance(pinstance, szInstanceName, szInstanceName, 0);
}

JET_ERR JET_API JetCreateInstance2A(JET_INSTANCE *pinstance, const char *szInstanceName,
                                    const char *szDisplayName, JET_GRBIT grbit)
{
    WCHAR *wname = esent_ansi_to_wide(szInstanceName);
    WCHAR *wdisp = esent_ansi_to_wide(szDisplayName);
    JET_ERR err = esent_create_instance(pinstance, wname, wdisp, grbit);
    HeapFree(GetProcessHeap(), 0, wname);
    HeapFree(GetProcessHeap(), 0, wdisp);
    return err;
}

JET_ERR JET_API JetCreateInstance2W(JET_INSTANCE *pinstance, const WCHAR *szInstanceName,
                                    const WCHAR *szDisplayName, JET_GRBIT grbit)
{
    return esent_create_instance(pinstance, szInstanceName, szDisplayName, grbit);
}

JET_ERR JET_API JetInit(JET_INSTANCE *pinstance)
{
    return esent_init(pinstance, 0);
}

JET_ERR JET_API JetInit2(JET_INSTANCE *pinstance, JET_GRBIT grbit)
{
    return esent_init(pinstance, grbit);
}

JET_ERR JET_API JetInit3A(JET_INSTANCE *pinstance, void *prstInfo, JET_GRBIT grbit)
{
    return esent_init(pinstance, grbit);
}

JET_ERR JET_API JetInit3W(JET_INSTANCE *pinstance, void *prstInfo, JET_GRBIT grbit)
{
    return esent_init(pinstance, grbit);
}

JET_ERR JET_API JetInit4A(JET_INSTANCE *pinstance, void *prstInfo, JET_GRBIT grbit)
{
    return esent_init(pinstance, grbit);
}

JET_ERR JET_API JetInit4W(JET_INSTANCE *pinstance, void *prstInfo, JET_GRBIT grbit)
{
    return esent_init(pinstance, grbit);
}

JET_ERR JET_API JetTerm(JET_INSTANCE instance)
{
    return esent_term(instance, 0);
}

JET_ERR JET_API JetTerm2(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_term(instance, grbit);
}

JET_ERR JET_API JetStopService(void)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetStopServiceInstance(JET_INSTANCE instance)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetStopServiceInstance2(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEnableMultiInstanceA(JET_SETSYSPARAM_A *psetsysparam, unsigned long csetsysparam,
                                        unsigned long *pcsetsucceed)
{
    unsigned long i, ok = 0;

    if (csetsysparam > 0 && !psetsysparam)
        return JET_errInvalidParameter;

    for (i = 0; i < csetsysparam; i++)
    {
        WCHAR *wsz = esent_ansi_to_wide(psetsysparam[i].sz);
        psetsysparam[i].err = esent_set_sysparam(NULL, 0, psetsysparam[i].paramid, psetsysparam[i].lParam, wsz);
        HeapFree(GetProcessHeap(), 0, wsz);
        if (psetsysparam[i].err == JET_errSuccess)
            ok++;
    }
    if (pcsetsucceed)
        *pcsetsucceed = ok;
    return JET_errSuccess;
}

JET_ERR JET_API JetEnableMultiInstanceW(JET_SETSYSPARAM_W *psetsysparam, unsigned long csetsysparam,
                                        unsigned long *pcsetsucceed)
{
    unsigned long i, ok = 0;

    if (csetsysparam > 0 && !psetsysparam)
        return JET_errInvalidParameter;

    for (i = 0; i < csetsysparam; i++)
    {
        psetsysparam[i].err = esent_set_sysparam(NULL, 0, psetsysparam[i].paramid,
                                                 psetsysparam[i].lParam, psetsysparam[i].sz);
        if (psetsysparam[i].err == JET_errSuccess)
            ok++;
    }
    if (pcsetsucceed)
        *pcsetsucceed = ok;
    return JET_errSuccess;
}

JET_ERR JET_API JetSetSystemParameterA(JET_INSTANCE *pinstance, JET_SESID sesid, unsigned long paramid,
                                       JET_API_PTR lParam, const char *szParam)
{
    WCHAR *wsz = esent_ansi_to_wide(szParam);
    JET_ERR err = esent_set_sysparam(pinstance, sesid, paramid, lParam, wsz);
    HeapFree(GetProcessHeap(), 0, wsz);
    return err;
}

JET_ERR JET_API JetSetSystemParameterW(JET_INSTANCE *pinstance, JET_SESID sesid, unsigned long paramid,
                                       JET_API_PTR lParam, const WCHAR *szParam)
{
    return esent_set_sysparam(pinstance, sesid, paramid, lParam, szParam);
}

JET_ERR JET_API JetGetSystemParameterA(JET_INSTANCE instance, JET_SESID sesid, unsigned long paramid,
                                       JET_API_PTR *plParam, char *szParam, unsigned long cbMax)
{
    return esent_get_sysparam(instance, sesid, paramid, plParam, (WCHAR *)szParam, cbMax, FALSE);
}

JET_ERR JET_API JetGetSystemParameterW(JET_INSTANCE instance, JET_SESID sesid, unsigned long paramid,
                                       JET_API_PTR *plParam, WCHAR *szParam, unsigned long cbMax)
{
    return esent_get_sysparam(instance, sesid, paramid, plParam, szParam, cbMax, TRUE);
}

JET_ERR JET_API JetGetInstanceInfoA(unsigned long *pcInstanceInfo, JET_INSTANCE_INFO_A **paInstanceInfo)
{
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, FALSE);
}

JET_ERR JET_API JetGetInstanceInfoW(unsigned long *pcInstanceInfo, JET_INSTANCE_INFO_W **paInstanceInfo)
{
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, TRUE);
}

JET_ERR JET_API JetGetInstanceMiscInfo(JET_INSTANCE instance, void *pvResult,
                                       unsigned long cbMax, unsigned long InfoLevel)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!pvResult || cbMax == 0)
        return JET_errInvalidParameter;
    memset(pvResult, 0, cbMax);
    return JET_errSuccess;
}

JET_ERR JET_API JetFreeBuffer(char *pbBuf)
{
    if (pbBuf)
        HeapFree(GetProcessHeap(), 0, pbBuf);
    return JET_errSuccess;
}

JET_ERR JET_API JetGetVersion(JET_SESID sesid, unsigned long *pwVersion)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!pwVersion)
        return JET_errInvalidParameter;
    *pwVersion = ESENT_VERSION_VALUE;
    return JET_errSuccess;
}

JET_ERR JET_API JetGetErrorInfoW(void *pvContext, void *pvResult, unsigned long cbMax,
                                 unsigned long InfoLevel, JET_GRBIT grbit)
{
    return esent_get_error_info_w(pvContext, pvResult, cbMax, InfoLevel, grbit);
}

/* =========================================================================
 * Sessions & Transactions
 * ========================================================================= */

JET_ERR JET_API JetBeginSessionA(JET_INSTANCE instance, JET_SESID *psesid,
                                 const char *szUserName, const char *szPassword)
{
    WCHAR *wu = esent_ansi_to_wide(szUserName);
    WCHAR *wp = esent_ansi_to_wide(szPassword);
    JET_ERR err = esent_begin_session(instance, psesid, wu, wp);
    HeapFree(GetProcessHeap(), 0, wu);
    HeapFree(GetProcessHeap(), 0, wp);
    return err;
}

JET_ERR JET_API JetBeginSessionW(JET_INSTANCE instance, JET_SESID *psesid,
                                 const WCHAR *szUserName, const WCHAR *szPassword)
{
    return esent_begin_session(instance, psesid, szUserName, szPassword);
}

JET_ERR JET_API JetDupSession(JET_SESID sesid, JET_SESID *psesid)
{
    return esent_dup_session(sesid, psesid, 0);
}

JET_ERR JET_API JetDupSession2(JET_SESID sesid, JET_SESID *psesid, JET_GRBIT grbit)
{
    return esent_dup_session(sesid, psesid, grbit);
}

JET_ERR JET_API JetEndSession(JET_SESID sesid, JET_GRBIT grbit)
{
    return esent_end_session(sesid, grbit);
}

JET_ERR JET_API JetSetSessionContext(JET_SESID sesid, JET_API_PTR ulContext)
{
    return esent_set_session_context(sesid, ulContext);
}

JET_ERR JET_API JetResetSessionContext(JET_SESID sesid)
{
    return esent_reset_session_context(sesid);
}

JET_ERR JET_API JetGetSessionInfo(JET_SESID sesid, void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!pvResult || cbMax == 0)
        return JET_errInvalidParameter;
    memset(pvResult, 0, cbMax);
    return JET_errSuccess;
}

JET_ERR JET_API JetSetSessionParameter(JET_SESID sesid, unsigned long sesparamid,
                                       void *pvParam, unsigned long cbParam)
{
    return esent_set_session_param(sesid, sesparamid, pvParam, cbParam);
}

JET_ERR JET_API JetGetSessionParameter(JET_SESID sesid, unsigned long sesparamid, void *pvParam,
                                       unsigned long cbParamMax, unsigned long *pcbParamActual)
{
    return esent_get_session_param(sesid, sesparamid, pvParam, cbParamMax, pcbParamActual);
}

JET_ERR JET_API JetBeginTransaction(JET_SESID sesid)
{
    return esent_begin_transaction(sesid, 0);
}

JET_ERR JET_API JetBeginTransaction2(JET_SESID sesid, JET_GRBIT grbit)
{
    return esent_begin_transaction(sesid, grbit);
}

JET_ERR JET_API JetBeginTransaction3(JET_SESID sesid, __int64 trxid, JET_GRBIT grbit)
{
    return esent_begin_transaction(sesid, grbit);
}

JET_ERR JET_API JetCommitTransaction(JET_SESID sesid, JET_GRBIT grbit)
{
    return esent_commit_transaction(sesid, grbit);
}

JET_ERR JET_API JetCommitTransaction2(JET_SESID sesid, JET_GRBIT grbit, DWORD cmsecDurableCommit, void *pCommitId)
{
    JET_ERR err = esent_commit_transaction(sesid, grbit);
    if (err == JET_errSuccess && pCommitId)
        memset(pCommitId, 0, 16);
    return err;
}

JET_ERR JET_API JetPrepareToCommitTransaction(JET_SESID sesid, const void *pvData,
                                              unsigned long cbData, JET_GRBIT grbit)
{
    return esent_validate_sesid(sesid);
}

JET_ERR JET_API JetRollback(JET_SESID sesid, JET_GRBIT grbit)
{
    return esent_rollback(sesid, grbit);
}

/* =========================================================================
 * Databases
 * ========================================================================= */

JET_ERR JET_API JetCreateDatabaseA(JET_SESID sesid, const char *szFilename, const char *szConnect,
                                   JET_DBID *pdbid, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_create_database(sesid, wf, pdbid, 0, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetCreateDatabaseW(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szConnect,
                                   JET_DBID *pdbid, JET_GRBIT grbit)
{
    return esent_create_database(sesid, szFilename, pdbid, 0, grbit);
}

JET_ERR JET_API JetCreateDatabase2A(JET_SESID sesid, const char *szFilename, unsigned long cpgDatabaseSizeMax,
                                    JET_DBID *pdbid, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_create_database(sesid, wf, pdbid, cpgDatabaseSizeMax, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetCreateDatabase2W(JET_SESID sesid, const WCHAR *szFilename, unsigned long cpgDatabaseSizeMax,
                                    JET_DBID *pdbid, JET_GRBIT grbit)
{
    return esent_create_database(sesid, szFilename, pdbid, cpgDatabaseSizeMax, grbit);
}

JET_ERR JET_API JetCreateDatabase3A(JET_SESID sesid, const char *szFilename, const char *szConnect,
                                    JET_DBID *pdbid, const JET_SETDBPARAM *rgsetdbparam, unsigned long csetdbparam)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_create_database(sesid, wf, pdbid, 0, 0);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetCreateDatabase3W(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szConnect,
                                    JET_DBID *pdbid, const JET_SETDBPARAM *rgsetdbparam, unsigned long csetdbparam)
{
    return esent_create_database(sesid, szFilename, pdbid, 0, 0);
}

JET_ERR JET_API JetCreateDatabaseWithStreamingA(JET_SESID sesid, const char *szFilename, const char *szConnect,
                                                const char *szSLV, const char *szSLVRoot, JET_DBID *pdbid, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_create_database(sesid, wf, pdbid, 0, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetCreateDatabaseWithStreamingW(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szConnect,
                                                const WCHAR *szSLV, const WCHAR *szSLVRoot, JET_DBID *pdbid, JET_GRBIT grbit)
{
    return esent_create_database(sesid, szFilename, pdbid, 0, grbit);
}

JET_ERR JET_API JetAttachDatabaseA(JET_SESID sesid, const char *szFilename, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_attach_database(sesid, wf, 0, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetAttachDatabaseW(JET_SESID sesid, const WCHAR *szFilename, JET_GRBIT grbit)
{
    return esent_attach_database(sesid, szFilename, 0, grbit);
}

JET_ERR JET_API JetAttachDatabase2A(JET_SESID sesid, const char *szFilename,
                                    unsigned long cpgDatabaseSizeMax, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_attach_database(sesid, wf, cpgDatabaseSizeMax, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetAttachDatabase2W(JET_SESID sesid, const WCHAR *szFilename,
                                    unsigned long cpgDatabaseSizeMax, JET_GRBIT grbit)
{
    return esent_attach_database(sesid, szFilename, cpgDatabaseSizeMax, grbit);
}

JET_ERR JET_API JetAttachDatabase3A(JET_SESID sesid, const char *szFilename,
                                    const JET_SETDBPARAM *rgsetdbparam, unsigned long csetdbparam, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_attach_database(sesid, wf, 0, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetAttachDatabase3W(JET_SESID sesid, const WCHAR *szFilename,
                                    const JET_SETDBPARAM *rgsetdbparam, unsigned long csetdbparam, JET_GRBIT grbit)
{
    return esent_attach_database(sesid, szFilename, 0, grbit);
}

JET_ERR JET_API JetAttachDatabaseWithStreamingA(JET_SESID sesid, const char *szFilename, const char *szSLV,
                                                const char *szSLVRoot, unsigned long cpgDatabaseSizeMax, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_attach_database(sesid, wf, cpgDatabaseSizeMax, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetAttachDatabaseWithStreamingW(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szSLV,
                                                const WCHAR *szSLVRoot, unsigned long cpgDatabaseSizeMax, JET_GRBIT grbit)
{
    return esent_attach_database(sesid, szFilename, cpgDatabaseSizeMax, grbit);
}

JET_ERR JET_API JetDetachDatabaseA(JET_SESID sesid, const char *szFilename)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_detach_database(sesid, wf, 0);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetDetachDatabaseW(JET_SESID sesid, const WCHAR *szFilename)
{
    return esent_detach_database(sesid, szFilename, 0);
}

JET_ERR JET_API JetDetachDatabase2A(JET_SESID sesid, const char *szFilename, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_detach_database(sesid, wf, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetDetachDatabase2W(JET_SESID sesid, const WCHAR *szFilename, JET_GRBIT grbit)
{
    return esent_detach_database(sesid, szFilename, grbit);
}

JET_ERR JET_API JetOpenDatabaseA(JET_SESID sesid, const char *szFilename, const char *szConnect,
                                 JET_DBID *pdbid, JET_GRBIT grbit)
{
    WCHAR *wf = esent_ansi_to_wide(szFilename);
    JET_ERR err = esent_open_database(sesid, wf, pdbid, grbit);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetOpenDatabaseW(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szConnect,
                                 JET_DBID *pdbid, JET_GRBIT grbit)
{
    return esent_open_database(sesid, szFilename, pdbid, grbit);
}

JET_ERR JET_API JetCloseDatabase(JET_SESID sesid, JET_DBID dbid, JET_GRBIT grbit)
{
    return esent_close_database(sesid, dbid, grbit);
}

JET_ERR JET_API JetGetDatabaseInfoA(JET_SESID sesid, JET_DBID dbid, void *pvResult,
                                    unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_database_info(sesid, dbid, pvResult, cbMax, InfoLevel, FALSE);
}

JET_ERR JET_API JetGetDatabaseInfoW(JET_SESID sesid, JET_DBID dbid, void *pvResult,
                                    unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_database_info(sesid, dbid, pvResult, cbMax, InfoLevel, TRUE);
}

JET_ERR JET_API JetGetDatabaseFileInfoA(const char *szDatabaseName, void *pvResult,
                                        unsigned long cbMax, unsigned long InfoLevel)
{
    WCHAR *wf = esent_ansi_to_wide(szDatabaseName);
    JET_ERR err = esent_get_database_file_info(wf, pvResult, cbMax, InfoLevel, FALSE);
    HeapFree(GetProcessHeap(), 0, wf);
    return err;
}

JET_ERR JET_API JetGetDatabaseFileInfoW(const WCHAR *szDatabaseName, void *pvResult,
                                        unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_database_file_info(szDatabaseName, pvResult, cbMax, InfoLevel, TRUE);
}

JET_ERR JET_API JetGrowDatabase(JET_SESID sesid, JET_DBID dbid, unsigned long cpg, unsigned long *pcpgReal)
{
    return esent_grow_database(sesid, dbid, cpg, pcpgReal);
}

JET_ERR JET_API JetResizeDatabase(JET_SESID sesid, JET_DBID dbid, unsigned long cpgDesired,
                                  unsigned long *pcpgActual, JET_GRBIT grbit)
{
    return esent_grow_database(sesid, dbid, cpgDesired, pcpgActual);
}

JET_ERR JET_API JetSetDatabaseSizeA(JET_SESID sesid, const char *szDatabaseName,
                                    unsigned long cpg, unsigned long *pcpgReal)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !szDatabaseName[0])
        return JET_errInvalidParameter;
    if (pcpgReal)
        *pcpgReal = cpg;
    return JET_errSuccess;
}

JET_ERR JET_API JetSetDatabaseSizeW(JET_SESID sesid, const WCHAR *szDatabaseName,
                                    unsigned long cpg, unsigned long *pcpgReal)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !szDatabaseName[0])
        return JET_errInvalidParameter;
    if (pcpgReal)
        *pcpgReal = cpg;
    return JET_errSuccess;
}

JET_ERR JET_API JetGetMaxDatabaseSize(JET_SESID sesid, JET_DBID dbid, unsigned long *pcpg, JET_GRBIT grbit)
{
    return esent_get_max_database_size(sesid, dbid, pcpg, grbit);
}

JET_ERR JET_API JetSetMaxDatabaseSize(JET_SESID sesid, JET_DBID dbid, unsigned long cpg, JET_GRBIT grbit)
{
    return esent_set_max_database_size(sesid, dbid, cpg, grbit);
}

/* =========================================================================
 * Tables, Columns, Indexes
 * ========================================================================= */

JET_ERR JET_API JetCreateTableA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                                unsigned long lPages, unsigned long lDensity, JET_TABLEID *ptableid)
{
    WCHAR *wn = esent_ansi_to_wide(szTableName);
    JET_ERR err = esent_create_table(sesid, dbid, wn, lPages, lDensity, ptableid);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetCreateTableW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                                unsigned long lPages, unsigned long lDensity, JET_TABLEID *ptableid)
{
    return esent_create_table(sesid, dbid, szTableName, lPages, lDensity, ptableid);
}

static JET_ERR create_table_col_idx_a(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE_A *ptc, BOOL has_cb);

JET_ERR JET_API JetAddColumnA(JET_SESID sesid, JET_TABLEID tableid, const char *szColumnName,
                              const JET_COLUMNDEF *pcolumndef, const void *pvDefault,
                              unsigned long cbDefault, JET_COLUMNID *pcolumnid);
JET_ERR JET_API JetAddColumnW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szColumnName,
                              const JET_COLUMNDEF *pcolumndef, const void *pvDefault,
                              unsigned long cbDefault, JET_COLUMNID *pcolumnid);
JET_ERR JET_API JetCreateIndexA(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName,
                                JET_GRBIT grbit, const char *szKey, unsigned long cbKey, unsigned long lDensity);
JET_ERR JET_API JetCreateIndexW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName,
                                JET_GRBIT grbit, const WCHAR *szKey, unsigned long cbKey, unsigned long lDensity);

static JET_ERR create_table_col_idx_a(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE_A *ptc, BOOL has_cb)
{
    JET_TABLEID tid = JET_tableidNil;
    JET_ERR err;
    unsigned long i, created = 0;

    if (!ptc || !ptc->szTableName)
        return JET_errInvalidParameter;

    err = JetCreateTableA(sesid, dbid, ptc->szTableName, ptc->ulPages, ptc->ulDensity, &tid);
    if (err != JET_errSuccess)
        return err;
    created = 1;

    for (i = 0; i < ptc->cColumns; i++)
    {
        JET_COLUMNCREATE_A *cc = &ptc->rgcolumncreate[i];
        JET_COLUMNDEF cd;
        memset(&cd, 0, sizeof(cd));
        cd.cbStruct = sizeof(cd);
        cd.coltyp = cc->coltyp;
        cd.cbMax = cc->cbMax;
        cd.cp = (unsigned short)cc->cp;
        cd.grbit = cc->grbit;
        cc->err = JetAddColumnA(sesid, tid, cc->szColumnName, &cd, cc->pvDefault, cc->cbDefault, &cc->columnid);
        if (cc->err != JET_errSuccess)
        {
            esent_close_table(sesid, tid);
            return cc->err;
        }
        created++;
    }

    for (i = 0; i < ptc->cIndexes; i++)
    {
        JET_INDEXCREATE_A *ic = &ptc->rgindexcreate[i];
        ic->err = JetCreateIndexA(sesid, tid, ic->szIndexName, ic->grbit, ic->szKey, ic->cbKey, ic->ulDensity);
        if (ic->err != JET_errSuccess)
        {
            esent_close_table(sesid, tid);
            return ic->err;
        }
        created++;
    }

    if (has_cb)
    {
        JET_TABLECREATE2_A *ptc2 = (JET_TABLECREATE2_A *)ptc;
        ptc2->tableid = tid;
        ptc2->cCreated = created;
    }
    else
    {
        ptc->tableid = tid;
        ptc->cCreated = created;
    }
    return JET_errSuccess;
}

static JET_ERR create_table_col_idx_w(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE_W *ptc, BOOL has_cb)
{
    JET_TABLEID tid = JET_tableidNil;
    JET_ERR err;
    unsigned long i, created = 0;

    if (!ptc || !ptc->szTableName)
        return JET_errInvalidParameter;

    err = JetCreateTableW(sesid, dbid, ptc->szTableName, ptc->ulPages, ptc->ulDensity, &tid);
    if (err != JET_errSuccess)
        return err;
    created = 1;

    for (i = 0; i < ptc->cColumns; i++)
    {
        JET_COLUMNCREATE_W *cc = &ptc->rgcolumncreate[i];
        JET_COLUMNDEF cd;
        memset(&cd, 0, sizeof(cd));
        cd.cbStruct = sizeof(cd);
        cd.coltyp = cc->coltyp;
        cd.cbMax = cc->cbMax;
        cd.cp = (unsigned short)cc->cp;
        cd.grbit = cc->grbit;
        cc->err = JetAddColumnW(sesid, tid, cc->szColumnName, &cd, cc->pvDefault, cc->cbDefault, &cc->columnid);
        if (cc->err != JET_errSuccess)
        {
            esent_close_table(sesid, tid);
            return cc->err;
        }
        created++;
    }

    for (i = 0; i < ptc->cIndexes; i++)
    {
        JET_INDEXCREATE_W *ic = &ptc->rgindexcreate[i];
        ic->err = JetCreateIndexW(sesid, tid, ic->szIndexName, ic->grbit, ic->szKey, ic->cbKey, ic->ulDensity);
        if (ic->err != JET_errSuccess)
        {
            esent_close_table(sesid, tid);
            return ic->err;
        }
        created++;
    }

    if (has_cb)
    {
        JET_TABLECREATE2_W *ptc2 = (JET_TABLECREATE2_W *)ptc;
        ptc2->tableid = tid;
        ptc2->cCreated = created;
    }
    else
    {
        ptc->tableid = tid;
        ptc->cCreated = created;
    }
    return JET_errSuccess;
}

JET_ERR JET_API JetCreateTableColumnIndexA(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE_A *ptablecreate)
{
    return create_table_col_idx_a(sesid, dbid, ptablecreate, FALSE);
}

JET_ERR JET_API JetCreateTableColumnIndexW(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE_W *ptablecreate)
{
    return create_table_col_idx_w(sesid, dbid, ptablecreate, FALSE);
}

JET_ERR JET_API JetCreateTableColumnIndex2A(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_A *ptablecreate)
{
    return create_table_col_idx_a(sesid, dbid, (JET_TABLECREATE_A *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex2W(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_W *ptablecreate)
{
    return create_table_col_idx_w(sesid, dbid, (JET_TABLECREATE_W *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex3A(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_A *ptablecreate)
{
    return create_table_col_idx_a(sesid, dbid, (JET_TABLECREATE_A *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex3W(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_W *ptablecreate)
{
    return create_table_col_idx_w(sesid, dbid, (JET_TABLECREATE_W *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex4A(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_A *ptablecreate)
{
    return create_table_col_idx_a(sesid, dbid, (JET_TABLECREATE_A *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex4W(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_W *ptablecreate)
{
    return create_table_col_idx_w(sesid, dbid, (JET_TABLECREATE_W *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex5A(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_A *ptablecreate)
{
    return create_table_col_idx_a(sesid, dbid, (JET_TABLECREATE_A *)ptablecreate, TRUE);
}

JET_ERR JET_API JetCreateTableColumnIndex5W(JET_SESID sesid, JET_DBID dbid, JET_TABLECREATE2_W *ptablecreate)
{
    return create_table_col_idx_w(sesid, dbid, (JET_TABLECREATE_W *)ptablecreate, TRUE);
}

JET_ERR JET_API JetOpenTableA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                              const void *pvParameters, unsigned long cbParameters,
                              JET_GRBIT grbit, JET_TABLEID *ptableid)
{
    WCHAR *wn = esent_ansi_to_wide(szTableName);
    JET_ERR err = esent_open_table(sesid, dbid, wn, pvParameters, cbParameters, grbit, ptableid);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetOpenTableW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                              const void *pvParameters, unsigned long cbParameters,
                              JET_GRBIT grbit, JET_TABLEID *ptableid)
{
    return esent_open_table(sesid, dbid, szTableName, pvParameters, cbParameters, grbit, ptableid);
}

JET_ERR JET_API JetCloseTable(JET_SESID sesid, JET_TABLEID tableid)
{
    return esent_close_table(sesid, tableid);
}

JET_ERR JET_API JetDeleteTableA(JET_SESID sesid, JET_DBID dbid, const char *szTableName)
{
    WCHAR *wn = esent_ansi_to_wide(szTableName);
    JET_ERR err = esent_delete_table(sesid, dbid, wn, 0);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetDeleteTableW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName)
{
    return esent_delete_table(sesid, dbid, szTableName, 0);
}

JET_ERR JET_API JetDeleteTable2A(JET_SESID sesid, JET_DBID dbid, const char *szTableName, JET_GRBIT grbit)
{
    WCHAR *wn = esent_ansi_to_wide(szTableName);
    JET_ERR err = esent_delete_table(sesid, dbid, wn, grbit);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetDeleteTable2W(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName, JET_GRBIT grbit)
{
    return esent_delete_table(sesid, dbid, szTableName, grbit);
}

JET_ERR JET_API JetRenameTableA(JET_SESID sesid, JET_DBID dbid, const char *szName, const char *szNameNew)
{
    WCHAR *wo = esent_ansi_to_wide(szName);
    WCHAR *wn = esent_ansi_to_wide(szNameNew);
    JET_ERR err = esent_rename_table(sesid, dbid, wo, wn);
    HeapFree(GetProcessHeap(), 0, wo);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetRenameTableW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szName, const WCHAR *szNameNew)
{
    return esent_rename_table(sesid, dbid, szName, szNameNew);
}

JET_ERR JET_API JetDupCursor(JET_SESID sesid, JET_TABLEID tableid, JET_TABLEID *ptableid, JET_GRBIT grbit)
{
    return esent_dup_cursor(sesid, tableid, ptableid, grbit);
}

JET_ERR JET_API JetOpenTempTable(JET_SESID sesid, const JET_COLUMNDEF *prgcolumndef, unsigned long ccolumn,
                                 JET_GRBIT grbit, JET_TABLEID *ptableid, JET_COLUMNID *prgcolumnid)
{
    return esent_open_temp_table(sesid, prgcolumndef, ccolumn, grbit, ptableid, prgcolumnid);
}

JET_ERR JET_API JetOpenTempTable2(JET_SESID sesid, const JET_COLUMNDEF *prgcolumndef, unsigned long ccolumn,
                                  unsigned long lcid, JET_GRBIT grbit, JET_TABLEID *ptableid, JET_COLUMNID *prgcolumnid)
{
    return esent_open_temp_table(sesid, prgcolumndef, ccolumn, grbit, ptableid, prgcolumnid);
}

JET_ERR JET_API JetOpenTempTable3(JET_SESID sesid, const JET_COLUMNDEF *prgcolumndef, unsigned long ccolumn,
                                  JET_UNICODEINDEX *pidxunicode, JET_GRBIT grbit,
                                  JET_TABLEID *ptableid, JET_COLUMNID *prgcolumnid)
{
    return esent_open_temp_table(sesid, prgcolumndef, ccolumn, grbit, ptableid, prgcolumnid);
}

JET_ERR JET_API JetOpenTemporaryTable(JET_SESID sesid, JET_OPENTEMPORARYTABLE *popentemporarytable)
{
    if (!popentemporarytable || popentemporarytable->cbStruct < sizeof(JET_OPENTEMPORARYTABLE))
        return JET_errInvalidParameter;
    return esent_open_temp_table(sesid, popentemporarytable->prgcolumndef, popentemporarytable->ccolumn,
                                 popentemporarytable->grbit, &popentemporarytable->tableid,
                                 popentemporarytable->prgcolumnid);
}

JET_ERR JET_API JetOpenTemporaryTable2(JET_SESID sesid, JET_OPENTEMPORARYTABLE *popentemporarytable)
{
    if (!popentemporarytable || popentemporarytable->cbStruct < sizeof(JET_OPENTEMPORARYTABLE))
        return JET_errInvalidParameter;
    return esent_open_temp_table(sesid, popentemporarytable->prgcolumndef, popentemporarytable->ccolumn,
                                 popentemporarytable->grbit, &popentemporarytable->tableid,
                                 popentemporarytable->prgcolumnid);
}

JET_ERR JET_API JetAddColumnA(JET_SESID sesid, JET_TABLEID tableid, const char *szColumnName,
                              const JET_COLUMNDEF *pcolumndef, const void *pvDefault,
                              unsigned long cbDefault, JET_COLUMNID *pcolumnid)
{
    WCHAR *wn = esent_ansi_to_wide(szColumnName);
    JET_ERR err = esent_add_column(sesid, tableid, wn, pcolumndef, pvDefault, cbDefault, pcolumnid);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetAddColumnW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szColumnName,
                              const JET_COLUMNDEF *pcolumndef, const void *pvDefault,
                              unsigned long cbDefault, JET_COLUMNID *pcolumnid)
{
    return esent_add_column(sesid, tableid, szColumnName, pcolumndef, pvDefault, cbDefault, pcolumnid);
}

JET_ERR JET_API JetDeleteColumnA(JET_SESID sesid, JET_TABLEID tableid, const char *szColumnName)
{
    WCHAR *wn = esent_ansi_to_wide(szColumnName);
    JET_ERR err = esent_delete_column(sesid, tableid, wn, 0);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetDeleteColumnW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szColumnName)
{
    return esent_delete_column(sesid, tableid, szColumnName, 0);
}

JET_ERR JET_API JetDeleteColumn2A(JET_SESID sesid, JET_TABLEID tableid, const char *szColumnName, JET_GRBIT grbit)
{
    WCHAR *wn = esent_ansi_to_wide(szColumnName);
    JET_ERR err = esent_delete_column(sesid, tableid, wn, grbit);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetDeleteColumn2W(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szColumnName, JET_GRBIT grbit)
{
    return esent_delete_column(sesid, tableid, szColumnName, grbit);
}

JET_ERR JET_API JetRenameColumnA(JET_SESID sesid, JET_TABLEID tableid, const char *szName,
                                 const char *szNameNew, JET_GRBIT grbit)
{
    WCHAR *wo = esent_ansi_to_wide(szName);
    WCHAR *wn = esent_ansi_to_wide(szNameNew);
    JET_ERR err = esent_rename_column(sesid, tableid, wo, wn, grbit);
    HeapFree(GetProcessHeap(), 0, wo);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetRenameColumnW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szName,
                                 const WCHAR *szNameNew, JET_GRBIT grbit)
{
    return esent_rename_column(sesid, tableid, szName, szNameNew, grbit);
}

JET_ERR JET_API JetSetColumnDefaultValueA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                                          const char *szColumnName, const void *pvData,
                                          unsigned long cbData, JET_GRBIT grbit)
{
    WCHAR *wt = esent_ansi_to_wide(szTableName);
    WCHAR *wc = esent_ansi_to_wide(szColumnName);
    JET_ERR err = esent_set_column_default(sesid, dbid, wt, wc, pvData, cbData, grbit);
    HeapFree(GetProcessHeap(), 0, wt);
    HeapFree(GetProcessHeap(), 0, wc);
    return err;
}

JET_ERR JET_API JetSetColumnDefaultValueW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                                          const WCHAR *szColumnName, const void *pvData,
                                          unsigned long cbData, JET_GRBIT grbit)
{
    return esent_set_column_default(sesid, dbid, szTableName, szColumnName, pvData, cbData, grbit);
}

JET_ERR JET_API JetGetTableColumnInfoA(JET_SESID sesid, JET_TABLEID tableid, const char *szColumnName,
                                       void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (InfoLevel == JET_ColInfoByColid)
        return esent_get_table_column_info(sesid, tableid, NULL, (const JET_COLUMNID *)szColumnName,
                                           pvResult, cbMax, InfoLevel, FALSE);
    {
        WCHAR *wc = esent_ansi_to_wide(szColumnName);
        JET_ERR err = esent_get_table_column_info(sesid, tableid, wc, NULL, pvResult, cbMax, InfoLevel, FALSE);
        HeapFree(GetProcessHeap(), 0, wc);
        return err;
    }
}

JET_ERR JET_API JetGetTableColumnInfoW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szColumnName,
                                       void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (InfoLevel == JET_ColInfoByColid)
        return esent_get_table_column_info(sesid, tableid, NULL, (const JET_COLUMNID *)szColumnName,
                                           pvResult, cbMax, InfoLevel, TRUE);
    return esent_get_table_column_info(sesid, tableid, szColumnName, NULL, pvResult, cbMax, InfoLevel, TRUE);
}

JET_ERR JET_API JetGetColumnInfoA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                                  const char *szColumnName, void *pvResult, unsigned long cbMax,
                                  unsigned long InfoLevel)
{
    WCHAR *wt = esent_ansi_to_wide(szTableName);
    WCHAR *wc = esent_ansi_to_wide(szColumnName);
    JET_ERR err = esent_get_column_info(sesid, dbid, wt, wc, pvResult, cbMax, InfoLevel, FALSE);
    HeapFree(GetProcessHeap(), 0, wt);
    HeapFree(GetProcessHeap(), 0, wc);
    return err;
}

JET_ERR JET_API JetGetColumnInfoW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                                  const WCHAR *szColumnName, void *pvResult, unsigned long cbMax,
                                  unsigned long InfoLevel)
{
    return esent_get_column_info(sesid, dbid, szTableName, szColumnName, pvResult, cbMax, InfoLevel, TRUE);
}

JET_ERR JET_API JetCreateIndexA(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName,
                                JET_GRBIT grbit, const char *szKey, unsigned long cbKey, unsigned long lDensity)
{
    WCHAR *wn = esent_ansi_to_wide(szIndexName);
    unsigned long wchars = 0;
    WCHAR *wk = convert_multisz_a_to_w(szKey, cbKey, &wchars);
    JET_ERR err = esent_create_index(sesid, tableid, wn, grbit, wk, wchars, lDensity);
    HeapFree(GetProcessHeap(), 0, wn);
    HeapFree(GetProcessHeap(), 0, wk);
    return err;
}

JET_ERR JET_API JetCreateIndexW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName,
                                JET_GRBIT grbit, const WCHAR *szKey, unsigned long cbKey, unsigned long lDensity)
{
    return esent_create_index(sesid, tableid, szIndexName, grbit, szKey, cbKey / sizeof(WCHAR), lDensity);
}

JET_ERR JET_API JetCreateIndex2A(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_A *pindexcreate, unsigned long cIndexCreate)
{
    unsigned long i;

    if (cIndexCreate > 0 && !pindexcreate)
        return JET_errInvalidParameter;
    for (i = 0; i < cIndexCreate; i++)
    {
        pindexcreate[i].err = JetCreateIndexA(sesid, tableid, pindexcreate[i].szIndexName,
                                              pindexcreate[i].grbit, pindexcreate[i].szKey,
                                              pindexcreate[i].cbKey, pindexcreate[i].ulDensity);
        if (pindexcreate[i].err != JET_errSuccess)
            return pindexcreate[i].err;
    }
    return JET_errSuccess;
}

JET_ERR JET_API JetCreateIndex2W(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_W *pindexcreate, unsigned long cIndexCreate)
{
    unsigned long i;

    if (cIndexCreate > 0 && !pindexcreate)
        return JET_errInvalidParameter;
    for (i = 0; i < cIndexCreate; i++)
    {
        pindexcreate[i].err = JetCreateIndexW(sesid, tableid, pindexcreate[i].szIndexName,
                                              pindexcreate[i].grbit, pindexcreate[i].szKey,
                                              pindexcreate[i].cbKey, pindexcreate[i].ulDensity);
        if (pindexcreate[i].err != JET_errSuccess)
            return pindexcreate[i].err;
    }
    return JET_errSuccess;
}

JET_ERR JET_API JetCreateIndex3A(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_A *pindexcreate, unsigned long cIndexCreate)
{
    return JetCreateIndex2A(sesid, tableid, pindexcreate, cIndexCreate);
}

JET_ERR JET_API JetCreateIndex3W(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_W *pindexcreate, unsigned long cIndexCreate)
{
    return JetCreateIndex2W(sesid, tableid, pindexcreate, cIndexCreate);
}

JET_ERR JET_API JetCreateIndex4A(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_A *pindexcreate, unsigned long cIndexCreate)
{
    return JetCreateIndex2A(sesid, tableid, pindexcreate, cIndexCreate);
}

JET_ERR JET_API JetCreateIndex4W(JET_SESID sesid, JET_TABLEID tableid,
                                 JET_INDEXCREATE_W *pindexcreate, unsigned long cIndexCreate)
{
    return JetCreateIndex2W(sesid, tableid, pindexcreate, cIndexCreate);
}

JET_ERR JET_API JetDeleteIndexA(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName)
{
    WCHAR *wn = esent_ansi_to_wide(szIndexName);
    JET_ERR err = esent_delete_index(sesid, tableid, wn);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetDeleteIndexW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName)
{
    return esent_delete_index(sesid, tableid, szIndexName);
}

JET_ERR JET_API JetGetCurrentIndexA(JET_SESID sesid, JET_TABLEID tableid, char *szIndexName, unsigned long cchIndexName)
{
    return esent_get_current_index(sesid, tableid, szIndexName, cchIndexName, FALSE);
}

JET_ERR JET_API JetGetCurrentIndexW(JET_SESID sesid, JET_TABLEID tableid, WCHAR *szIndexName, unsigned long cbIndexName)
{
    return esent_get_current_index(sesid, tableid, szIndexName, cbIndexName, TRUE);
}

JET_ERR JET_API JetSetCurrentIndexA(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName)
{
    WCHAR *wn = esent_ansi_to_wide(szIndexName);
    JET_ERR err = esent_set_current_index(sesid, tableid, wn, 0);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetSetCurrentIndexW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName)
{
    return esent_set_current_index(sesid, tableid, szIndexName, 0);
}

JET_ERR JET_API JetSetCurrentIndex2A(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName, JET_GRBIT grbit)
{
    WCHAR *wn = esent_ansi_to_wide(szIndexName);
    JET_ERR err = esent_set_current_index(sesid, tableid, wn, grbit);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetSetCurrentIndex2W(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName, JET_GRBIT grbit)
{
    return esent_set_current_index(sesid, tableid, szIndexName, grbit);
}

JET_ERR JET_API JetSetCurrentIndex3A(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName,
                                     JET_GRBIT grbit, unsigned long itagSequence)
{
    return JetSetCurrentIndex2A(sesid, tableid, szIndexName, grbit);
}

JET_ERR JET_API JetSetCurrentIndex3W(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName,
                                     JET_GRBIT grbit, unsigned long itagSequence)
{
    return JetSetCurrentIndex2W(sesid, tableid, szIndexName, grbit);
}

JET_ERR JET_API JetSetCurrentIndex4A(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName,
                                     void *pindexid, JET_GRBIT grbit, unsigned long itagSequence)
{
    return JetSetCurrentIndex2A(sesid, tableid, szIndexName, grbit);
}

JET_ERR JET_API JetSetCurrentIndex4W(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName,
                                     void *pindexid, JET_GRBIT grbit, unsigned long itagSequence)
{
    return JetSetCurrentIndex2W(sesid, tableid, szIndexName, grbit);
}

JET_ERR JET_API JetGetTableIndexInfoA(JET_SESID sesid, JET_TABLEID tableid, const char *szIndexName,
                                      void *pvResult, unsigned long cbResult, unsigned long InfoLevel)
{
    WCHAR *wn = esent_ansi_to_wide(szIndexName);
    JET_ERR err = esent_get_table_index_info(sesid, tableid, wn, pvResult, cbResult, InfoLevel, FALSE);
    HeapFree(GetProcessHeap(), 0, wn);
    return err;
}

JET_ERR JET_API JetGetTableIndexInfoW(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *szIndexName,
                                      void *pvResult, unsigned long cbResult, unsigned long InfoLevel)
{
    return esent_get_table_index_info(sesid, tableid, szIndexName, pvResult, cbResult, InfoLevel, TRUE);
}

JET_ERR JET_API JetGetIndexInfoA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                                 const char *szIndexName, void *pvResult, unsigned long cbResult,
                                 unsigned long InfoLevel)
{
    WCHAR *wt = esent_ansi_to_wide(szTableName);
    WCHAR *wi = esent_ansi_to_wide(szIndexName);
    JET_ERR err = esent_get_index_info(sesid, dbid, wt, wi, pvResult, cbResult, InfoLevel, FALSE);
    HeapFree(GetProcessHeap(), 0, wt);
    HeapFree(GetProcessHeap(), 0, wi);
    return err;
}

JET_ERR JET_API JetGetIndexInfoW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                                 const WCHAR *szIndexName, void *pvResult, unsigned long cbResult,
                                 unsigned long InfoLevel)
{
    return esent_get_index_info(sesid, dbid, szTableName, szIndexName, pvResult, cbResult, InfoLevel, TRUE);
}

JET_ERR JET_API JetGetTableInfoA(JET_SESID sesid, JET_TABLEID tableid, void *pvResult,
                                 unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_table_info(sesid, tableid, pvResult, cbMax, InfoLevel, FALSE);
}

JET_ERR JET_API JetGetTableInfoW(JET_SESID sesid, JET_TABLEID tableid, void *pvResult,
                                 unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_table_info(sesid, tableid, pvResult, cbMax, InfoLevel, TRUE);
}

JET_ERR JET_API JetSetTableInfoA(JET_SESID sesid, JET_TABLEID tableid, void *pvParam,
                                 unsigned long cbParam, unsigned long InfoLevel)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (cbParam > 0 && !pvParam)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetGetObjectInfoA(JET_SESID sesid, JET_DBID dbid, JET_OBJTYP objtyp,
                                  const char *szContainerName, const char *szObjectName,
                                  void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    WCHAR *wc = esent_ansi_to_wide(szContainerName);
    WCHAR *wo = esent_ansi_to_wide(szObjectName);
    JET_ERR err = esent_get_object_info(sesid, dbid, objtyp, wc, wo, pvResult, cbMax, InfoLevel, FALSE);
    HeapFree(GetProcessHeap(), 0, wc);
    HeapFree(GetProcessHeap(), 0, wo);
    return err;
}

JET_ERR JET_API JetGetObjectInfoW(JET_SESID sesid, JET_DBID dbid, JET_OBJTYP objtyp,
                                  const WCHAR *szContainerName, const WCHAR *szObjectName,
                                  void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    return esent_get_object_info(sesid, dbid, objtyp, szContainerName, szObjectName, pvResult, cbMax, InfoLevel, TRUE);
}

/* =========================================================================
 * Records & Navigation
 * ========================================================================= */

JET_ERR JET_API JetPrepareUpdate(JET_SESID sesid, JET_TABLEID tableid, unsigned long prep)
{
    return esent_prepare_update(sesid, tableid, prep);
}

JET_ERR JET_API JetSetColumn(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID columnid,
                             const void *pvData, unsigned long cbData, JET_GRBIT grbit, JET_SETINFO *psetinfo)
{
    return esent_set_column(sesid, tableid, columnid, pvData, cbData, grbit, psetinfo);
}

JET_ERR JET_API JetSetColumns(JET_SESID sesid, JET_TABLEID tableid, JET_SETCOLUMN *psetcolumn, unsigned long csetcolumn)
{
    unsigned long i;
    JET_ERR first_err = JET_errSuccess;

    if (csetcolumn > 0 && !psetcolumn)
        return JET_errInvalidParameter;

    for (i = 0; i < csetcolumn; i++)
    {
        JET_SETINFO si;
        si.cbStruct = sizeof(si);
        si.ibLongValue = psetcolumn[i].ibLongValue;
        si.itagSequence = psetcolumn[i].itagSequence;
        psetcolumn[i].err = esent_set_column(sesid, tableid, psetcolumn[i].columnid,
                                             psetcolumn[i].pvData, psetcolumn[i].cbData,
                                             psetcolumn[i].grbit, &si);
        if (psetcolumn[i].err < 0 && first_err == JET_errSuccess)
            first_err = psetcolumn[i].err;
    }
    return first_err;
}

JET_ERR JET_API JetRetrieveColumn(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID columnid,
                                  void *pvData, unsigned long cbData, unsigned long *pcbActual,
                                  JET_GRBIT grbit, JET_RETINFO *pretinfo)
{
    return esent_retrieve_column(sesid, tableid, columnid, pvData, cbData, pcbActual, grbit, pretinfo);
}

JET_ERR JET_API JetRetrieveColumns(JET_SESID sesid, JET_TABLEID tableid,
                                   JET_RETRIEVECOLUMN *pretrievecolumn, unsigned long cretrievecolumn)
{
    unsigned long i;
    JET_ERR first_err = JET_errSuccess;

    if (cretrievecolumn > 0 && !pretrievecolumn)
        return JET_errInvalidParameter;

    for (i = 0; i < cretrievecolumn; i++)
    {
        JET_RETINFO ri;
        ri.cbStruct = sizeof(ri);
        ri.ibLongValue = pretrievecolumn[i].ibLongValue;
        ri.itagSequence = pretrievecolumn[i].itagSequence;
        ri.columnidNextTagged = 0;
        pretrievecolumn[i].err = esent_retrieve_column(sesid, tableid, pretrievecolumn[i].columnid,
                                                       pretrievecolumn[i].pvData, pretrievecolumn[i].cbData,
                                                       &pretrievecolumn[i].cbActual, pretrievecolumn[i].grbit, &ri);
        pretrievecolumn[i].columnidNextTagged = ri.columnidNextTagged;
        if (pretrievecolumn[i].err != JET_errSuccess && first_err == JET_errSuccess)
            first_err = pretrievecolumn[i].err;
    }
    return first_err;
}

JET_ERR JET_API JetEnumerateColumns(JET_SESID sesid, JET_TABLEID tableid, unsigned long cEnumColumnId,
                                    JET_ENUMCOLUMNID *rgEnumColumnId, unsigned long *pcEnumColumn,
                                    JET_ENUMCOLUMN **prgEnumColumn, JET_PFNREALLOC pfnRealloc,
                                    void *pvReallocContext, unsigned long cbDataMost, JET_GRBIT grbit)
{
    JET_ERR err;
    unsigned long i;
    JET_ENUMCOLUMN *out_arr;

    if (!pcEnumColumn || !prgEnumColumn || !pfnRealloc)
        return JET_errInvalidParameter;

    err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;

    *pcEnumColumn = 0;
    *prgEnumColumn = NULL;

    if (cEnumColumnId == 0 || !rgEnumColumnId)
        return JET_errSuccess;

    out_arr = pfnRealloc(pvReallocContext, NULL, cEnumColumnId * sizeof(*out_arr));
    if (!out_arr)
        return JET_errOutOfMemory;
    memset(out_arr, 0, cEnumColumnId * sizeof(*out_arr));

    for (i = 0; i < cEnumColumnId; i++)
    {
        unsigned long actual = 0;
        JET_ERR rerr;
        out_arr[i].columnid = rgEnumColumnId[i].columnid;
        rerr = esent_retrieve_column(sesid, tableid, rgEnumColumnId[i].columnid, NULL, 0, &actual, grbit, NULL);
        if (rerr == JET_wrnColumnNull)
        {
            out_arr[i].err = JET_wrnColumnNull;
        }
        else if (rerr >= 0)
        {
            unsigned long alloc_len = (cbDataMost && actual > cbDataMost) ? cbDataMost : actual;
            void *buf = alloc_len ? pfnRealloc(pvReallocContext, NULL, alloc_len) : NULL;
            if (alloc_len && buf)
                esent_retrieve_column(sesid, tableid, rgEnumColumnId[i].columnid, buf, alloc_len, &actual, grbit, NULL);
            out_arr[i].err = JET_errSuccess;
            out_arr[i].cbData = alloc_len;
            out_arr[i].pvData = buf;
        }
        else
        {
            out_arr[i].err = rerr;
        }
    }

    *pcEnumColumn = cEnumColumnId;
    *prgEnumColumn = out_arr;
    return JET_errSuccess;
}

JET_ERR JET_API JetUpdate(JET_SESID sesid, JET_TABLEID tableid, void *pvBookmark,
                          unsigned long cbBookmark, unsigned long *pcbActual)
{
    return esent_update(sesid, tableid, pvBookmark, cbBookmark, pcbActual, 0);
}

JET_ERR JET_API JetUpdate2(JET_SESID sesid, JET_TABLEID tableid, void *pvBookmark,
                           unsigned long cbBookmark, unsigned long *pcbActual, JET_GRBIT grbit)
{
    return esent_update(sesid, tableid, pvBookmark, cbBookmark, pcbActual, grbit);
}

JET_ERR JET_API JetDelete(JET_SESID sesid, JET_TABLEID tableid)
{
    return esent_delete(sesid, tableid);
}

JET_ERR JET_API JetEscrowUpdate(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID columnid,
                                void *pv, unsigned long cbMax, void *pvOld, unsigned long cbOldMax,
                                unsigned long *pcbOldActual, JET_GRBIT grbit)
{
    return esent_escrow_update(sesid, tableid, columnid, pv, cbMax, pvOld, cbOldMax, pcbOldActual, grbit);
}

JET_ERR JET_API JetMove(JET_SESID sesid, JET_TABLEID tableid, long cRow, JET_GRBIT grbit)
{
    return esent_move(sesid, tableid, cRow, grbit);
}

JET_ERR JET_API JetMakeKey(JET_SESID sesid, JET_TABLEID tableid, const void *pvData,
                           unsigned long cbData, JET_GRBIT grbit)
{
    return esent_make_key(sesid, tableid, pvData, cbData, grbit);
}

JET_ERR JET_API JetSeek(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    return esent_seek(sesid, tableid, grbit);
}

JET_ERR JET_API JetSetIndexRange(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    return esent_set_index_range(sesid, tableid, grbit);
}

JET_ERR JET_API JetRetrieveKey(JET_SESID sesid, JET_TABLEID tableid, void *pvData,
                               unsigned long cbMax, unsigned long *pcbActual, JET_GRBIT grbit)
{
    return esent_retrieve_key(sesid, tableid, pvData, cbMax, pcbActual, grbit);
}

JET_ERR JET_API JetGetBookmark(JET_SESID sesid, JET_TABLEID tableid, void *pvBookmark,
                               unsigned long cbMax, unsigned long *pcbActual)
{
    return esent_get_bookmark(sesid, tableid, pvBookmark, cbMax, pcbActual);
}

JET_ERR JET_API JetGotoBookmark(JET_SESID sesid, JET_TABLEID tableid, void *pvBookmark, unsigned long cbBookmark)
{
    return esent_goto_bookmark(sesid, tableid, pvBookmark, cbBookmark);
}

JET_ERR JET_API JetGetSecondaryIndexBookmark(JET_SESID sesid, JET_TABLEID tableid, void *pvSecondaryKey,
                                             unsigned long cbSecondaryKeyMax, unsigned long *pcbSecondaryKeyActual,
                                             void *pvPrimaryBookmark, unsigned long cbPrimaryBookmarkMax,
                                             unsigned long *pcbPrimaryBookmarkActual, JET_GRBIT grbit)
{
    JET_ERR err = esent_get_bookmark(sesid, tableid, pvPrimaryBookmark, cbPrimaryBookmarkMax, pcbPrimaryBookmarkActual);
    if (err != JET_errSuccess)
        return err;
    if (pcbSecondaryKeyActual)
        *pcbSecondaryKeyActual = 0;
    return JET_errSuccess;
}

JET_ERR JET_API JetGotoSecondaryIndexBookmark(JET_SESID sesid, JET_TABLEID tableid, void *pvSecondaryKey,
                                              unsigned long cbSecondaryKey, void *pvPrimaryBookmark,
                                              unsigned long cbPrimaryBookmark, JET_GRBIT grbit)
{
    return esent_goto_bookmark(sesid, tableid, pvPrimaryBookmark, cbPrimaryBookmark);
}

JET_ERR JET_API JetGetRecordPosition(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos, unsigned long cbRecpos)
{
    return esent_get_record_position(sesid, tableid, precpos, cbRecpos);
}

JET_ERR JET_API JetGotoPosition(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos)
{
    return esent_goto_position(sesid, tableid, precpos);
}

JET_ERR JET_API JetIndexRecordCount(JET_SESID sesid, JET_TABLEID tableid, unsigned long *pcrec, unsigned long crecMax)
{
    unsigned __int64 cnt = 0;
    JET_ERR err;

    if (!pcrec)
        return JET_errInvalidParameter;
    err = esent_index_record_count(sesid, tableid, &cnt, crecMax);
    if (err == JET_errSuccess)
        *pcrec = (unsigned long)cnt;
    return err;
}

JET_ERR JET_API JetIndexRecordCount2(JET_SESID sesid, JET_TABLEID tableid,
                                     unsigned __int64 *pcrec, unsigned __int64 crecMax)
{
    return esent_index_record_count(sesid, tableid, pcrec, crecMax);
}

JET_ERR JET_API JetGetRecordSize(JET_SESID sesid, JET_TABLEID tableid, JET_RECSIZE *precsize, JET_GRBIT grbit)
{
    JET_RECSIZE2 rs2;
    JET_ERR err;

    if (!precsize)
        return JET_errInvalidParameter;
    err = esent_get_record_size(sesid, tableid, &rs2, grbit);
    if (err == JET_errSuccess)
        memcpy(precsize, &rs2, sizeof(*precsize));
    return err;
}

JET_ERR JET_API JetGetRecordSize2(JET_SESID sesid, JET_TABLEID tableid, JET_RECSIZE2 *precsize, JET_GRBIT grbit)
{
    return esent_get_record_size(sesid, tableid, precsize, grbit);
}

JET_ERR JET_API JetGetRecordSize3(JET_SESID sesid, JET_TABLEID tableid, JET_RECSIZE2 *precsize, JET_GRBIT grbit)
{
    return esent_get_record_size(sesid, tableid, precsize, grbit);
}

JET_ERR JET_API JetSetLS(JET_SESID sesid, JET_TABLEID tableid, JET_LS ls, JET_GRBIT grbit)
{
    return esent_set_ls(sesid, tableid, ls, grbit);
}

JET_ERR JET_API JetGetLS(JET_SESID sesid, JET_TABLEID tableid, JET_LS *pls, JET_GRBIT grbit)
{
    return esent_get_ls(sesid, tableid, pls, grbit);
}

JET_ERR JET_API JetGetCursorInfo(JET_SESID sesid, JET_TABLEID tableid, void *pvResult,
                                 unsigned long cbMax, unsigned long InfoLevel)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pvResult && cbMax > 0)
        memset(pvResult, 0, cbMax);
    return JET_errSuccess;
}

JET_ERR JET_API JetGetLock(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetSetTableSequential(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetResetTableSequential(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetComputeStats(JET_SESID sesid, JET_TABLEID tableid)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetIntersectIndexes(JET_SESID sesid, JET_INDEXRANGE *rgindexrange, unsigned long cindexrange,
                                    JET_RECORDLIST *precordlist, JET_GRBIT grbit)
{
    JET_ERR err;
    JET_COLUMNDEF cd;
    JET_COLUMNID cid;
    JET_TABLEID ttid;

    if (!rgindexrange || cindexrange == 0 || !precordlist)
        return JET_errInvalidParameter;

    err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;

    memset(&cd, 0, sizeof(cd));
    cd.cbStruct = sizeof(cd);
    cd.coltyp = JET_coltypBinary;
    cd.cbMax = JET_cbBookmarkMost;
    err = esent_open_temp_table(sesid, &cd, 1, 0, &ttid, &cid);
    if (err != JET_errSuccess)
        return err;

    memset(precordlist, 0, sizeof(*precordlist));
    precordlist->cbStruct = sizeof(*precordlist);
    precordlist->tableid = ttid;
    precordlist->cRecord = 0;
    precordlist->columnidBookmark = cid;
    return JET_errSuccess;
}

/* =========================================================================
 * Backup, Restore, External Backup, OS Snapshot, RBS, Logging, Maintenance
 * ========================================================================= */

JET_ERR JET_API JetBackupA(const char *szBackupPath, JET_GRBIT grbit, JET_PFNSTATUS pfnStatus)
{
    if (!szBackupPath || !szBackupPath[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetBackupW(const WCHAR *szBackupPath, JET_GRBIT grbit, JET_PFNSTATUS pfnStatus)
{
    if (!szBackupPath || !szBackupPath[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetBackupInstanceA(JET_INSTANCE instance, const char *szBackupPath,
                                   JET_GRBIT grbit, JET_PFNSTATUS pfnStatus)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!szBackupPath || !szBackupPath[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetBackupInstanceW(JET_INSTANCE instance, const WCHAR *szBackupPath,
                                   JET_GRBIT grbit, JET_PFNSTATUS pfnStatus)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!szBackupPath || !szBackupPath[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetStopBackup(void)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetStopBackupInstance(JET_INSTANCE instance)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetBeginExternalBackup(JET_GRBIT grbit)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetBeginExternalBackupInstance(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEndExternalBackup(void)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetEndExternalBackupInstance(JET_INSTANCE instance)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEndExternalBackupInstance2(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetBeginSurrogateBackup(JET_INSTANCE instance, unsigned long lgenFirst,
                                        unsigned long lgenLast, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEndSurrogateBackup(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetRestoreA(const char *sz, JET_PFNSTATUS pfn)
{
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRestoreW(const WCHAR *sz, JET_PFNSTATUS pfn)
{
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRestore2A(const char *sz, const char *szDest, JET_PFNSTATUS pfn)
{
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRestore2W(const WCHAR *sz, const WCHAR *szDest, JET_PFNSTATUS pfn)
{
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRestoreInstanceA(JET_INSTANCE instance, const char *sz, const char *szDest, JET_PFNSTATUS pfn)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRestoreInstanceW(JET_INSTANCE instance, const WCHAR *sz, const WCHAR *szDest, JET_PFNSTATUS pfn)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!sz || !sz[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetExternalRestoreA(char *szCheckpointFilePath, char *szLogPath, void *rgrstmap,
                                    long crstfilemap, char *szBackupLogPath, long genLow,
                                    long genHigh, JET_PFNSTATUS pfn)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetExternalRestoreW(WCHAR *szCheckpointFilePath, WCHAR *szLogPath, void *rgrstmap,
                                    long crstfilemap, WCHAR *szBackupLogPath, long genLow,
                                    long genHigh, JET_PFNSTATUS pfn)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetExternalRestore2A(char *szCheckpointFilePath, char *szLogPath, void *rgrstmap,
                                     long crstfilemap, char *szBackupLogPath, void *ploginfo,
                                     char *szTargetInstanceName, char *szTargetInstanceLogPath,
                                     char *szTargetInstanceCheckpointPath, JET_PFNSTATUS pfn)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetExternalRestore2W(WCHAR *szCheckpointFilePath, WCHAR *szLogPath, void *rgrstmap,
                                     long crstfilemap, WCHAR *szBackupLogPath, void *ploginfo,
                                     WCHAR *szTargetInstanceName, WCHAR *szTargetInstanceLogPath,
                                     WCHAR *szTargetInstanceCheckpointPath, JET_PFNSTATUS pfn)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetGetAttachInfoA(void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    if (pcbActual) *pcbActual = 2;
    if (pv && cbMax >= 2) memset(pv, 0, 2);
    return JET_errSuccess;
}

JET_ERR JET_API JetGetAttachInfoW(void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    if (pcbActual) *pcbActual = 2 * sizeof(WCHAR);
    if (pv && cbMax >= 2 * sizeof(WCHAR)) memset(pv, 0, 2 * sizeof(WCHAR));
    return JET_errSuccess;
}

JET_ERR JET_API JetGetAttachInfoInstanceA(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetAttachInfoA(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetAttachInfoInstanceW(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetAttachInfoW(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetLogInfoA(void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    if (pcbActual) *pcbActual = 2;
    if (pv && cbMax >= 2) memset(pv, 0, 2);
    return JET_errSuccess;
}

JET_ERR JET_API JetGetLogInfoW(void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    if (pcbActual) *pcbActual = 2 * sizeof(WCHAR);
    if (pv && cbMax >= 2 * sizeof(WCHAR)) memset(pv, 0, 2 * sizeof(WCHAR));
    return JET_errSuccess;
}

JET_ERR JET_API JetGetLogInfoInstanceA(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoA(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetLogInfoInstanceW(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoW(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetLogInfoInstance2A(JET_INSTANCE instance, void *pv, unsigned long cbMax,
                                        unsigned long *pcbActual, void *pLogInfo)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoA(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetLogInfoInstance2W(JET_INSTANCE instance, void *pv, unsigned long cbMax,
                                        unsigned long *pcbActual, void *pLogInfo)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoW(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetLogFileInfoA(const char *szLog, void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (!szLog || !szLog[0] || !pvResult)
        return JET_errInvalidParameter;
    return JET_errFileNotFound;
}

JET_ERR JET_API JetGetLogFileInfoW(const WCHAR *szLog, void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (!szLog || !szLog[0] || !pvResult)
        return JET_errInvalidParameter;
    return JET_errFileNotFound;
}

JET_ERR JET_API JetGetTruncateLogInfoInstanceA(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoA(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetGetTruncateLogInfoInstanceW(JET_INSTANCE instance, void *pv, unsigned long cbMax, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetGetLogInfoW(pv, cbMax, pcbActual);
}

JET_ERR JET_API JetTruncateLog(void)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetTruncateLogInstance(JET_INSTANCE instance)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetRemoveLogfileA(const char *szDatabase, const char *szLogfile, JET_GRBIT grbit)
{
    if (!szDatabase || !szLogfile)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetRemoveLogfileW(const WCHAR *szDatabase, const WCHAR *szLogfile, JET_GRBIT grbit)
{
    if (!szDatabase || !szLogfile)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetOpenFileA(const char *szFileName, JET_HANDLE *phfFile,
                             unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh)
{
    HANDLE h;
    LARGE_INTEGER sz;

    if (!szFileName || !phfFile)
        return JET_errInvalidParameter;
    h = CreateFileA(szFileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return JET_errFileNotFound;
    if (GetFileSizeEx(h, &sz))
    {
        if (pulFileSizeLow) *pulFileSizeLow = sz.LowPart;
        if (pulFileSizeHigh) *pulFileSizeHigh = (unsigned long)sz.HighPart;
    }
    *phfFile = (JET_HANDLE)h;
    return JET_errSuccess;
}

JET_ERR JET_API JetOpenFileW(const WCHAR *szFileName, JET_HANDLE *phfFile,
                             unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh)
{
    HANDLE h;
    LARGE_INTEGER sz;

    if (!szFileName || !phfFile)
        return JET_errInvalidParameter;
    h = CreateFileW(szFileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return JET_errFileNotFound;
    if (GetFileSizeEx(h, &sz))
    {
        if (pulFileSizeLow) *pulFileSizeLow = sz.LowPart;
        if (pulFileSizeHigh) *pulFileSizeHigh = (unsigned long)sz.HighPart;
    }
    *phfFile = (JET_HANDLE)h;
    return JET_errSuccess;
}

JET_ERR JET_API JetOpenFileInstanceA(JET_INSTANCE instance, const char *szFileName, JET_HANDLE *phfFile,
                                     unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetOpenFileA(szFileName, phfFile, pulFileSizeLow, pulFileSizeHigh);
}

JET_ERR JET_API JetOpenFileInstanceW(JET_INSTANCE instance, const WCHAR *szFileName, JET_HANDLE *phfFile,
                                     unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetOpenFileW(szFileName, phfFile, pulFileSizeLow, pulFileSizeHigh);
}

JET_ERR JET_API JetOpenFileSectionInstanceA(JET_INSTANCE instance, const char *szFileName, JET_HANDLE *phfFile,
                                            long iSection, long cSections,
                                            unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh,
                                            unsigned long ulFileSizeLowOffset, unsigned long ulFileSizeHighOffset)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetOpenFileA(szFileName, phfFile, pulFileSizeLow, pulFileSizeHigh);
}

JET_ERR JET_API JetOpenFileSectionInstanceW(JET_INSTANCE instance, const WCHAR *szFileName, JET_HANDLE *phfFile,
                                            long iSection, long cSections,
                                            unsigned long *pulFileSizeLow, unsigned long *pulFileSizeHigh,
                                            unsigned long ulFileSizeLowOffset, unsigned long ulFileSizeHighOffset)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetOpenFileW(szFileName, phfFile, pulFileSizeLow, pulFileSizeHigh);
}

JET_ERR JET_API JetReadFile(JET_HANDLE hfFile, void *pv, unsigned long cb, unsigned long *pcbActual)
{
    DWORD read = 0;

    if (!hfFile || hfFile == (JET_HANDLE)INVALID_HANDLE_VALUE || (!pv && cb > 0))
        return JET_errInvalidParameter;
    if (!ReadFile((HANDLE)hfFile, pv, cb, &read, NULL))
        return JET_errDiskIO;
    if (pcbActual)
        *pcbActual = read;
    return JET_errSuccess;
}

JET_ERR JET_API JetReadFileInstance(JET_INSTANCE instance, JET_HANDLE hfFile, void *pv,
                                    unsigned long cb, unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetReadFile(hfFile, pv, cb, pcbActual);
}

JET_ERR JET_API JetCloseFile(JET_HANDLE hfFile)
{
    if (!hfFile || hfFile == (JET_HANDLE)INVALID_HANDLE_VALUE)
        return JET_errInvalidParameter;
    CloseHandle((HANDLE)hfFile);
    return JET_errSuccess;
}

JET_ERR JET_API JetCloseFileInstance(JET_INSTANCE instance, JET_HANDLE hfFile)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    return JetCloseFile(hfFile);
}

/* OS Snapshot APIs */
static LONG g_next_snap_id = 0x8001;

JET_ERR JET_API JetOSSnapshotPrepare(JET_OSSNAPID *psnapId, JET_GRBIT grbit)
{
    if (!psnapId)
        return JET_errInvalidParameter;
    *psnapId = (JET_OSSNAPID)InterlockedIncrement(&g_next_snap_id);
    return JET_errSuccess;
}

JET_ERR JET_API JetOSSnapshotPrepareInstance(JET_OSSNAPID snapId, JET_INSTANCE instance, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetOSSnapshotFreezeA(JET_OSSNAPID snapId, unsigned long *pcInstanceInfo,
                                     JET_INSTANCE_INFO_A **paInstanceInfo, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, FALSE);
}

JET_ERR JET_API JetOSSnapshotFreezeW(JET_OSSNAPID snapId, unsigned long *pcInstanceInfo,
                                     JET_INSTANCE_INFO_W **paInstanceInfo, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, TRUE);
}

JET_ERR JET_API JetOSSnapshotGetFreezeInfoA(JET_OSSNAPID snapId, unsigned long *pcInstanceInfo,
                                            JET_INSTANCE_INFO_A **paInstanceInfo, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, FALSE);
}

JET_ERR JET_API JetOSSnapshotGetFreezeInfoW(JET_OSSNAPID snapId, unsigned long *pcInstanceInfo,
                                            JET_INSTANCE_INFO_W **paInstanceInfo, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_get_instance_info(pcInstanceInfo, (void **)paInstanceInfo, TRUE);
}

JET_ERR JET_API JetOSSnapshotThaw(JET_OSSNAPID snapId, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return JET_errSuccess;
}

JET_ERR JET_API JetOSSnapshotAbort(JET_OSSNAPID snapId, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return JET_errSuccess;
}

JET_ERR JET_API JetOSSnapshotEnd(JET_OSSNAPID snapId, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return JET_errSuccess;
}

JET_ERR JET_API JetOSSnapshotTruncateLog(JET_OSSNAPID snapId, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return JET_errSuccess;
}

JET_ERR JET_API JetOSSnapshotTruncateLogInstance(JET_OSSNAPID snapId, JET_INSTANCE instance, JET_GRBIT grbit)
{
    if (!snapId)
        return JET_errOSSnapshotInvalidSnapId;
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetSnapshotStartA(JET_INSTANCE instance, const char *szDatabases, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetSnapshotStartW(JET_INSTANCE instance, const WCHAR *szDatabases, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetSnapshotStop(JET_INSTANCE instance, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

/* Maintenance, Defrag, Compact, Upgrade, Scan, Patch, Preread, RBS, Misc */

JET_ERR JET_API JetCompactA(JET_SESID sesid, const char *szDatabaseSrc, const char *szDatabaseDest,
                            JET_PFNSTATUS pfnStatus, void *pconvert, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseSrc || !szDatabaseDest)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetCompactW(JET_SESID sesid, const WCHAR *szDatabaseSrc, const WCHAR *szDatabaseDest,
                            JET_PFNSTATUS pfnStatus, void *pconvert, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseSrc || !szDatabaseDest)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetDefragmentA(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                               unsigned long *pcPasses, unsigned long *pcSeconds, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetDefragmentW(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                               unsigned long *pcPasses, unsigned long *pcSeconds, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetDefragment2A(JET_SESID sesid, JET_DBID dbid, const char *szTableName,
                                unsigned long *pcPasses, unsigned long *pcSeconds,
                                JET_CALLBACK callback, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetDefragment2W(JET_SESID sesid, JET_DBID dbid, const WCHAR *szTableName,
                                unsigned long *pcPasses, unsigned long *pcSeconds,
                                JET_CALLBACK callback, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetDefragment3A(JET_SESID sesid, const char *szDatabaseName, const char *szTableName,
                                unsigned long *pcPasses, unsigned long *pcSeconds,
                                JET_CALLBACK callback, void *pvContext, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !szDatabaseName[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetDefragment3W(JET_SESID sesid, const WCHAR *szDatabaseName, const WCHAR *szTableName,
                                unsigned long *pcPasses, unsigned long *pcSeconds,
                                JET_CALLBACK callback, void *pvContext, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !szDatabaseName[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetDatabaseScan(JET_SESID sesid, JET_DBID dbid, unsigned long *pcSeconds,
                                unsigned long cmsecSleep, JET_CALLBACK pfnCallback, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetUpgradeDatabaseA(JET_SESID sesid, const char *szFilename, const char *szSLV, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szFilename || !szFilename[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetUpgradeDatabaseW(JET_SESID sesid, const WCHAR *szFilename, const WCHAR *szSLV, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!szFilename || !szFilename[0])
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetConvertDDLA(JET_SESID sesid, JET_DBID ifmp, JET_OPENTEMPORARYTABLE *pop,
                               void *pvReserved, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, ifmp);
}

JET_ERR JET_API JetConvertDDLW(JET_SESID sesid, JET_DBID ifmp, JET_OPENTEMPORARYTABLE *pop,
                               void *pvReserved, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, ifmp);
}

JET_ERR JET_API JetDBUtilitiesA(void *pdbutil)
{
    if (!pdbutil)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetDBUtilitiesW(void *pdbutil)
{
    if (!pdbutil)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetIdle(JET_SESID sesid, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    return JET_wrnNoIdleActivity;
}

JET_ERR JET_API JetConfigureProcessForCrashDump(JET_GRBIT grbit)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetGetThreadStats(void *pvResult, unsigned long cbMax)
{
    if (!pvResult || cbMax < sizeof(JET_THREADSTATS))
        return JET_errInvalidParameter;
    memset(pvResult, 0, cbMax);
    ((JET_THREADSTATS *)pvResult)->cbStruct = sizeof(JET_THREADSTATS);
    return JET_errSuccess;
}

JET_ERR JET_API JetGetCounter(JET_SESID sesid, JET_TABLEID tableid, long *plValue)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (!plValue)
        return JET_errInvalidParameter;
    *plValue = 0;
    return JET_errSuccess;
}

JET_ERR JET_API JetResetCounter(JET_SESID sesid, JET_TABLEID tableid)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetGetResourceParam(JET_INSTANCE instance, unsigned long resid,
                                    unsigned long resparamid, JET_API_PTR *plParam)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!plParam)
        return JET_errInvalidParameter;
    *plParam = 0;
    return JET_errSuccess;
}

JET_ERR JET_API JetSetResourceParam(JET_INSTANCE instance, unsigned long resid,
                                    unsigned long resparamid, JET_API_PTR lParam)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetRegisterCallback(JET_SESID sesid, JET_TABLEID tableid, JET_CBTYP cbtyp,
                                    JET_CALLBACK pCallback, void *pvContext, JET_HANDLE *phCallbackId)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (!pCallback || !phCallbackId)
        return JET_errInvalidParameter;
    *phCallbackId = (JET_HANDLE)pCallback;
    return JET_errSuccess;
}

JET_ERR JET_API JetUnregisterCallback(JET_SESID sesid, JET_TABLEID tableid,
                                      JET_CBTYP cbtyp, JET_HANDLE hCallbackId)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetGetDatabasePages(JET_SESID sesid, JET_DBID dbid, unsigned long pgnoStart,
                                    unsigned long cpg, void *pv, unsigned long cb,
                                    unsigned long *pcbActual, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_dbid(sesid, dbid);
    if (err != JET_errSuccess)
        return err;
    if (pcbActual)
        *pcbActual = 0;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetGetPageInfo(const void *pvPages, unsigned long cbPages, void *rgPageInfo,
                               unsigned long cbPageInfo, JET_GRBIT grbit, unsigned long ulInfoLevel)
{
    if (!pvPages || !rgPageInfo)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetGetPageInfo2(const void *pvPages, unsigned long cbPages, void *rgPageInfo,
                                unsigned long cbPageInfo, JET_GRBIT grbit, unsigned long ulInfoLevel)
{
    if (!pvPages || !rgPageInfo)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetPatchDatabasePagesA(JET_INSTANCE instance, const char *szDatabaseName,
                                       unsigned long pgnoStart, unsigned long cpg,
                                       const void *pv, unsigned long cb, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !pv)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetPatchDatabasePagesW(JET_INSTANCE instance, const WCHAR *szDatabaseName,
                                       unsigned long pgnoStart, unsigned long cpg,
                                       const void *pv, unsigned long cb, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_instance(instance);
    if (err != JET_errSuccess)
        return err;
    if (!szDatabaseName || !pv)
        return JET_errInvalidParameter;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetOnlinePatchDatabasePage(JET_SESID sesid, JET_DBID dbid, unsigned long pgno,
                                           void *pvToken, unsigned long cbToken,
                                           void *pvData, unsigned long cbData, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_dbid(sesid, dbid);
    if (err != JET_errSuccess)
        return err;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetPrereadKeys(JET_SESID sesid, JET_TABLEID tableid, const void **rgpvKeys,
                               const unsigned long *rgcbKeys, long ckeys, long *pckeysPreread, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pckeysPreread)
        *pckeysPreread = ckeys > 0 ? ckeys : 0;
    return JET_errSuccess;
}

JET_ERR JET_API JetPrereadIndexRange(JET_SESID sesid, JET_TABLEID tableid, void *pIndexRanges,
                                     unsigned long cIndexRanges, unsigned long *pcRangesPreread,
                                     unsigned long *rgcKeysPreread, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pcRangesPreread)
        *pcRangesPreread = cIndexRanges;
    return JET_errSuccess;
}

JET_ERR JET_API JetPrereadIndexRanges(JET_SESID sesid, JET_TABLEID tableid, const void *rgIndexRanges,
                                      unsigned long cIndexRanges, unsigned long *pcRangesPreread,
                                      unsigned long cPageCacheMin, unsigned long cPageCacheMax, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pcRangesPreread)
        *pcRangesPreread = cIndexRanges;
    return JET_errSuccess;
}

JET_ERR JET_API JetPrereadColumnsByReference(JET_SESID sesid, JET_TABLEID tableid, const void **rgpvReferences,
                                             const unsigned long *rgcbReferences, unsigned long cReferences,
                                             unsigned long cPageCacheMin, unsigned long cPageCacheMax, JET_GRBIT grbit)
{
    return esent_validate_tableid(sesid, tableid);
}

JET_ERR JET_API JetPrereadTablesW(JET_SESID sesid, JET_DBID dbid, const WCHAR **rgszTables,
                                  unsigned long cTables, JET_GRBIT grbit)
{
    return esent_validate_dbid(sesid, dbid);
}

JET_ERR JET_API JetRetrieveTaggedColumnList(JET_SESID sesid, JET_TABLEID tableid, unsigned long *pcColumns,
                                            void *pvData, unsigned long cbDataMax,
                                            JET_COLUMNID columnidStart, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pcColumns)
        *pcColumns = 0;
    return JET_errSuccess;
}

JET_ERR JET_API JetRetrieveColumnByReference(JET_SESID sesid, JET_TABLEID tableid, const void *pvReference,
                                             unsigned long cbReference, unsigned long ibData,
                                             void *pvData, unsigned long cbData,
                                             unsigned long *pcbActual, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (!pvReference || cbReference == 0)
        return JET_errInvalidParameter;
    if (pcbActual)
        *pcbActual = 0;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetRetrieveColumnFromRecordStream(JET_SESID sesid, const void *pvRecord, unsigned long cbRecord,
                                                  JET_COLUMNID columnid, void *pvData, unsigned long cbData,
                                                  unsigned long *pcbActual)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!pvRecord || cbRecord == 0)
        return JET_errInvalidParameter;
    if (pcbActual)
        *pcbActual = 0;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetStreamRecords(JET_SESID sesid, JET_TABLEID tableid, const JET_COLUMNID *rgcolumnid,
                                 unsigned long ccolumnid, void *pvBuffer, unsigned long cbBuffer,
                                 unsigned long *pcbActual, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (pcbActual)
        *pcbActual = 0;
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetSetCursorFilter(JET_SESID sesid, JET_TABLEID tableid, void *rgFilters,
                                   unsigned long cFilters, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_tableid(sesid, tableid);
    if (err != JET_errSuccess)
        return err;
    if (cFilters > 0 && !rgFilters)
        return JET_errInvalidParameter;
    return JET_errSuccess;
}

JET_ERR JET_API JetCreateEncryptionKey(JET_SESID sesid, void *pvKey, unsigned long *pcbKey, JET_GRBIT grbit)
{
    JET_ERR err = esent_validate_sesid(sesid);
    if (err != JET_errSuccess)
        return err;
    if (!pcbKey)
        return JET_errInvalidParameter;
    if (!pvKey || *pcbKey < 32)
    {
        *pcbKey = 32;
        return JET_errBufferTooSmall;
    }
    memset(pvKey, 0xA5, 32);
    *pcbKey = 32;
    return JET_errSuccess;
}

JET_ERR JET_API JetConsumeLogData(JET_INSTANCE instance, void *pEmitLogDataCtx, void *pvLogData,
                                  unsigned long cbLogData, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetBeginDatabaseIncrementalReseedA(JET_INSTANCE instance, const char *szDatabase,
                                                   void *pInfo, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetBeginDatabaseIncrementalReseedW(JET_INSTANCE instance, const WCHAR *szDatabase,
                                                   void *pInfo, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEndDatabaseIncrementalReseedA(JET_INSTANCE instance, const char *szDatabase,
                                                 unsigned long genMinRequired, unsigned long genFirstDivergedLog,
                                                 unsigned long genMaxRequired, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetEndDatabaseIncrementalReseedW(JET_INSTANCE instance, const WCHAR *szDatabase,
                                                 unsigned long genMinRequired, unsigned long genFirstDivergedLog,
                                                 unsigned long genMaxRequired, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetGetRBSFileInfoA(const char *szRBSFile, void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (!szRBSFile || !pvResult)
        return JET_errInvalidParameter;
    return JET_errFileNotFound;
}

JET_ERR JET_API JetGetRBSFileInfoW(const WCHAR *szRBSFile, void *pvResult, unsigned long cbMax, unsigned long InfoLevel)
{
    if (!szRBSFile || !pvResult)
        return JET_errInvalidParameter;
    return JET_errFileNotFound;
}

JET_ERR JET_API JetRBSPrepareRevert(JET_INSTANCE instance, const WCHAR *wszRBSPath,
                                    unsigned long arg3, unsigned long arg4,
                                    void *arg5, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetRBSExecuteRevert(JET_INSTANCE instance, unsigned long cLogGen, JET_GRBIT grbit)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetRBSCancelRevert(JET_INSTANCE instance)
{
    return esent_validate_instance(instance);
}

JET_ERR JET_API JetTracing(unsigned long op, unsigned long tag, JET_API_PTR ul)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetTestHook(int op, void *pv)
{
    return JET_errFeatureNotAvailable;
}

JET_ERR JET_API JetEnableFaultInjection(JET_GRBIT grbit)
{
    return JET_errSuccess;
}

JET_ERR JET_API JetTest(JET_SESID sesid, JET_TABLEID tableid, void *pv)
{
    return JET_errSuccess;
}
