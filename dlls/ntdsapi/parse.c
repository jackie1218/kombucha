/*
 * Clean-room SPN & DN/RDN parsing functions for ntdsapi.dll (DSPARSE equivalents)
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

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#include "ntdsapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdsapi);

static DWORD copy_out_w(const WCHAR *src, DWORD src_len, DWORD *out_len, WCHAR *out_buf, BOOL *overflow)
{
    if (!out_len)
        return ERROR_SUCCESS;

    if (!out_buf || *out_len < src_len + 1)
    {
        *out_len = src_len + 1;
        *overflow = TRUE;
        return ERROR_BUFFER_OVERFLOW;
    }
    if (src_len)
        memcpy(out_buf, src, src_len * sizeof(WCHAR));
    out_buf[src_len] = 0;
    *out_len = src_len + 1;
    return ERROR_SUCCESS;
}

static DWORD copy_out_a(const char *src, DWORD src_len, DWORD *out_len, char *out_buf, BOOL *overflow)
{
    if (!out_len)
        return ERROR_SUCCESS;

    if (!out_buf || *out_len < src_len + 1)
    {
        *out_len = src_len + 1;
        *overflow = TRUE;
        return ERROR_BUFFER_OVERFLOW;
    }
    if (src_len)
        memcpy(out_buf, src, src_len);
    out_buf[src_len] = 0;
    *out_len = src_len + 1;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsCrackSpn4W(LPCWSTR spn, DWORD *svc_class_len, LPWSTR svc_class,
                          DWORD *svc_name_len, LPWSTR svc_name,
                          DWORD *inst_name_len, LPWSTR inst_name,
                          DWORD *inst_port_len, LPWSTR inst_port_str,
                          DWORD *ref_len, LPWSTR ref, DWORD *flags)
{
    const WCHAR *slash1, *slash2, *colon, *end;
    const WCHAR *cls_ptr, *inst_ptr, *svc_ptr, *port_ptr = NULL;
    DWORD cls_len, inst_len, svc_len, port_len = 0;
    BOOL overflow = FALSE;

    TRACE("(%s, ...)\n", debugstr_w(spn));
    if (!spn || !spn[0])
        return ERROR_INVALID_PARAMETER;

    slash1 = wcschr(spn, '/');
    if (!slash1 || slash1 == spn)
        return ERROR_INVALID_PARAMETER;

    cls_ptr = spn;
    cls_len = (DWORD)(slash1 - spn);

    end = slash1 + 1 + wcslen(slash1 + 1);
    slash2 = wcschr(slash1 + 1, '/');

    if (slash2)
    {
        inst_ptr = slash1 + 1;
        inst_len = (DWORD)(slash2 - inst_ptr);
        svc_ptr = slash2 + 1;
        svc_len = (DWORD)(end - svc_ptr);
    }
    else
    {
        inst_ptr = slash1 + 1;
        inst_len = (DWORD)(end - inst_ptr);
        svc_ptr = inst_ptr;
        svc_len = inst_len;
    }

    colon = NULL;
    {
        const WCHAR *p;
        for (p = inst_ptr; p < inst_ptr + inst_len; p++)
        {
            if (*p == ':')
                colon = p;
        }
    }
    if (colon)
    {
        port_ptr = colon + 1;
        port_len = (DWORD)((inst_ptr + inst_len) - port_ptr);
        inst_len = (DWORD)(colon - inst_ptr);
        if (!slash2)
            svc_len = inst_len;
    }

    copy_out_w(cls_ptr, cls_len, svc_class_len, svc_class, &overflow);
    copy_out_w(svc_ptr, svc_len, svc_name_len, svc_name, &overflow);
    copy_out_w(inst_ptr, inst_len, inst_name_len, inst_name, &overflow);
    copy_out_w(port_ptr ? port_ptr : L"", port_len, inst_port_len, inst_port_str, &overflow);
    copy_out_w(L"", 0, ref_len, ref, &overflow);
    if (flags)
        *flags = 0;

    return overflow ? ERROR_BUFFER_OVERFLOW : ERROR_SUCCESS;
}

DWORD WINAPI DsCrackSpn3W(LPCWSTR spn, DWORD *svc_class_len, LPWSTR svc_class,
                          DWORD *svc_name_len, LPWSTR svc_name,
                          DWORD *inst_name_len, LPWSTR inst_name,
                          USHORT *inst_port, DWORD *ref_len, LPWSTR ref, DWORD *flags)
{
    WCHAR port_buf[16];
    DWORD port_len = ARRAY_SIZE(port_buf);
    DWORD ret;

    ret = DsCrackSpn4W(spn, svc_class_len, svc_class, svc_name_len, svc_name,
                       inst_name_len, inst_name, &port_len, port_buf, ref_len, ref, flags);
    if (inst_port)
        *inst_port = port_buf[0] ? (USHORT)wcstoul(port_buf, NULL, 10) : 0;
    return ret;
}

DWORD WINAPI DsCrackSpn2W(LPCWSTR spn, DWORD spn_len, DWORD *svc_class_len, LPWSTR svc_class,
                          DWORD *svc_name_len, LPWSTR svc_name,
                          DWORD *inst_name_len, LPWSTR inst_name, USHORT *inst_port)
{
    WCHAR *tmp;
    DWORD ret;

    if (!spn || !spn_len)
        return ERROR_INVALID_PARAMETER;

    tmp = HeapAlloc(GetProcessHeap(), 0, (spn_len + 1) * sizeof(WCHAR));
    if (!tmp)
        return ERROR_NOT_ENOUGH_MEMORY;
    memcpy(tmp, spn, spn_len * sizeof(WCHAR));
    tmp[spn_len] = 0;

    ret = DsCrackSpn3W(tmp, svc_class_len, svc_class, svc_name_len, svc_name,
                       inst_name_len, inst_name, inst_port, NULL, NULL, NULL);
    HeapFree(GetProcessHeap(), 0, tmp);
    return ret;
}

DWORD WINAPI DsCrackSpnW(LPCWSTR spn, DWORD *svc_class_len, LPWSTR svc_class,
                         DWORD *svc_name_len, LPWSTR svc_name,
                         DWORD *inst_name_len, LPWSTR inst_name, USHORT *inst_port)
{
    if (!spn)
        return ERROR_INVALID_PARAMETER;
    return DsCrackSpn3W(spn, svc_class_len, svc_class, svc_name_len, svc_name,
                        inst_name_len, inst_name, inst_port, NULL, NULL, NULL);
}

DWORD WINAPI DsCrackSpn2A(LPCSTR spn, DWORD spn_len, DWORD *svc_class_len, LPSTR svc_class,
                          DWORD *svc_name_len, LPSTR svc_name,
                          DWORD *inst_name_len, LPSTR inst_name, USHORT *inst_port)
{
    const char *slash1 = NULL, *slash2 = NULL, *colon = NULL, *end;
    const char *cls_ptr, *inst_ptr, *svc_ptr, *p;
    DWORD cls_len, inst_len, svc_len;
    BOOL overflow = FALSE;

    TRACE("(%.*s, ...)\n", (int)spn_len, spn ? spn : "");
    if (!spn || !spn_len)
        return ERROR_INVALID_PARAMETER;

    end = spn + spn_len;
    for (p = spn; p < end; p++)
    {
        if (*p == '/')
        {
            slash1 = p;
            break;
        }
    }
    if (!slash1 || slash1 == spn)
        return ERROR_INVALID_PARAMETER;

    cls_ptr = spn;
    cls_len = (DWORD)(slash1 - spn);

    for (p = slash1 + 1; p < end; p++)
    {
        if (*p == '/')
        {
            slash2 = p;
            break;
        }
    }
    if (slash2)
    {
        inst_ptr = slash1 + 1;
        inst_len = (DWORD)(slash2 - inst_ptr);
        svc_ptr = slash2 + 1;
        svc_len = (DWORD)(end - svc_ptr);
    }
    else
    {
        inst_ptr = slash1 + 1;
        inst_len = (DWORD)(end - inst_ptr);
        svc_ptr = inst_ptr;
        svc_len = inst_len;
    }

    for (p = inst_ptr; p < inst_ptr + inst_len; p++)
    {
        if (*p == ':')
            colon = p;
    }
    if (inst_port)
        *inst_port = 0;
    if (colon)
    {
        if (inst_port)
        {
            char pbuf[16];
            DWORD plen = (DWORD)((inst_ptr + inst_len) - (colon + 1));
            if (plen >= sizeof(pbuf)) plen = sizeof(pbuf) - 1;
            memcpy(pbuf, colon + 1, plen);
            pbuf[plen] = 0;
            *inst_port = (USHORT)strtoul(pbuf, NULL, 10);
        }
        inst_len = (DWORD)(colon - inst_ptr);
        if (!slash2)
            svc_len = inst_len;
    }

    copy_out_a(cls_ptr, cls_len, svc_class_len, svc_class, &overflow);
    copy_out_a(svc_ptr, svc_len, svc_name_len, svc_name, &overflow);
    copy_out_a(inst_ptr, inst_len, inst_name_len, inst_name, &overflow);
    return overflow ? ERROR_BUFFER_OVERFLOW : ERROR_SUCCESS;
}

DWORD WINAPI DsCrackSpnA(LPCSTR spn, DWORD *svc_class_len, LPSTR svc_class,
                         DWORD *svc_name_len, LPSTR svc_name,
                         DWORD *inst_name_len, LPSTR inst_name, USHORT *inst_port)
{
    if (!spn)
        return ERROR_INVALID_PARAMETER;
    return DsCrackSpn2A(spn, (DWORD)strlen(spn), svc_class_len, svc_class,
                        svc_name_len, svc_name, inst_name_len, inst_name, inst_port);
}

/* RDN Quoting / Unquoting */

