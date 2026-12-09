/*
 * AppModel / AppX package identity discovery for ntdll
 *
 * Copyright 2026 Wine Project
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "appmodel.h"
#include "symcrypt.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

#define APPX_MAX_MANIFEST_SIZE (4 * 1024 * 1024)
#define APPX_MAX_XML_DEPTH     64
#define APPX_MAX_APPLICATIONS  64
#define APPX_MAX_PATH_CHARS    32768

struct appx_app_entry
{
    WCHAR id[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH];
    WCHAR *executable;
    WCHAR *entry_point;
};

struct parsed_manifest_identity
{
    BOOL has_identity;
    WCHAR name[PACKAGE_NAME_MAX_LENGTH + 1];
    WCHAR *publisher;
    WCHAR resource_id[PACKAGE_RESOURCEID_MAX_LENGTH + 1];
    WCHAR publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    PACKAGE_VERSION version;
    UINT32 arch;
    struct appx_app_entry apps[APPX_MAX_APPLICATIONS];
    UINT32 app_count;
};

struct ntdll_package_identity
{
    BOOL has_package;
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR praid[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH];
    ULONG64 flags;
};

static RTL_RUN_ONCE package_identity_once = RTL_RUN_ONCE_INIT;
static struct ntdll_package_identity process_package_identity;

static inline WCHAR ascii_tolower( WCHAR c )
{
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

static BOOL ascii_eq_ci( const WCHAR *a, size_t len, const char *b )
{
    size_t i;

    for (i = 0; i < len; i++)
    {
        if (!b[i] || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)b[i]) return FALSE;
    }
    return b[len] == 0;
}

static BOOL ascii_starts_with_ci( const WCHAR *a, size_t len, const char *prefix )
{
    size_t i;

    for (i = 0; prefix[i]; i++)
    {
        if (i >= len || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)prefix[i]) return FALSE;
    }
    return TRUE;
}

static BOOL ascii_contains_ci( const WCHAR *a, size_t len, const char *sub )
{
    size_t sub_len = strlen( sub ), i;

    if (len < sub_len) return FALSE;
    for (i = 0; i <= len - sub_len; i++)
    {
        if (ascii_starts_with_ci( a + i, len - i, sub )) return TRUE;
    }
    return FALSE;
}

static BOOL is_valid_package_identifier( const WCHAR *str, size_t len, BOOL is_resource, UINT32 arch )
{
    static const char * const reserved_exact[] =
    {
        ".", "..", "con", "prn", "aux", "nul",
        "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
        "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"
    };
    static const char * const reserved_prefix[] =
    {
        "con.", "prn.", "aux.", "nul.",
        "com1.", "com2.", "com3.", "com4.", "com5.", "com6.", "com7.", "com8.", "com9.",
        "lpt1.", "lpt2.", "lpt3.", "lpt4.", "lpt5.", "lpt6.", "lpt7.", "lpt8.", "lpt9.",
        "xn--"
    };
    size_t i;

    if (is_resource)
    {
        if (len == 0) return TRUE;
        if (len > PACKAGE_RESOURCEID_MAX_LENGTH) return FALSE;
        if (len == 1 && str[0] == '~')
            return arch == PROCESSOR_ARCHITECTURE_NEUTRAL;
    }
    else
    {
        if (len < PACKAGE_NAME_MIN_LENGTH || len > PACKAGE_NAME_MAX_LENGTH) return FALSE;
    }

    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return FALSE;
    }

    if (str[len - 1] == '.') return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_exact); i++)
        if (ascii_eq_ci( str, len, reserved_exact[i] )) return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_prefix); i++)
        if (ascii_starts_with_ci( str, len, reserved_prefix[i] )) return FALSE;

    if (ascii_contains_ci( str, len, ".xn--" )) return FALSE;

    return TRUE;
}

static BOOL is_valid_publisher_id( const WCHAR *str, size_t len )
{
    size_t i;

    if (len != PACKAGE_PUBLISHERID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = ascii_tolower( str[i] );
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'z' && c != 'i' && c != 'l' && c != 'o' && c != 'u')))
            return FALSE;
    }
    return TRUE;
}

static BOOL is_valid_praid( const WCHAR *str, size_t len )
{
    size_t i;

    if (len < 1 || len >= PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.'))
            return FALSE;
    }
    return TRUE;
}

static const struct
{
    UINT32 code;
    const WCHAR *name;
}
arch_names[] =
{
    { PROCESSOR_ARCHITECTURE_INTEL,         L"x86" },
    { PROCESSOR_ARCHITECTURE_ARM,           L"arm" },
    { PROCESSOR_ARCHITECTURE_AMD64,         L"x64" },
    { PROCESSOR_ARCHITECTURE_NEUTRAL,       L"neutral" },
    { PROCESSOR_ARCHITECTURE_ARM64,         L"arm64" },
    { PROCESSOR_ARCHITECTURE_IA32_ON_ARM64, L"x86a64" },
    { PROCESSOR_ARCHITECTURE_UNKNOWN,       L"unknown" },
};

static UINT32 processor_arch_from_string( const WCHAR *str, size_t len )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); i++)
    {
        size_t alen = wcslen( arch_names[i].name );
        if (alen == len)
        {
            size_t j;
            for (j = 0; j < len; j++)
                if (ascii_tolower( str[j] ) != arch_names[i].name[j]) break;
            if (j == len) return arch_names[i].code;
        }
    }
    return ~0u;
}

static const WCHAR *processor_arch_from_code( UINT32 code )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); i++)
        if (arch_names[i].code == code)
            return arch_names[i].name;
    return NULL;
}

static BOOL parse_package_version( const WCHAR *str, size_t len, PACKAGE_VERSION *ver )
{
    USHORT parts[4];
    size_t pos = 0;
    int part;

    if (len < PACKAGE_VERSION_MIN_LENGTH || len > PACKAGE_VERSION_MAX_LENGTH) return FALSE;

    for (part = 0; part < 4; part++)
    {
        UINT32 val = 0;
        int digits = 0;

        while (pos < len && str[pos] >= '0' && str[pos] <= '9')
        {
            if (++digits > 5) return FALSE;
            val = val * 10 + (str[pos] - '0');
            if (val > 65535) return FALSE;
            pos++;
        }
        if (digits == 0) return FALSE;
        parts[part] = (USHORT)val;

        if (part < 3)
        {
            if (pos >= len || str[pos] != '.') return FALSE;
            pos++;
        }
    }
    if (pos != len) return FALSE;

    ver->Major    = parts[0];
    ver->Minor    = parts[1];
    ver->Build    = parts[2];
    ver->Revision = parts[3];
    return TRUE;
}

static BOOL validate_package_full_name( const WCHAR *full_name )
{
    const WCHAR *p1, *p2, *p3, *p4, *pub;
    size_t name_len, ver_len, arch_len, res_len, pub_len;
    PACKAGE_VERSION ver;
    UINT32 arch;

    if (!full_name) return FALSE;
    if (!(p1 = wcschr( full_name, '_' ))) return FALSE;
    if (!(p2 = wcschr( p1 + 1, '_' ))) return FALSE;
    if (!(p3 = wcschr( p2 + 1, '_' ))) return FALSE;
    if (!(p4 = wcschr( p3 + 1, '_' ))) return FALSE;

    name_len = p1 - full_name;
    ver_len  = p2 - (p1 + 1);
    arch_len = p3 - (p2 + 1);
    res_len  = p4 - (p3 + 1);
    pub      = p4 + 1;
    pub_len  = wcslen( pub );

    if (!is_valid_package_identifier( full_name, name_len, FALSE, 0 )) return FALSE;
    if (!parse_package_version( p1 + 1, ver_len, &ver )) return FALSE;
    if ((arch = processor_arch_from_string( p2 + 1, arch_len )) == ~0u) return FALSE;
    if (!is_valid_package_identifier( p3 + 1, res_len, TRUE, arch )) return FALSE;
    if (!is_valid_publisher_id( pub, pub_len )) return FALSE;
    return TRUE;
}

static BOOL derive_publisher_id( const WCHAR *publisher, WCHAR out[14] )
{
    static const char alpha[32] = "0123456789abcdefghjkmnpqrstvwxyz";
    BYTE h[SYMCRYPT_SHA256_RESULT_SIZE];
    size_t len;

    if (!publisher) return FALSE;
    len = wcslen( publisher );
    if (len < 3 || len > PACKAGE_PUBLISHER_MAX_LENGTH) return FALSE;

    SymCryptSha256( (const BYTE *)publisher, len * sizeof(WCHAR), h );

    out[0]  = alpha[h[0] >> 3];
    out[1]  = alpha[((h[0] & 0x07) << 2) | (h[1] >> 6)];
    out[2]  = alpha[(h[1] >> 1) & 0x1F];
    out[3]  = alpha[((h[1] & 0x01) << 4) | (h[2] >> 4)];
    out[4]  = alpha[((h[2] & 0x0F) << 1) | (h[3] >> 7)];
    out[5]  = alpha[(h[3] >> 2) & 0x1F];
    out[6]  = alpha[((h[3] & 0x03) << 3) | (h[4] >> 5)];
    out[7]  = alpha[h[4] & 0x1F];
    out[8]  = alpha[h[5] >> 3];
    out[9]  = alpha[((h[5] & 0x07) << 2) | (h[6] >> 6)];
    out[10] = alpha[(h[6] >> 1) & 0x1F];
    out[11] = alpha[((h[6] & 0x01) << 4) | (h[7] >> 4)];
    out[12] = alpha[(h[7] & 0x0F) << 1];
    out[13] = 0;
    return TRUE;
}

static WCHAR *append_wstr( WCHAR *dst, WCHAR *end, const WCHAR *src )
{
    while (*src && dst < end) *dst++ = *src++;
    return dst;
}

static WCHAR *append_uint( WCHAR *dst, WCHAR *end, UINT32 val )
{
    WCHAR tmp[16];
    int n = 0;

    if (!val)
    {
        if (dst < end) *dst++ = '0';
        return dst;
    }
    while (val && n < (int)ARRAY_SIZE(tmp))
    {
        tmp[n++] = (WCHAR)('0' + (val % 10));
        val /= 10;
    }
    while (n > 0 && dst < end) *dst++ = tmp[--n];
    return dst;
}

static BOOL format_full_name( const struct parsed_manifest_identity *id, WCHAR out[PACKAGE_FULL_NAME_MAX_LENGTH + 1] )
{
    const WCHAR *arch_str = processor_arch_from_code( id->arch );
    WCHAR *p = out;
    WCHAR *end = out + PACKAGE_FULL_NAME_MAX_LENGTH;

    if (!arch_str) return FALSE;

    p = append_wstr( p, end, id->name );
    if (p < end) *p++ = '_';
    p = append_uint( p, end, id->version.Major );
    if (p < end) *p++ = '.';
    p = append_uint( p, end, id->version.Minor );
    if (p < end) *p++ = '.';
    p = append_uint( p, end, id->version.Build );
    if (p < end) *p++ = '.';
    p = append_uint( p, end, id->version.Revision );
    if (p < end) *p++ = '_';
    p = append_wstr( p, end, arch_str );
    if (p < end) *p++ = '_';
    p = append_wstr( p, end, id->resource_id );
    if (p < end) *p++ = '_';
    p = append_wstr( p, end, id->publisher_id );
    *p = 0;

    return validate_package_full_name( out );
}

static WCHAR *ntdll_query_env_var( const WCHAR *name )
{
    UNICODE_STRING uname, uval;
    WCHAR *buf;
    NTSTATUS status;
    SIZE_T cap = 260;

    RtlInitUnicodeString( &uname, name );
    for (;;)
    {
        if (cap > APPX_MAX_PATH_CHARS) return NULL;
        buf = RtlAllocateHeap( GetProcessHeap(), 0, cap * sizeof(WCHAR) );
        if (!buf) return NULL;

        uval.Buffer = buf;
        uval.Length = 0;
        uval.MaximumLength = (USHORT)min( cap * sizeof(WCHAR), (SIZE_T)0xFFFE );
        status = RtlQueryEnvironmentVariable_U( NULL, &uname, &uval );
        if (status == STATUS_SUCCESS)
        {
            SIZE_T chars = uval.Length / sizeof(WCHAR);
            if (!chars)
            {
                RtlFreeHeap( GetProcessHeap(), 0, buf );
                return NULL;
            }
            if (chars >= cap)
            {
                WCHAR *grown = RtlAllocateHeap( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
                if (!grown)
                {
                    RtlFreeHeap( GetProcessHeap(), 0, buf );
                    return NULL;
                }
                memcpy( grown, buf, chars * sizeof(WCHAR) );
                grown[chars] = 0;
                RtlFreeHeap( GetProcessHeap(), 0, buf );
                return grown;
            }
            buf[chars] = 0;
            return buf;
        }
        RtlFreeHeap( GetProcessHeap(), 0, buf );
        if (status != STATUS_BUFFER_TOO_SMALL) return NULL;
        {
            SIZE_T new_cap = (uval.Length / sizeof(WCHAR)) + 2;
            if (new_cap <= cap) return NULL;
            cap = new_cap;
        }
    }
}

static BOOL ntdll_read_manifest_file( const WCHAR *dos_path, WCHAR **xml_out, SIZE_T *chars_out )
{
    UNICODE_STRING nt_name;
    OBJECT_ATTRIBUTES attr;
    IO_STATUS_BLOCK io;
    FILE_STANDARD_INFORMATION fsi;
    HANDLE file = NULL;
    BYTE *raw = NULL;
    WCHAR *wide = NULL;
    SIZE_T raw_size, total_read = 0, chars = 0;
    NTSTATUS status;

    *xml_out = NULL;
    *chars_out = 0;

    if (!RtlDosPathNameToNtPathName_U( dos_path, &nt_name, NULL, NULL ))
        return FALSE;

    InitializeObjectAttributes( &attr, &nt_name, OBJ_CASE_INSENSITIVE, NULL, NULL );
    status = NtOpenFile( &file, GENERIC_READ | SYNCHRONIZE, &attr, &io,
                         FILE_SHARE_READ | FILE_SHARE_DELETE,
                         FILE_SYNCHRONOUS_IO_ALERT | FILE_NON_DIRECTORY_FILE );
    RtlFreeUnicodeString( &nt_name );
    if (status != STATUS_SUCCESS) return FALSE;

    status = NtQueryInformationFile( file, &io, &fsi, sizeof(fsi), FileStandardInformation );
    if (status != STATUS_SUCCESS || fsi.EndOfFile.QuadPart <= 0 ||
        fsi.EndOfFile.QuadPart > APPX_MAX_MANIFEST_SIZE)
    {
        NtClose( file );
        return FALSE;
    }

    raw_size = (SIZE_T)fsi.EndOfFile.QuadPart;
    raw = RtlAllocateHeap( GetProcessHeap(), 0, raw_size + 2 );
    if (!raw)
    {
        NtClose( file );
        return FALSE;
    }

    while (total_read < raw_size)
    {
        ULONG chunk = (ULONG)min( raw_size - total_read, (SIZE_T)0x100000 );
        status = NtReadFile( file, NULL, NULL, NULL, &io, raw + total_read, chunk, NULL, NULL );
        if (status == STATUS_END_OF_FILE) break;
        if (status != STATUS_SUCCESS || io.Information == 0)
        {
            RtlFreeHeap( GetProcessHeap(), 0, raw );
            NtClose( file );
            return FALSE;
        }
        total_read += io.Information;
    }
    NtClose( file );

    if (total_read >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        if (total_read <= 2 || ((total_read - 2) & 1))
        {
            RtlFreeHeap( GetProcessHeap(), 0, raw );
            return FALSE;
        }
        chars = (total_read - 2) / sizeof(WCHAR);
        wide = RtlAllocateHeap( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
        if (wide)
        {
            memcpy( wide, raw + 2, chars * sizeof(WCHAR) );
            wide[chars] = 0;
        }
    }
    else if (total_read >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
    {
        SIZE_T i;
        if (total_read <= 2 || ((total_read - 2) & 1))
        {
            RtlFreeHeap( GetProcessHeap(), 0, raw );
            return FALSE;
        }
        chars = (total_read - 2) / sizeof(WCHAR);
        wide = RtlAllocateHeap( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
        if (wide)
        {
            for (i = 0; i < chars; i++)
                wide[i] = ((WCHAR)raw[2 + i * 2] << 8) | (WCHAR)raw[2 + i * 2 + 1];
            wide[chars] = 0;
        }
    }
    else
    {
        const char *src = (const char *)raw;
        SIZE_T src_len = total_read;
        ULONG wide_bytes = 0;

        if (src_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            src += 3;
            src_len -= 3;
        }

        status = RtlUTF8ToUnicodeN( NULL, 0, &wide_bytes, src, (ULONG)src_len );
        if (status == STATUS_SUCCESS || status == STATUS_SOME_NOT_MAPPED)
        {
            chars = wide_bytes / sizeof(WCHAR);
            wide = RtlAllocateHeap( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
            if (wide)
            {
                status = RtlUTF8ToUnicodeN( wide, wide_bytes, &wide_bytes, src, (ULONG)src_len );
                if (status != STATUS_SUCCESS && status != STATUS_SOME_NOT_MAPPED)
                {
                    RtlFreeHeap( GetProcessHeap(), 0, wide );
                    wide = NULL;
                }
                else
                {
                    chars = wide_bytes / sizeof(WCHAR);
                    wide[chars] = 0;
                }
            }
        }
    }

    RtlFreeHeap( GetProcessHeap(), 0, raw );
    if (!wide) return FALSE;

    *xml_out = wide;
    *chars_out = chars;
    return TRUE;
}

static inline BOOL is_xml_space( WCHAR c )
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static WCHAR *xml_unescape_dup( const WCHAR *src, size_t len )
{
    WCHAR *out = RtlAllocateHeap( GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR) );
    size_t i = 0, o = 0;

    if (!out) return NULL;
    while (i < len)
    {
        if (src[i] == '&')
        {
            size_t semi = i + 1;
            while (semi < len && src[semi] != ';' && semi - i <= 12) semi++;
            if (semi < len && src[semi] == ';')
            {
                const WCHAR *ent = src + i + 1;
                size_t elen = semi - (i + 1);
                if (elen == 3 && !wcsncmp( ent, L"amp", 3 )) { out[o++] = '&'; i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp( ent, L"lt", 2 ))  { out[o++] = '<'; i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp( ent, L"gt", 2 ))  { out[o++] = '>'; i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp( ent, L"quot", 4 )) { out[o++] = '"'; i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp( ent, L"apos", 4 )) { out[o++] = '\''; i = semi + 1; continue; }
                if (elen >= 2 && ent[0] == '#')
                {
                    UINT32 cp = 0;
                    size_t k;
                    BOOL ok = TRUE;
                    if (ent[1] == 'x' || ent[1] == 'X')
                    {
                        if (elen < 3) ok = FALSE;
                        for (k = 2; ok && k < elen; k++)
                        {
                            WCHAR ch = ent[k];
                            cp <<= 4;
                            if (ch >= '0' && ch <= '9') cp |= ch - '0';
                            else if (ch >= 'a' && ch <= 'f') cp |= ch - 'a' + 10;
                            else if (ch >= 'A' && ch <= 'F') cp |= ch - 'A' + 10;
                            else ok = FALSE;
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    else
                    {
                        for (k = 1; ok && k < elen; k++)
                        {
                            if (ent[k] < '0' || ent[k] > '9') { ok = FALSE; break; }
                            cp = cp * 10 + (ent[k] - '0');
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    if (ok && cp > 0 && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF))
                    {
                        if (cp <= 0xFFFF)
                        {
                            out[o++] = (WCHAR)cp;
                        }
                        else
                        {
                            UINT32 v = cp - 0x10000;
                            out[o++] = (WCHAR)(0xD800 + (v >> 10));
                            out[o++] = (WCHAR)(0xDC00 + (v & 0x3FF));
                        }
                        i = semi + 1;
                        continue;
                    }
                }
            }
        }
        out[o++] = src[i++];
    }
    out[o] = 0;
    return out;
}

static void xml_local_name( const WCHAR *raw, size_t raw_len, const WCHAR **local, size_t *local_len )
{
    size_t i, colon = raw_len;

    for (i = 0; i < raw_len; i++)
        if (raw[i] == ':') colon = i;

    if (colon < raw_len)
    {
        *local = raw + colon + 1;
        *local_len = raw_len - colon - 1;
    }
    else
    {
        *local = raw;
        *local_len = raw_len;
    }
}

static BOOL xml_name_eq( const WCHAR *a, size_t alen, const WCHAR *b )
{
    size_t blen = wcslen( b );
    return alen == blen && !wcsncmp( a, b, alen );
}

static void free_parsed_manifest_identity( struct parsed_manifest_identity *info )
{
    UINT32 i;

    RtlFreeHeap( GetProcessHeap(), 0, info->publisher );
    for (i = 0; i < info->app_count; i++)
    {
        RtlFreeHeap( GetProcessHeap(), 0, info->apps[i].executable );
        RtlFreeHeap( GetProcessHeap(), 0, info->apps[i].entry_point );
    }
    memset( info, 0, sizeof(*info) );
}

static BOOL parse_appx_manifest_xml( const WCHAR *xml, SIZE_T xml_len, struct parsed_manifest_identity *out )
{
    const WCHAR *p = xml, *end = xml + xml_len;
    const WCHAR *stack_ptr[APPX_MAX_XML_DEPTH];
    size_t stack_len[APPX_MAX_XML_DEPTH];
    int depth = 0;

    memset( out, 0, sizeof(*out) );
    out->arch = PROCESSOR_ARCHITECTURE_NEUTRAL;

    while (p < end)
    {
        const WCHAR *lt;

        for (lt = p; lt < end && *lt != '<'; lt++) {}
        if (lt >= end) break;
        p = lt + 1;
        if (p >= end) break;

        /* Comment, CDATA, or DOCTYPE */
        if (*p == '!')
        {
            if (end - p >= 3 && p[1] == '-' && p[2] == '-')
            {
                p += 3;
                while (end - p >= 3 && !(p[0] == '-' && p[1] == '-' && p[2] == '>')) p++;
                if (end - p >= 3) p += 3;
                else { free_parsed_manifest_identity( out ); return FALSE; }
            }
            else if (end - p >= 8 && !wcsncmp( p + 1, L"[CDATA[", 7 ))
            {
                p += 8;
                while (end - p >= 3 && !(p[0] == ']' && p[1] == ']' && p[2] == '>')) p++;
                if (end - p >= 3) p += 3;
                else { free_parsed_manifest_identity( out ); return FALSE; }
            }
            else
            {
                while (p < end && *p != '>') p++;
                if (p < end) p++;
                else { free_parsed_manifest_identity( out ); return FALSE; }
            }
            continue;
        }

        /* Processing instruction */
        if (*p == '?')
        {
            p++;
            while (end - p >= 2 && !(p[0] == '?' && p[1] == '>')) p++;
            if (end - p >= 2) p += 2;
            else { free_parsed_manifest_identity( out ); return FALSE; }
            continue;
        }

        /* Closing tag */
        if (*p == '/')
        {
            p++;
            while (p < end && *p != '>') p++;
            if (p < end) p++;
            else { free_parsed_manifest_identity( out ); return FALSE; }
            if (depth > 0) depth--;
            continue;
        }

        /* Opening tag */
        {
            const WCHAR *tag_start = p, *local_tag;
            size_t tag_len, local_len;
            BOOL self_closing = FALSE, tag_closed = FALSE;
            BOOL is_identity = FALSE, is_application = FALSE;
            BOOL has_name = FALSE, has_pub = FALSE, has_ver = FALSE;
            WCHAR *id_name = NULL, *id_pub = NULL, *id_ver = NULL, *id_arch = NULL, *id_res = NULL;
            WCHAR *app_id = NULL, *app_exe = NULL, *app_ep = NULL;

            while (p < end && !is_xml_space( *p ) && *p != '>' && *p != '/') p++;
            tag_len = p - tag_start;
            xml_local_name( tag_start, tag_len, &local_tag, &local_len );

            if (depth == 1 && xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
                xml_name_eq( local_tag, local_len, L"Identity" ))
            {
                is_identity = TRUE;
            }
            else if (depth == 2 && xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
                     xml_name_eq( stack_ptr[1], stack_len[1], L"Applications" ) &&
                     xml_name_eq( local_tag, local_len, L"Application" ))
            {
                is_application = TRUE;
            }

            /* Parse attributes */
            while (p < end)
            {
                const WCHAR *aname_start, *alocal, *val_start;
                size_t aname_len, alocal_len, val_len;
                WCHAR quote;

                while (p < end && is_xml_space( *p )) p++;
                if (p >= end) break;
                if (*p == '/')
                {
                    self_closing = TRUE;
                    p++;
                    while (p < end && *p != '>') p++;
                    if (p < end)
                    {
                        tag_closed = TRUE;
                        p++;
                    }
                    break;
                }
                if (*p == '>')
                {
                    tag_closed = TRUE;
                    p++;
                    break;
                }

                aname_start = p;
                while (p < end && !is_xml_space( *p ) && *p != '=' && *p != '>' && *p != '/') p++;
                aname_len = p - aname_start;
                while (p < end && is_xml_space( *p )) p++;
                if (p >= end || *p != '=')
                {
                    while (p < end && *p != '>' && *p != '/' && !is_xml_space( *p )) p++;
                    continue;
                }
                p++;
                while (p < end && is_xml_space( *p )) p++;
                if (p >= end || (*p != '"' && *p != '\''))
                {
                    while (p < end && !is_xml_space( *p ) && *p != '>' && *p != '/') p++;
                    continue;
                }
                quote = *p++;
                val_start = p;
                while (p < end && *p != quote) p++;
                if (p >= end) break;
                val_len = p - val_start;
                p++;

                if (aname_len >= 5 && !wcsncmp( aname_start, L"xmlns", 5 ) &&
                    (aname_len == 5 || aname_start[5] == ':'))
                    continue;

                xml_local_name( aname_start, aname_len, &alocal, &alocal_len );

                if (is_identity)
                {
                    if (xml_name_eq( alocal, alocal_len, L"Name" ) && !id_name)
                        id_name = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Publisher" ) && !id_pub)
                        id_pub = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Version" ) && !id_ver)
                        id_ver = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"ProcessorArchitecture" ) && !id_arch)
                        id_arch = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"ResourceId" ) && !id_res)
                        id_res = xml_unescape_dup( val_start, val_len );
                }
                else if (is_application)
                {
                    if (xml_name_eq( alocal, alocal_len, L"Id" ) && !app_id)
                        app_id = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Executable" ) && !app_exe)
                        app_exe = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"EntryPoint" ) && !app_ep)
                        app_ep = xml_unescape_dup( val_start, val_len );
                }
            }

            if (!tag_closed)
            {
                RtlFreeHeap( GetProcessHeap(), 0, id_name );
                RtlFreeHeap( GetProcessHeap(), 0, id_pub );
                RtlFreeHeap( GetProcessHeap(), 0, id_ver );
                RtlFreeHeap( GetProcessHeap(), 0, id_arch );
                RtlFreeHeap( GetProcessHeap(), 0, id_res );
                RtlFreeHeap( GetProcessHeap(), 0, app_id );
                RtlFreeHeap( GetProcessHeap(), 0, app_exe );
                RtlFreeHeap( GetProcessHeap(), 0, app_ep );
                free_parsed_manifest_identity( out );
                return FALSE;
            }

            if (is_identity && !out->has_identity)
            {
                UINT32 arch = PROCESSOR_ARCHITECTURE_NEUTRAL;
                PACKAGE_VERSION ver;
                WCHAR pub_id[14];
                BOOL ok = TRUE;

                if (id_arch && *id_arch)
                {
                    arch = processor_arch_from_string( id_arch, wcslen( id_arch ) );
                    if (arch == ~0u) ok = FALSE;
                }
                if (ok && id_name && is_valid_package_identifier( id_name, wcslen( id_name ), FALSE, 0 ))
                    has_name = TRUE;
                if (ok && id_pub && derive_publisher_id( id_pub, pub_id ))
                    has_pub = TRUE;
                if (ok && id_ver && parse_package_version( id_ver, wcslen( id_ver ), &ver ))
                    has_ver = TRUE;
                if (ok && id_res && *id_res && !is_valid_package_identifier( id_res, wcslen( id_res ), TRUE, arch ))
                    ok = FALSE;

                if (ok && has_name && has_pub && has_ver)
                {
                    wcscpy( out->name, id_name );
                    out->publisher = id_pub;
                    id_pub = NULL;
                    out->version = ver;
                    out->arch = arch;
                    if (id_res && *id_res) wcscpy( out->resource_id, id_res );
                    else out->resource_id[0] = 0;
                    memcpy( out->publisher_id, pub_id, sizeof(pub_id) );
                    out->has_identity = TRUE;
                }
            }
            else if (is_application && out->app_count < APPX_MAX_APPLICATIONS)
            {
                struct appx_app_entry *ae = &out->apps[out->app_count];
                if (app_id && is_valid_praid( app_id, wcslen( app_id ) ))
                    wcscpy( ae->id, app_id );
                else
                    wcscpy( ae->id, L"App" );
                ae->executable = app_exe;
                app_exe = NULL;
                ae->entry_point = app_ep;
                app_ep = NULL;
                out->app_count++;
            }

            RtlFreeHeap( GetProcessHeap(), 0, id_name );
            RtlFreeHeap( GetProcessHeap(), 0, id_pub );
            RtlFreeHeap( GetProcessHeap(), 0, id_ver );
            RtlFreeHeap( GetProcessHeap(), 0, id_arch );
            RtlFreeHeap( GetProcessHeap(), 0, id_res );
            RtlFreeHeap( GetProcessHeap(), 0, app_id );
            RtlFreeHeap( GetProcessHeap(), 0, app_exe );
            RtlFreeHeap( GetProcessHeap(), 0, app_ep );

            if (!self_closing)
            {
                if (depth >= APPX_MAX_XML_DEPTH)
                {
                    free_parsed_manifest_identity( out );
                    return FALSE;
                }
                stack_ptr[depth] = local_tag;
                stack_len[depth] = local_len;
                depth++;
            }
        }
    }

    if (!out->has_identity)
    {
        free_parsed_manifest_identity( out );
        return FALSE;
    }
    return TRUE;
}