static BOOL rdn_needs_quoting(WCHAR ch, DWORD idx, DWORD len)
{
    if (idx == 0 && (ch == ' ' || ch == '#'))
        return TRUE;
    if (idx + 1 == len && ch == ' ')
        return TRUE;
    switch (ch)
    {
    case ',': case '+': case '"': case '\\': case '<': case '>': case ';': case '=': case '\n': case '\r':
        return TRUE;
    default:
        return FALSE;
    }
}

DWORD WINAPI DsQuoteRdnValueW(DWORD unquoted_len, LPCWSTR unquoted, DWORD *quoted_len, LPWSTR quoted)
{
    DWORD i, needed = 0;
    BOOL has_special = FALSE;

    TRACE("(%lu, %p, %p, %p)\n", unquoted_len, unquoted, quoted_len, quoted);
    if (!unquoted || !quoted_len)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < unquoted_len; i++)
    {
        if (rdn_needs_quoting(unquoted[i], i, unquoted_len))
        {
            has_special = TRUE;
            break;
        }
    }

    if (!has_special)
    {
        needed = unquoted_len;
        if (!quoted || *quoted_len < needed)
        {
            *quoted_len = needed;
            return ERROR_BUFFER_OVERFLOW;
        }
        memcpy(quoted, unquoted, unquoted_len * sizeof(WCHAR));
        *quoted_len = needed;
        return ERROR_SUCCESS;
    }

    needed = 2; /* surrounding quotes */
    for (i = 0; i < unquoted_len; i++)
        needed += (unquoted[i] == '"' || unquoted[i] == '\\') ? 2 : 1;

    if (!quoted || *quoted_len < needed)
    {
        *quoted_len = needed;
        return ERROR_BUFFER_OVERFLOW;
    }

    {
        WCHAR *p = quoted;
        *p++ = '"';
        for (i = 0; i < unquoted_len; i++)
        {
            if (unquoted[i] == '"' || unquoted[i] == '\\')
                *p++ = '\\';
            *p++ = unquoted[i];
        }
        *p = '"';
    }
    *quoted_len = needed;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsQuoteRdnValueA(DWORD unquoted_len, LPCSTR unquoted, DWORD *quoted_len, LPSTR quoted)
{
    DWORD i, needed = 0;
    BOOL has_special = FALSE;

    TRACE("(%lu, %p, %p, %p)\n", unquoted_len, unquoted, quoted_len, quoted);
    if (!unquoted || !quoted_len)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < unquoted_len; i++)
    {
        if (rdn_needs_quoting((unsigned char)unquoted[i], i, unquoted_len))
        {
            has_special = TRUE;
            break;
        }
    }

    if (!has_special)
    {
        needed = unquoted_len;
        if (!quoted || *quoted_len < needed)
        {
            *quoted_len = needed;
            return ERROR_BUFFER_OVERFLOW;
        }
        memcpy(quoted, unquoted, unquoted_len);
        *quoted_len = needed;
        return ERROR_SUCCESS;
    }

    needed = 2;
    for (i = 0; i < unquoted_len; i++)
        needed += (unquoted[i] == '"' || unquoted[i] == '\\') ? 2 : 1;

    if (!quoted || *quoted_len < needed)
    {
        *quoted_len = needed;
        return ERROR_BUFFER_OVERFLOW;
    }

    {
        char *p = quoted;
        *p++ = '"';
        for (i = 0; i < unquoted_len; i++)
        {
            if (unquoted[i] == '"' || unquoted[i] == '\\')
                *p++ = '\\';
            *p++ = unquoted[i];
        }
        *p = '"';
    }
    *quoted_len = needed;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsUnquoteRdnValueW(DWORD quoted_len, LPCWSTR quoted, DWORD *unquoted_len, LPWSTR unquoted)
{
    DWORD i = 0, end = quoted_len, out_len = 0;

    TRACE("(%lu, %p, %p, %p)\n", quoted_len, quoted, unquoted_len, unquoted);
    if (!quoted || !unquoted_len)
        return ERROR_INVALID_PARAMETER;

    if (quoted_len >= 2 && quoted[0] == '"' && quoted[quoted_len - 1] == '"')
    {
        i = 1;
        end = quoted_len - 1;
    }

    {
        DWORD k;
        for (k = i; k < end; k++)
        {
            if (quoted[k] == '\\' && k + 1 < end)
                k++;
            out_len++;
        }
    }

    if (!unquoted || *unquoted_len < out_len)
    {
        *unquoted_len = out_len;
        return ERROR_BUFFER_OVERFLOW;
    }

    {
        DWORD k;
        WCHAR *p = unquoted;
        for (k = i; k < end; k++)
        {
            if (quoted[k] == '\\' && k + 1 < end)
                k++;
            *p++ = quoted[k];
        }
    }
    *unquoted_len = out_len;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsUnquoteRdnValueA(DWORD quoted_len, LPCSTR quoted, DWORD *unquoted_len, LPSTR unquoted)
{
    DWORD i = 0, end = quoted_len, out_len = 0;

    TRACE("(%lu, %p, %p, %p)\n", quoted_len, quoted, unquoted_len, unquoted);
    if (!quoted || !unquoted_len)
        return ERROR_INVALID_PARAMETER;

    if (quoted_len >= 2 && quoted[0] == '"' && quoted[quoted_len - 1] == '"')
    {
        i = 1;
        end = quoted_len - 1;
    }

    {
        DWORD k;
        for (k = i; k < end; k++)
        {
            if (quoted[k] == '\\' && k + 1 < end)
                k++;
            out_len++;
        }
    }

    if (!unquoted || *unquoted_len < out_len)
    {
        *unquoted_len = out_len;
        return ERROR_BUFFER_OVERFLOW;
    }

    {
        DWORD k;
        char *p = unquoted;
        for (k = i; k < end; k++)
        {
            if (quoted[k] == '\\' && k + 1 < end)
                k++;
            *p++ = quoted[k];
        }
    }
    *unquoted_len = out_len;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsGetRdnW(LPCWSTR *dn, DWORD *dn_len, LPCWSTR *key, DWORD *key_len, LPCWSTR *val, DWORD *val_len)
{
    const WCHAR *p, *end, *eq, *sep;
    BOOL in_quotes = FALSE;

    if (!dn || !*dn || !dn_len || !key || !key_len || !val || !val_len)
        return ERROR_INVALID_PARAMETER;

    p = *dn;
    end = p + *dn_len;

    while (p < end && (*p == ' ' || *p == ',' || *p == ';'))
        p++;
    if (p >= end)
    {
        *key = NULL; *key_len = 0;
        *val = NULL; *val_len = 0;
        *dn = end; *dn_len = 0;
        return ERROR_SUCCESS;
    }

    eq = p;
    while (eq < end && *eq != '=')
        eq++;
    if (eq >= end || eq == p)
        return ERROR_DS_NAME_UNPARSEABLE;

    *key = p;
    *key_len = (DWORD)(eq - p);

    p = eq + 1;
    sep = p;
    while (sep < end)
    {
        if (*sep == '\\' && sep + 1 < end)
        {
            sep += 2;
            continue;
        }
        if (*sep == '"')
            in_quotes = !in_quotes;
        else if (!in_quotes && (*sep == ',' || *sep == ';'))
            break;
        sep++;
    }

    *val = p;
    *val_len = (DWORD)(sep - p);
    if (sep < end) sep++;
    *dn = sep;
    *dn_len = (DWORD)(end - sep);
    return ERROR_SUCCESS;
}

/* Mangled RDN / DN detection */

BOOL WINAPI DsIsMangledRdnValueW(LPCWSTR rdn, DWORD rdn_len, DS_MANGLE_FOR mangle_for)
{
    DWORD i;

    if (!rdn || rdn_len < 6)
        return FALSE;

    for (i = 0; i + 5 <= rdn_len; i++)
    {
        if (rdn[i] == '\n')
        {
            if ((mangle_for == DS_MANGLE_OBJECT_RDN_FOR_DELETION || mangle_for == DS_MANGLE_UNKNOWN) &&
                !wcsncmp(rdn + i + 1, L"DEL:", 4))
                return TRUE;
            if ((mangle_for == DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT || mangle_for == DS_MANGLE_UNKNOWN) &&
                !wcsncmp(rdn + i + 1, L"CNF:", 4))
                return TRUE;
        }
    }
    return FALSE;
}

BOOL WINAPI DsIsMangledRdnValueA(LPCSTR rdn, DWORD rdn_len, DS_MANGLE_FOR mangle_for)
{
    DWORD i;

    if (!rdn || rdn_len < 6)
        return FALSE;

    for (i = 0; i + 5 <= rdn_len; i++)
    {
        if (rdn[i] == '\n')
        {
            if ((mangle_for == DS_MANGLE_OBJECT_RDN_FOR_DELETION || mangle_for == DS_MANGLE_UNKNOWN) &&
                !strncmp(rdn + i + 1, "DEL:", 4))
                return TRUE;
            if ((mangle_for == DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT || mangle_for == DS_MANGLE_UNKNOWN) &&
                !strncmp(rdn + i + 1, "CNF:", 4))
                return TRUE;
        }
    }
    return FALSE;
}

BOOL WINAPI DsIsMangledDnW(LPCWSTR dn, DS_MANGLE_FOR mangle_for)
{
    if (!dn)
        return FALSE;
    return DsIsMangledRdnValueW(dn, (DWORD)wcslen(dn), mangle_for);
}

BOOL WINAPI DsIsMangledDnA(LPCSTR dn, DS_MANGLE_FOR mangle_for)
{
    if (!dn)
        return FALSE;
    return DsIsMangledRdnValueA(dn, (DWORD)strlen(dn), mangle_for);
}

BOOL WINAPI DsCrackUnquotedMangledRdnW(LPCWSTR rdn, DWORD rdn_len, GUID *guid, DS_MANGLE_FOR *mangle_for)
{
    if (mangle_for) *mangle_for = DS_MANGLE_UNKNOWN;
    if (!rdn || rdn_len < 6)
        return FALSE;
    if (DsIsMangledRdnValueW(rdn, rdn_len, DS_MANGLE_OBJECT_RDN_FOR_DELETION))
    {
        if (mangle_for) *mangle_for = DS_MANGLE_OBJECT_RDN_FOR_DELETION;
        if (guid) memset(guid, 0, sizeof(*guid));
        return TRUE;
    }
    if (DsIsMangledRdnValueW(rdn, rdn_len, DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT))
    {
        if (mangle_for) *mangle_for = DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT;
        if (guid) memset(guid, 0, sizeof(*guid));
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI DsCrackUnquotedMangledRdnA(LPCSTR rdn, DWORD rdn_len, GUID *guid, DS_MANGLE_FOR *mangle_for)
{
    if (mangle_for) *mangle_for = DS_MANGLE_UNKNOWN;
    if (!rdn || rdn_len < 6)
        return FALSE;
    if (DsIsMangledRdnValueA(rdn, rdn_len, DS_MANGLE_OBJECT_RDN_FOR_DELETION))
    {
        if (mangle_for) *mangle_for = DS_MANGLE_OBJECT_RDN_FOR_DELETION;
        if (guid) memset(guid, 0, sizeof(*guid));
        return TRUE;
    }
    if (DsIsMangledRdnValueA(rdn, rdn_len, DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT))
    {
        if (mangle_for) *mangle_for = DS_MANGLE_OBJECT_RDN_FOR_NAME_CONFLICT;
        if (guid) memset(guid, 0, sizeof(*guid));
        return TRUE;
    }
    return FALSE;
}