static BOOL rel_path_eq_ci( const WCHAR *a, const WCHAR *b )
{
    if (!a || !b) return FALSE;
    while (a[0] == '.' && (a[1] == '\\' || a[1] == '/')) a += 2;
    while (*a == '\\' || *a == '/') a++;
    while (b[0] == '.' && (b[1] == '\\' || b[1] == '/')) b += 2;
    while (*b == '\\' || *b == '/') b++;

    while (*a && *b)
    {
        WCHAR ca = (*a == '/') ? '\\' : ascii_tolower( *a );
        WCHAR cb = (*b == '/') ? '\\' : ascii_tolower( *b );
        if (ca != cb) return FALSE;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

static BOOL get_exe_path( WCHAR **out_path )
{
    UNICODE_STRING *img = &NtCurrentTeb()->Peb->ProcessParameters->ImagePathName;
    const WCHAR *src;
    size_t len;
    WCHAR *buf;

    if (!img->Buffer || !img->Length) return FALSE;
    src = img->Buffer;
    len = img->Length / sizeof(WCHAR);

    if (len >= 4 && src[0] == '\\' && src[1] == '?' && src[2] == '?' && src[3] == '\\')
    {
        src += 4;
        len -= 4;
    }

    buf = RtlAllocateHeap( GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR) );
    if (!buf) return FALSE;
    memcpy( buf, src, len * sizeof(WCHAR) );
    buf[len] = 0;
    *out_path = buf;
    return TRUE;
}

static BOOL parent_directory( const WCHAR *path, WCHAR **dir_out, const WCHAR **rel_out )
{
    size_t len = wcslen( path ), cut;
    WCHAR *dir;

    while (len > 0 && (path[len - 1] == '\\' || path[len - 1] == '/')) len--;
    cut = len;
    while (cut > 0 && path[cut - 1] != '\\' && path[cut - 1] != '/') cut--;
    if (cut == 0) return FALSE;

    /* Preserve drive root like C:\ */
    if (cut == 3 && path[1] == ':')
    {
        dir = RtlAllocateHeap( GetProcessHeap(), 0, 4 * sizeof(WCHAR) );
        if (!dir) return FALSE;
        dir[0] = path[0];
        dir[1] = ':';
        dir[2] = '\\';
        dir[3] = 0;
        if (rel_out) *rel_out = path + 3;
        *dir_out = dir;
        return TRUE;
    }
    /* Cannot ascend past drive root */
    if (cut == 2 && path[1] == ':') return FALSE;

    dir = RtlAllocateHeap( GetProcessHeap(), 0, cut * sizeof(WCHAR) );
    if (!dir) return FALSE;
    memcpy( dir, path, (cut - 1) * sizeof(WCHAR) );
    dir[cut - 1] = 0;
    if (rel_out) *rel_out = path + cut;
    *dir_out = dir;
    return TRUE;
}

static WCHAR *join_manifest_path( const WCHAR *dir )
{
    static const WCHAR manifestW[] = L"AppxManifest.xml";
    size_t dlen = wcslen( dir );
    BOOL need_sep = (dlen > 0 && dir[dlen - 1] != '\\' && dir[dlen - 1] != '/');
    WCHAR *out = RtlAllocateHeap( GetProcessHeap(), 0,
                                  (dlen + (need_sep ? 1 : 0) + ARRAY_SIZE(manifestW)) * sizeof(WCHAR) );
    if (!out) return NULL;
    memcpy( out, dir, dlen * sizeof(WCHAR) );
    if (need_sep) out[dlen++] = '\\';
    memcpy( out + dlen, manifestW, sizeof(manifestW) );
    return out;
}

static BOOL try_load_manifest_identity( const WCHAR *manifest_path, const WCHAR *exe_rel_path,
                                        const WCHAR *env_appid, BOOL require_exe_match,
                                        struct ntdll_package_identity *out )
{
    WCHAR *xml = NULL;
    SIZE_T xml_len = 0;
    struct parsed_manifest_identity *parsed;
    UINT32 i;
    int selected = -1;

    if (!ntdll_read_manifest_file( manifest_path, &xml, &xml_len ))
        return FALSE;

    parsed = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*parsed) );
    if (!parsed)
    {
        RtlFreeHeap( GetProcessHeap(), 0, xml );
        return FALSE;
    }

    if (!parse_appx_manifest_xml( xml, xml_len, parsed ))
    {
        RtlFreeHeap( GetProcessHeap(), 0, parsed );
        RtlFreeHeap( GetProcessHeap(), 0, xml );
        return FALSE;
    }
    RtlFreeHeap( GetProcessHeap(), 0, xml );

    if (require_exe_match)
    {
        BOOL matched = FALSE;
        for (i = 0; i < parsed->app_count; i++)
        {
            if (rel_path_eq_ci( parsed->apps[i].executable, exe_rel_path ))
            {
                selected = (int)i;
                matched = TRUE;
                break;
            }
        }
        if (!matched)
        {
            free_parsed_manifest_identity( parsed );
            RtlFreeHeap( GetProcessHeap(), 0, parsed );
            return FALSE;
        }
    }

    if (env_appid && *env_appid)
    {
        for (i = 0; i < parsed->app_count; i++)
        {
            if (!wcsicmp( parsed->apps[i].id, env_appid ))
            {
                selected = (int)i;
                break;
            }
        }
    }

    if (selected < 0 && exe_rel_path && *exe_rel_path)
    {
        for (i = 0; i < parsed->app_count; i++)
        {
            if (rel_path_eq_ci( parsed->apps[i].executable, exe_rel_path ))
            {
                selected = (int)i;
                break;
            }
        }
    }

    if (selected < 0 && parsed->app_count > 0)
        selected = 0;

    if (!format_full_name( parsed, out->full_name ))
    {
        free_parsed_manifest_identity( parsed );
        RtlFreeHeap( GetProcessHeap(), 0, parsed );
        return FALSE;
    }

    if (selected >= 0)
        wcscpy( out->praid, parsed->apps[selected].id );
    else if (env_appid && is_valid_praid( env_appid, wcslen( env_appid ) ))
        wcscpy( out->praid, env_appid );
    else
        wcscpy( out->praid, L"App" );

    out->has_package = TRUE;
    out->flags = 1;
    free_parsed_manifest_identity( parsed );
    RtlFreeHeap( GetProcessHeap(), 0, parsed );
    return TRUE;
}

static WCHAR *ntdll_lookup_registered_package_path( const WCHAR *full_name )
{
    static const WCHAR hkcu_prefix[] = L"Software\\Wine\\AppX\\Packages\\";
    static const WCHAR hklm_prefix[] = L"\\Registry\\Machine\\Software\\Wine\\AppX\\Packages\\";
    static const WCHAR * const value_names[] = { L"Path", L"InstallLocation" };
    size_t fn_len = wcslen( full_name );
    int pass;

    for (pass = 0; pass < 2; pass++)
    {
        HANDLE root = NULL, key = NULL;
        OBJECT_ATTRIBUTES attr;
        UNICODE_STRING subkey;
        WCHAR *key_path;
        size_t prefix_len, i;
        NTSTATUS status;

        if (pass == 0)
        {
            if (RtlOpenCurrentUser( KEY_READ, &root ) != STATUS_SUCCESS) continue;
            prefix_len = ARRAY_SIZE(hkcu_prefix) - 1;
        }
        else
        {
            prefix_len = ARRAY_SIZE(hklm_prefix) - 1;
        }

        key_path = RtlAllocateHeap( GetProcessHeap(), 0, (prefix_len + fn_len + 1) * sizeof(WCHAR) );
        if (!key_path)
        {
            if (root) NtClose( root );
            return NULL;
        }
        memcpy( key_path, pass == 0 ? hkcu_prefix : hklm_prefix, prefix_len * sizeof(WCHAR) );
        memcpy( key_path + prefix_len, full_name, (fn_len + 1) * sizeof(WCHAR) );

        RtlInitUnicodeString( &subkey, key_path );
        InitializeObjectAttributes( &attr, &subkey, OBJ_CASE_INSENSITIVE, root, NULL );
        status = NtOpenKey( &key, KEY_READ, &attr );
        RtlFreeHeap( GetProcessHeap(), 0, key_path );
        if (root) NtClose( root );
        if (status != STATUS_SUCCESS) continue;

        for (i = 0; i < ARRAY_SIZE(value_names); i++)
        {
            UNICODE_STRING vname;
            union
            {
                KEY_VALUE_PARTIAL_INFORMATION info;
                BYTE buf[512];
            } stack_buf;
            KEY_VALUE_PARTIAL_INFORMATION *info = &stack_buf.info;
            ULONG res_len = 0;

            RtlInitUnicodeString( &vname, value_names[i] );
            status = NtQueryValueKey( key, &vname, KeyValuePartialInformation, info, sizeof(stack_buf), &res_len );
            if (status == STATUS_BUFFER_OVERFLOW || status == STATUS_BUFFER_TOO_SMALL)
            {
                if (res_len < offsetof(KEY_VALUE_PARTIAL_INFORMATION, Data) ||
                    res_len > APPX_MAX_PATH_CHARS * sizeof(WCHAR) + sizeof(*info))
                    continue;
                info = RtlAllocateHeap( GetProcessHeap(), 0, res_len );
                if (!info) continue;
                status = NtQueryValueKey( key, &vname, KeyValuePartialInformation, info, res_len, &res_len );
            }
            if (status == STATUS_SUCCESS &&
                res_len >= offsetof(KEY_VALUE_PARTIAL_INFORMATION, Data) &&
                info->DataLength <= res_len - offsetof(KEY_VALUE_PARTIAL_INFORMATION, Data) &&
                (info->Type == REG_SZ || info->Type == REG_EXPAND_SZ) &&
                info->DataLength >= sizeof(WCHAR))
            {
                size_t wchars = info->DataLength / sizeof(WCHAR);
                const WCHAR *src = (const WCHAR *)info->Data;
                WCHAR *ret;

                while (wchars > 0 && src[wchars - 1] == 0) wchars--;
                if (wchars > 0)
                {
                    ret = RtlAllocateHeap( GetProcessHeap(), 0, (wchars + 1) * sizeof(WCHAR) );
                    if (ret)
                    {
                        memcpy( ret, src, wchars * sizeof(WCHAR) );
                        ret[wchars] = 0;
                        if (info != &stack_buf.info) RtlFreeHeap( GetProcessHeap(), 0, info );
                        NtClose( key );
                        return ret;
                    }
                }
            }
            if (info != &stack_buf.info) RtlFreeHeap( GetProcessHeap(), 0, info );
        }
        NtClose( key );
    }
    return NULL;
}

static DWORD WINAPI init_process_package_identity( RTL_RUN_ONCE *once, void *param, void **context )
{
    WCHAR *env_manifest = NULL, *env_appid = NULL, *env_fullname = NULL, *env_pkgpath = NULL;
    WCHAR *exe_path = NULL, *exe_dir = NULL, *parent_dir = NULL, *manifest_path = NULL;
    const WCHAR *exe_rel = NULL;

    memset( &process_package_identity, 0, sizeof(process_package_identity) );

    env_appid = ntdll_query_env_var( L"WINE_APPX_APPID" );
    env_manifest = ntdll_query_env_var( L"WINE_APPX_MANIFEST" );
    get_exe_path( &exe_path );

    /* Priority 1: Explicit WINE_APPX_MANIFEST override */
    if (env_manifest)
    {
        WCHAR *mroot = NULL;
        const WCHAR *rel = NULL;
        if (exe_path && parent_directory( env_manifest, &mroot, NULL ))
        {
            size_t rlen = wcslen( mroot );
            if (rlen > 0 && !wcsnicmp( exe_path, mroot, rlen ))
            {
                if (mroot[rlen - 1] == '\\' || mroot[rlen - 1] == '/')
                    rel = exe_path + rlen;
                else if (exe_path[rlen] == '\\' || exe_path[rlen] == '/')
                    rel = exe_path + rlen + 1;
            }
            RtlFreeHeap( GetProcessHeap(), 0, mroot );
        }
        try_load_manifest_identity( env_manifest, rel, env_appid, FALSE, &process_package_identity );
        goto done;
    }

    /* Priority 2: Adjacent <ExeDir>\AppxManifest.xml or <ExeDir>\..\AppxManifest.xml */
    if (exe_path && parent_directory( exe_path, &exe_dir, &exe_rel ))
    {
        if ((manifest_path = join_manifest_path( exe_dir )))
        {
            if (try_load_manifest_identity( manifest_path, exe_rel, env_appid, FALSE,
                                            &process_package_identity ))
                goto done;
            RtlFreeHeap( GetProcessHeap(), 0, manifest_path );
            manifest_path = NULL;
        }

        if (parent_directory( exe_dir, &parent_dir, NULL ))
        {
            size_t plen = wcslen( parent_dir );
            const WCHAR *sub_rel = exe_path + plen;
            while (*sub_rel == '\\' || *sub_rel == '/') sub_rel++;

            if ((manifest_path = join_manifest_path( parent_dir )))
            {
                if (try_load_manifest_identity( manifest_path, sub_rel, env_appid, TRUE,
                                                &process_package_identity ))
                    goto done;
                RtlFreeHeap( GetProcessHeap(), 0, manifest_path );
                manifest_path = NULL;
            }
        }
    }

    /* Priority 3: Explicit WINE_PACKAGE_FULL_NAME override */
    env_fullname = ntdll_query_env_var( L"WINE_PACKAGE_FULL_NAME" );
    if (env_fullname && validate_package_full_name( env_fullname ))
    {
        env_pkgpath = ntdll_query_env_var( L"WINE_PACKAGE_PATH" );
        if (!env_pkgpath)
            env_pkgpath = ntdll_lookup_registered_package_path( env_fullname );
        if (env_pkgpath && (manifest_path = join_manifest_path( env_pkgpath )))
        {
            if (try_load_manifest_identity( manifest_path, NULL, env_appid, FALSE,
                                            &process_package_identity ))
            {
                wcscpy( process_package_identity.full_name, env_fullname );
                goto done;
            }
        }
        wcscpy( process_package_identity.full_name, env_fullname );
        if (env_appid && is_valid_praid( env_appid, wcslen( env_appid ) ))
            wcscpy( process_package_identity.praid, env_appid );
        else
            wcscpy( process_package_identity.praid, L"App" );
        process_package_identity.has_package = TRUE;
        process_package_identity.flags = 1;
    }

done:
    RtlFreeHeap( GetProcessHeap(), 0, manifest_path );
    RtlFreeHeap( GetProcessHeap(), 0, parent_dir );
    RtlFreeHeap( GetProcessHeap(), 0, exe_dir );
    RtlFreeHeap( GetProcessHeap(), 0, exe_path );
    RtlFreeHeap( GetProcessHeap(), 0, env_pkgpath );
    RtlFreeHeap( GetProcessHeap(), 0, env_fullname );
    RtlFreeHeap( GetProcessHeap(), 0, env_manifest );
    RtlFreeHeap( GetProcessHeap(), 0, env_appid );
    return TRUE;
}

static NTSTATUS validate_token_is_current_process( HANDLE token, BOOL *is_current )
{
    TOKEN_STATISTICS tok_stats, cur_stats;
    ULONG retlen = 0;
    NTSTATUS status;

    *is_current = FALSE;
    if (!token) return STATUS_INVALID_HANDLE;

    status = NtQueryInformationToken( token, TokenStatistics, &tok_stats, sizeof(tok_stats), &retlen );
    if (status != STATUS_SUCCESS) return status;

    if (token == (HANDLE)(LONG_PTR)-4)
    {
        *is_current = TRUE;
        return STATUS_SUCCESS;
    }

    status = NtQueryInformationToken( (HANDLE)(LONG_PTR)-4, TokenStatistics, &cur_stats, sizeof(cur_stats), &retlen );
    if (status == STATUS_SUCCESS &&
        tok_stats.TokenId.LowPart == cur_stats.TokenId.LowPart &&
        tok_stats.TokenId.HighPart == cur_stats.TokenId.HighPart)
    {
        *is_current = TRUE;
    }
    return STATUS_SUCCESS;
}

/*********************************************************************
 *           RtlQueryPackageIdentityEx [NTDLL.@]
 */
NTSTATUS WINAPI RtlQueryPackageIdentityEx( HANDLE token, WCHAR *fullname, SIZE_T *fullname_size,
                                           WCHAR *appid, SIZE_T *appid_size,
                                           GUID *dynamic_id, ULONG64 *flags )
{
    BOOL is_current = FALSE, too_small = FALSE;
    SIZE_T fn_bytes, app_bytes;
    NTSTATUS status;

    TRACE( "(%p, %p, %p, %p, %p, %p, %p)\n", token, fullname, fullname_size,
           appid, appid_size, dynamic_id, flags );

    status = validate_token_is_current_process( token, &is_current );
    if (status != STATUS_SUCCESS) return status;

    if ((fullname && !fullname_size) || (!fullname && fullname_size && *fullname_size))
        return STATUS_INVALID_PARAMETER;
    if ((appid && !appid_size) || (!appid && appid_size && *appid_size))
        return STATUS_INVALID_PARAMETER;

    RtlRunOnceExecuteOnce( &package_identity_once, init_process_package_identity, NULL, NULL );

    if (!is_current || !process_package_identity.has_package)
        return STATUS_NOT_FOUND;

    fn_bytes  = (wcslen( process_package_identity.full_name ) + 1) * sizeof(WCHAR);
    app_bytes = (wcslen( process_package_identity.praid ) + 1) * sizeof(WCHAR);

    if (fullname_size && *fullname_size < fn_bytes) too_small = TRUE;
    if (appid_size && *appid_size < app_bytes) too_small = TRUE;

    if (too_small)
    {
        if (fullname_size) *fullname_size = fn_bytes;
        if (appid_size) *appid_size = app_bytes;
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (fullname_size)
    {
        memcpy( fullname, process_package_identity.full_name, fn_bytes );
        *fullname_size = fn_bytes;
    }
    if (appid_size)
    {
        memcpy( appid, process_package_identity.praid, app_bytes );
        *appid_size = app_bytes;
    }
    if (dynamic_id)
        memset( dynamic_id, 0, sizeof(*dynamic_id) );
    if (flags)
        *flags = process_package_identity.flags;

    return STATUS_SUCCESS;
}

/*********************************************************************
 *           RtlQueryPackageIdentity [NTDLL.@]
 */
NTSTATUS WINAPI RtlQueryPackageIdentity( HANDLE token, WCHAR *fullname, SIZE_T *fullname_size,
                                         WCHAR *appid, SIZE_T *appid_size, BOOLEAN *packaged )
{
    ULONG64 flags = 0;
    NTSTATUS status;

    TRACE( "(%p, %p, %p, %p, %p, %p)\n", token, fullname, fullname_size, appid, appid_size, packaged );

    status = RtlQueryPackageIdentityEx( token, fullname, fullname_size, appid, appid_size, NULL, &flags );
    if (status == STATUS_SUCCESS && packaged)
        *packaged = (flags != 0);
    return status;
}
