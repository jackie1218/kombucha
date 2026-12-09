/*
 * Data Protection API (dpapi.dll)
 *
 * Copyright (C) 2026 Kombucha Contributors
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
#include <stdio.h>
#include <string.h>

#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winternl.h"
#undef WIN32_NO_STATUS
#include "ntstatus.h"
#include "bcrypt.h"
#include "dpapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dpapi);

/* Standard DPAPI Provider GUID: {df9d8cd0-1501-11d1-8c7a-00c04fc297eb} */
static const GUID DPAPI_PROVIDER_GUID =
    { 0xdf9d8cd0, 0x1501, 0x11d1, { 0x8c, 0x7a, 0x00, 0xc0, 0x4f, 0xc2, 0x97, 0xeb } };

#define DPAPI_MASTER_KEY_LEN        64
#define DPAPI_SALT_LEN              16
#define DPAPI_MAX_SALT_LEN          32
#define DPAPI_MEM_KEY_LEN           32
#define DPAPI_PROMPT_REQUIRED_BIT   0x00010000

static CRITICAL_SECTION dpapi_cs;
static CRITICAL_SECTION_DEBUG dpapi_cs_debug =
{
    0, 0, &dpapi_cs,
    { &dpapi_cs_debug.ProcessLocksList, &dpapi_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": dpapi_cs") }
};
static CRITICAL_SECTION dpapi_cs = { &dpapi_cs_debug, -1, 0, 0, 0, 0 };

static BOOL same_proc_key_ready;
static BYTE same_proc_key[DPAPI_MEM_KEY_LEN];

static HANDLE acquire_store_lock(void)
{
    HANDLE mutex = CreateMutexW( NULL, FALSE, L"Local\\WineDPAPIStoreLock" );
    if (mutex)
        WaitForSingleObject( mutex, INFINITE );
    else
        EnterCriticalSection( &dpapi_cs );
    return mutex;
}

static void release_store_lock( HANDLE mutex )
{
    if (mutex)
    {
        ReleaseMutex( mutex );
        CloseHandle( mutex );
    }
    else
    {
        LeaveCriticalSection( &dpapi_cs );
    }
}

static void format_guid_w( const GUID *guid, WCHAR buf[40] )
{
    swprintf( buf, 40, L"%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",
              guid->Data1, guid->Data2, guid->Data3,
              guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3],
              guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7] );
}

static BOOL gen_random( BYTE *buf, DWORD len )
{
    return BCRYPT_SUCCESS( BCryptGenRandom( NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG ) );
}

static BOOL hmac_compute( const WCHAR *hash_alg, const BYTE *key, DWORD key_len,
                          const BYTE * const *chunks, const DWORD *chunk_lens, DWORD num_chunks,
                          BYTE *out, DWORD out_len )
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    NTSTATUS status;
    DWORD i;

    status = BCryptOpenAlgorithmProvider( &alg, hash_alg, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG );
    if (!BCRYPT_SUCCESS( status )) return FALSE;

    status = BCryptCreateHash( alg, &hash, NULL, 0, (UCHAR *)key, key_len, 0 );
    if (BCRYPT_SUCCESS( status ))
    {
        for (i = 0; i < num_chunks && BCRYPT_SUCCESS( status ); i++)
        {
            if (chunk_lens[i] > 0)
                status = BCryptHashData( hash, (UCHAR *)chunks[i], chunk_lens[i], 0 );
        }
        if (BCRYPT_SUCCESS( status ))
            status = BCryptFinishHash( hash, out, out_len, 0 );
        BCryptDestroyHash( hash );
    }

    BCryptCloseAlgorithmProvider( alg, 0 );
    return BCRYPT_SUCCESS( status );
}

static BOOL sha512_hash_chunks( const BYTE * const *chunks, const DWORD *chunk_lens, DWORD num_chunks,
                                BYTE out[64] )
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    NTSTATUS status;
    DWORD i;

    status = BCryptOpenAlgorithmProvider( &alg, BCRYPT_SHA512_ALGORITHM, NULL, 0 );
    if (!BCRYPT_SUCCESS( status )) return FALSE;

    status = BCryptCreateHash( alg, &hash, NULL, 0, NULL, 0, 0 );
    if (BCRYPT_SUCCESS( status ))
    {
        for (i = 0; i < num_chunks && BCRYPT_SUCCESS( status ); i++)
        {
            if (chunk_lens[i] > 0)
                status = BCryptHashData( hash, (UCHAR *)chunks[i], chunk_lens[i], 0 );
        }
        if (BCRYPT_SUCCESS( status ))
            status = BCryptFinishHash( hash, out, 64, 0 );
        BCryptDestroyHash( hash );
    }

    BCryptCloseAlgorithmProvider( alg, 0 );
    return BCRYPT_SUCCESS( status );
}

static BOOL constant_time_equal( const BYTE *a, const BYTE *b, DWORD len )
{
    volatile BYTE diff = 0;
    DWORD i;

    for (i = 0; i < len; i++)
        diff |= a[i] ^ b[i];
    return diff == 0;
}

static HKEY open_dpapi_root( BOOL machine_scope, BOOL writable )
{
    REGSAM sam = (writable ? (KEY_READ | KEY_WRITE) : KEY_READ) | KEY_WOW64_64KEY;
    HKEY hkey = NULL;
    LONG ret;

    if (machine_scope)
    {
        if (writable)
            ret = RegCreateKeyExW( HKEY_LOCAL_MACHINE, L"Software\\Wine\\DPAPI", 0, NULL, 0, sam, NULL, &hkey, NULL );
        else
            ret = RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"Software\\Wine\\DPAPI", 0, sam, &hkey );
        if (ret == ERROR_SUCCESS) return hkey;
    }

    if (writable)
        ret = RegCreateKeyExW( HKEY_CURRENT_USER, L"Software\\Wine\\DPAPI", 0, NULL, 0, sam, NULL, &hkey, NULL );
    else
        ret = RegOpenKeyExW( HKEY_CURRENT_USER, L"Software\\Wine\\DPAPI", 0, sam, &hkey );
    return ret == ERROR_SUCCESS ? hkey : NULL;
}

static BOOL get_or_create_persistent_key( BOOL machine_scope, const WCHAR *value_name,
                                          BYTE *key_out, DWORD key_len )
{
    HANDLE lock = acquire_store_lock();
    HKEY root;
    DWORD type = 0, size = key_len;
    BOOL ok = FALSE;

    root = open_dpapi_root( machine_scope, TRUE );
    if (root)
    {
        if (RegQueryValueExW( root, value_name, NULL, &type, key_out, &size ) == ERROR_SUCCESS &&
            type == REG_BINARY && size == key_len)
        {
            ok = TRUE;
        }
        else if (gen_random( key_out, key_len ) &&
                 RegSetValueExW( root, value_name, 0, REG_BINARY, key_out, key_len ) == ERROR_SUCCESS)
        {
            ok = TRUE;
        }
        RegCloseKey( root );
    }

    release_store_lock( lock );
    return ok;
}

static BOOL get_or_create_master_key( BOOL machine_scope, BOOL force_rotate,
                                      GUID *guid_out, BYTE key_out[DPAPI_MASTER_KEY_LEN] )
{
    const WCHAR *active_name = machine_scope ? L"ActiveMachineKeyGuid" : L"ActiveUserKeyGuid";
    const WCHAR *subkey_name = machine_scope ? L"MachineKeys" : L"UserKeys";
    HANDLE lock = acquire_store_lock();
    HKEY root = NULL, keys_hkey = NULL;
    WCHAR guid_str[40];
    DWORD type, size;
    BOOL ok = FALSE;

    root = open_dpapi_root( machine_scope, TRUE );
    if (!root) goto done;

    if (RegCreateKeyExW( root, subkey_name, 0, NULL, 0,
                         KEY_READ | KEY_WRITE | KEY_WOW64_64KEY, NULL, &keys_hkey, NULL ) != ERROR_SUCCESS)
        goto done;

    if (!force_rotate)
    {
        size = sizeof(*guid_out);
        if (RegQueryValueExW( root, active_name, NULL, &type, (BYTE *)guid_out, &size ) == ERROR_SUCCESS &&
            type == REG_BINARY && size == sizeof(*guid_out))
        {
            format_guid_w( guid_out, guid_str );
            size = DPAPI_MASTER_KEY_LEN;
            if (RegQueryValueExW( keys_hkey, guid_str, NULL, &type, key_out, &size ) == ERROR_SUCCESS &&
                type == REG_BINARY && size == DPAPI_MASTER_KEY_LEN)
            {
                ok = TRUE;
                goto done;
            }
        }
    }

    if (gen_random( (BYTE *)guid_out, sizeof(*guid_out) ) &&
        gen_random( key_out, DPAPI_MASTER_KEY_LEN ))
    {
        /* RFC 4122 version 4 UUID bits */
        guid_out->Data3 = (guid_out->Data3 & 0x0fff) | 0x4000;
        guid_out->Data4[0] = (guid_out->Data4[0] & 0x3f) | 0x80;
        format_guid_w( guid_out, guid_str );

        if (RegSetValueExW( keys_hkey, guid_str, 0, REG_BINARY, key_out, DPAPI_MASTER_KEY_LEN ) == ERROR_SUCCESS &&
            RegSetValueExW( root, active_name, 0, REG_BINARY, (const BYTE *)guid_out, sizeof(*guid_out) ) == ERROR_SUCCESS)
        {
            ok = TRUE;
        }
    }

done:
    if (keys_hkey) RegCloseKey( keys_hkey );
    if (root) RegCloseKey( root );
    release_store_lock( lock );
    return ok;
}

static BOOL lookup_master_key( BOOL machine_scope, const GUID *guid, BYTE key_out[DPAPI_MASTER_KEY_LEN] )
{
    const WCHAR *subkey_name = machine_scope ? L"MachineKeys" : L"UserKeys";
    HANDLE lock = acquire_store_lock();
    HKEY root = NULL, keys_hkey = NULL;
    WCHAR guid_str[40];
    DWORD type = 0, size = DPAPI_MASTER_KEY_LEN;
    BOOL ok = FALSE;

    format_guid_w( guid, guid_str );

    if (machine_scope)
    {
        if (RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"Software\\Wine\\DPAPI", 0,
                           KEY_READ | KEY_WOW64_64KEY, &root ) == ERROR_SUCCESS)
        {
            if (RegOpenKeyExW( root, subkey_name, 0, KEY_READ | KEY_WOW64_64KEY, &keys_hkey ) == ERROR_SUCCESS)
            {
                if (RegQueryValueExW( keys_hkey, guid_str, NULL, &type, key_out, &size ) == ERROR_SUCCESS &&
                    type == REG_BINARY && size == DPAPI_MASTER_KEY_LEN)
                    ok = TRUE;
                RegCloseKey( keys_hkey );
                keys_hkey = NULL;
            }
            RegCloseKey( root );
            root = NULL;
        }
    }

    if (!ok)
    {
        if (RegOpenKeyExW( HKEY_CURRENT_USER, L"Software\\Wine\\DPAPI", 0,
                           KEY_READ | KEY_WOW64_64KEY, &root ) == ERROR_SUCCESS)
        {
            if (RegOpenKeyExW( root, subkey_name, 0, KEY_READ | KEY_WOW64_64KEY, &keys_hkey ) == ERROR_SUCCESS)
            {
                size = DPAPI_MASTER_KEY_LEN;
                if (RegQueryValueExW( keys_hkey, guid_str, NULL, &type, key_out, &size ) == ERROR_SUCCESS &&
                    type == REG_BINARY && size == DPAPI_MASTER_KEY_LEN)
                    ok = TRUE;
                RegCloseKey( keys_hkey );
            }
            RegCloseKey( root );
        }
    }

    release_store_lock( lock );
    return ok;
}

static BOOL get_memory_scope_key( DWORD scope, BYTE aes_key[32], BYTE aes_iv[16] )
{
    BYTE raw_key[DPAPI_MEM_KEY_LEN];
    BYTE digest[64];
    const BYTE *chunks[2];
    DWORD lens[2];
    static const char tag_same_proc[]  = "DPAPI-MEM-SAME-PROCESS";
    static const char tag_cross_proc[] = "DPAPI-MEM-CROSS-PROCESS";
    static const char tag_same_logon[] = "DPAPI-MEM-SAME-LOGON";
    static const char tag_for_system[] = "DPAPI-MEM-FOR-SYSTEM";
    const char *tag;
    BOOL ok = FALSE;

    switch (scope)
    {
    case CRYPTPROTECTMEMORY_SAME_PROCESS:
        EnterCriticalSection( &dpapi_cs );
        if (!same_proc_key_ready)
        {
            if (gen_random( same_proc_key, sizeof(same_proc_key) ))
                same_proc_key_ready = TRUE;
        }
        if (same_proc_key_ready)
        {
            memcpy( raw_key, same_proc_key, sizeof(raw_key) );
            ok = TRUE;
        }
        LeaveCriticalSection( &dpapi_cs );
        tag = tag_same_proc;
        break;

    case CRYPTPROTECTMEMORY_CROSS_PROCESS:
        ok = get_or_create_persistent_key( TRUE, L"MemKeyCrossProcess", raw_key, sizeof(raw_key) );
        tag = tag_cross_proc;
        break;

    case CRYPTPROTECTMEMORY_SAME_LOGON:
        ok = get_or_create_persistent_key( FALSE, L"MemKeySameLogon", raw_key, sizeof(raw_key) );
        tag = tag_same_logon;
        break;

    case CRYPTPROTECTMEMORY_FOR_SYSTEM:
        ok = get_or_create_persistent_key( TRUE, L"MemKeyForSystem", raw_key, sizeof(raw_key) );
        tag = tag_for_system;
        break;

    default:
        return FALSE;
    }

    if (!ok) return FALSE;

    chunks[0] = raw_key;
    lens[0] = sizeof(raw_key);
    chunks[1] = (const BYTE *)tag;
    lens[1] = strlen( tag ) + 1;

    ok = sha512_hash_chunks( chunks, lens, 2, digest );
    if (ok)
    {
        memcpy( aes_key, digest, 32 );
        memcpy( aes_iv, digest + 32, 16 );
    }

    SecureZeroMemory( raw_key, sizeof(raw_key) );
    SecureZeroMemory( digest, sizeof(digest) );
    return ok;
}

static NTSTATUS crypt_memory_inplace( void *data, ULONG len, ULONG flags, BOOL encrypt )
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BYTE aes_key[32], iv[16];
    BYTE *tmp = NULL;
    ULONG out_len = 0;
    NTSTATUS status;

    switch (flags)
    {
    case CRYPTPROTECTMEMORY_SAME_PROCESS:
    case CRYPTPROTECTMEMORY_CROSS_PROCESS:
    case CRYPTPROTECTMEMORY_SAME_LOGON:
    case CRYPTPROTECTMEMORY_FOR_SYSTEM:
        break;
    default:
        return STATUS_INVALID_PARAMETER;
    }

    if (len % CRYPTPROTECTMEMORY_BLOCK_SIZE != 0)
        return STATUS_INVALID_PARAMETER;

    if (len == 0)
        return STATUS_SUCCESS;

    if (!data)
        return STATUS_INVALID_PARAMETER;

    if (!get_memory_scope_key( flags, aes_key, iv ))
        return STATUS_INTERNAL_ERROR;

    status = BCryptOpenAlgorithmProvider( &alg, BCRYPT_AES_ALGORITHM, NULL, 0 );
    if (!BCRYPT_SUCCESS( status )) goto done;

    status = BCryptSetProperty( alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_CBC,
                                sizeof(BCRYPT_CHAIN_MODE_CBC), 0 );
    if (!BCRYPT_SUCCESS( status )) goto done;

    status = BCryptGenerateSymmetricKey( alg, &key, NULL, 0, aes_key, sizeof(aes_key), 0 );
    if (!BCRYPT_SUCCESS( status )) goto done;

    tmp = HeapAlloc( GetProcessHeap(), 0, len );
    if (!tmp)
    {
        status = STATUS_NO_MEMORY;
        goto done;
    }

    if (encrypt)
        status = BCryptEncrypt( key, data, len, NULL, iv, sizeof(iv), tmp, len, &out_len, 0 );
    else
        status = BCryptDecrypt( key, data, len, NULL, iv, sizeof(iv), tmp, len, &out_len, 0 );

    if (BCRYPT_SUCCESS( status ))
    {
        if (out_len == len)
            memcpy( data, tmp, len );
        else
            status = STATUS_INTERNAL_ERROR;
    }

done:
    if (tmp)
    {
        SecureZeroMemory( tmp, len );
        HeapFree( GetProcessHeap(), 0, tmp );
    }
    if (key) BCryptDestroyKey( key );
    if (alg) BCryptCloseAlgorithmProvider( alg, 0 );
    SecureZeroMemory( aes_key, sizeof(aes_key) );
    SecureZeroMemory( iv, sizeof(iv) );
    return status;
}

static BOOL derive_dpapi_keys_sha512( const BYTE master_key[DPAPI_MASTER_KEY_LEN],
                                      const BYTE *salt, DWORD cb_salt,
                                      const BYTE *entropy, DWORD cb_entropy,
                                      const BYTE *password, DWORD cb_password,
                                      BYTE enc_key[32], BYTE iv[16] )
{
    static const BYTE label[] = "DPAPI-ENC-KEY";
    const BYTE *chunks[6];
    DWORD lens[6];
    BYTE dk[64];
    BOOL ok;

    chunks[0] = salt;                     lens[0] = cb_salt;
    chunks[1] = label;                    lens[1] = sizeof(label);
    chunks[2] = (const BYTE *)&cb_entropy;  lens[2] = sizeof(DWORD);
    chunks[3] = entropy;                  lens[3] = cb_entropy;
    chunks[4] = (const BYTE *)&cb_password; lens[4] = sizeof(DWORD);
    chunks[5] = password;                 lens[5] = cb_password;

    ok = hmac_compute( BCRYPT_SHA512_ALGORITHM, master_key, DPAPI_MASTER_KEY_LEN,
                       chunks, lens, 6, dk, sizeof(dk) );
    if (ok)
    {
        memcpy( enc_key, dk, 32 );
        memcpy( iv, dk + 32, 16 );
    }
    SecureZeroMemory( dk, sizeof(dk) );
    return ok;
}

static BOOL derive_dpapi_keys_sha1_3des( const BYTE master_key[DPAPI_MASTER_KEY_LEN],
                                         const BYTE *salt, DWORD cb_salt,
                                         const BYTE *entropy, DWORD cb_entropy,
                                         const BYTE *password, DWORD cb_password,
                                         BYTE des3_key[24], BYTE iv[8] )
{
    static const BYTE label[] = "DPAPI-3DES-KEY";
    BYTE ctr1 = 1, ctr2 = 2;
    const BYTE *chunks[7];
    DWORD lens[7];
    BYTE dk[40];
    BOOL ok;

    chunks[0] = &ctr1;                    lens[0] = 1;
    chunks[1] = salt;                     lens[1] = cb_salt;
    chunks[2] = label;                    lens[2] = sizeof(label);
    chunks[3] = (const BYTE *)&cb_entropy;  lens[3] = sizeof(DWORD);
    chunks[4] = entropy;                  lens[4] = cb_entropy;
    chunks[5] = (const BYTE *)&cb_password; lens[5] = sizeof(DWORD);
    chunks[6] = password;                 lens[6] = cb_password;

    ok = hmac_compute( BCRYPT_SHA1_ALGORITHM, master_key, DPAPI_MASTER_KEY_LEN,
                       chunks, lens, 7, dk, 20 );
    if (ok)
    {
        chunks[0] = &ctr2;
        ok = hmac_compute( BCRYPT_SHA1_ALGORITHM, master_key, DPAPI_MASTER_KEY_LEN,
                           chunks, lens, 7, dk + 20, 20 );
    }
    if (ok)
    {
        memcpy( des3_key, dk, 24 );
        memcpy( iv, dk + 24, 8 );
    }
    SecureZeroMemory( dk, sizeof(dk) );
    return ok;
}

static BOOL compute_dpapi_sign( const WCHAR *hash_alg, DWORD hash_len,
                                const BYTE master_key[DPAPI_MASTER_KEY_LEN],
                                const BYTE *hmac2_salt, DWORD cb_hmac2_salt,
                                const BYTE *blob_prefix, DWORD blob_prefix_len,
                                const BYTE *entropy, DWORD cb_entropy,
                                const BYTE *password, DWORD cb_password,
                                BYTE *sign_out )
{
    static const BYTE mac_label[] = "DPAPI-MAC-KEY";
    const BYTE *key_chunks[2];
    DWORD key_lens[2];
    const BYTE *mac_chunks[5];
    DWORD mac_lens[5];
    BYTE mac_key[64];
    BOOL ok;

    key_chunks[0] = hmac2_salt; key_lens[0] = cb_hmac2_salt;
    key_chunks[1] = mac_label;  key_lens[1] = sizeof(mac_label);

    ok = hmac_compute( hash_alg, master_key, DPAPI_MASTER_KEY_LEN,
                       key_chunks, key_lens, 2, mac_key, hash_len );
    if (ok)
    {
        mac_chunks[0] = blob_prefix;               mac_lens[0] = blob_prefix_len;
        mac_chunks[1] = (const BYTE *)&cb_entropy;  mac_lens[1] = sizeof(DWORD);
        mac_chunks[2] = entropy;                   mac_lens[2] = cb_entropy;
        mac_chunks[3] = (const BYTE *)&cb_password; mac_lens[3] = sizeof(DWORD);
        mac_chunks[4] = password;                  mac_lens[4] = cb_password;

        ok = hmac_compute( hash_alg, mac_key, hash_len,
                           mac_chunks, mac_lens, 5, sign_out, hash_len );
    }

    SecureZeroMemory( mac_key, sizeof(mac_key) );
    return ok;
}

static BOOL read_dword_checked( const BYTE *buf, DWORD cb, DWORD *pos, DWORD *val )
{
    if (*pos > cb || cb - *pos < sizeof(DWORD)) return FALSE;
    memcpy( val, buf + *pos, sizeof(DWORD) );
    *pos += sizeof(DWORD);
    return TRUE;
}

static BOOL read_bytes_checked( const BYTE *buf, DWORD cb, DWORD *pos, DWORD len, const BYTE **ptr )
{
    if (*pos > cb || cb - *pos < len) return FALSE;
    *ptr = buf + *pos;
    *pos += len;
    return TRUE;
}

static void write_dword( BYTE **p, DWORD val )
{
    memcpy( *p, &val, sizeof(DWORD) );
    *p += sizeof(DWORD);
}

static void write_bytes( BYTE **p, const void *src, DWORD len )
{
    if (len)
    {
        memcpy( *p, src, len );
        *p += len;
    }
}

/***********************************************************************
 *      CryptProtectDataNoUI (dpapi.@)
 */
BOOL WINAPI CryptProtectDataNoUI( DATA_BLOB *pDataIn, LPCWSTR szDataDescr,
                                  DATA_BLOB *pOptionalEntropy, PVOID pvReserved,
                                  CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct, DWORD dwFlags,
                                  const BYTE *pbOptionalPassword, DWORD cbOptionalPassword,
                                  DATA_BLOB *pDataOut )
{
    SIZE_T descr_chars;
    DWORD saved_err = GetLastError();
    GUID master_guid;
    BYTE master_key[DPAPI_MASTER_KEY_LEN];
    BYTE salt[DPAPI_SALT_LEN], hmac2_salt[DPAPI_SALT_LEN];
    BYTE enc_key[32], iv[16], iv_copy[16], sign[64];
    const BYTE *entropy = NULL, *password = NULL;
    DWORD cb_entropy = 0, cb_password = 0;
    DWORD stored_flags, cb_descr, cipher_len = 0, total_len, sign_offset;
    ULONGLONG sign_offset64, total_len64;
    BYTE *cipher = NULL, *out_buf = NULL, *p;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BYTE dummy_plain = 0;
    BOOL machine_scope;
    NTSTATUS status;
    DWORD err = ERROR_INVALID_DATA;

    TRACE( "(%p, %s, %p, %p, %p, %#lx, %p, %lu, %p)\n",
           pDataIn, debugstr_w(szDataDescr), pOptionalEntropy, pvReserved,
           pPromptStruct, dwFlags, pbOptionalPassword, cbOptionalPassword, pDataOut );

    if (!pDataOut || !pDataIn || !pDataIn->pbData)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    pDataOut->cbData = 0;
    pDataOut->pbData = NULL;

    if (dwFlags & 0x20000000)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if ((dwFlags & CRYPTPROTECT_CRED_SYNC) && (dwFlags & 0x9ffffff7))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if ((dwFlags & CRYPTPROTECT_CRED_REGENERATE) && (dwFlags & 0x9fffff7f))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!szDataDescr)
        szDataDescr = L"";
    descr_chars = wcslen( szDataDescr );
    if (descr_chars >= (MAXDWORD / sizeof(WCHAR)) - 1)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    cb_descr = (DWORD)((descr_chars + 1) * sizeof(WCHAR));

    if (pOptionalEntropy && pOptionalEntropy->pbData && pOptionalEntropy->cbData > 0)
    {
        entropy = pOptionalEntropy->pbData;
        cb_entropy = pOptionalEntropy->cbData;
    }
    if (pbOptionalPassword && cbOptionalPassword > 0)
    {
        password = pbOptionalPassword;
        cb_password = cbOptionalPassword;
    }

    machine_scope = (dwFlags & CRYPTPROTECT_LOCAL_MACHINE) != 0;
    stored_flags = dwFlags & (CRYPTPROTECT_LOCAL_MACHINE | CRYPTPROTECT_AUDIT | CRYPTPROTECT_NO_RECOVERY);
    if (pPromptStruct && pPromptStruct->cbSize >= sizeof(CRYPTPROTECT_PROMPTSTRUCT) &&
        (pPromptStruct->dwPromptFlags & 1))
    {
        stored_flags |= DPAPI_PROMPT_REQUIRED_BIT;
    }

    if (!get_or_create_master_key( machine_scope, FALSE, &master_guid, master_key ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto fail;
    }

    if (!gen_random( salt, sizeof(salt) ) || !gen_random( hmac2_salt, sizeof(hmac2_salt) ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto fail;
    }

    if (!derive_dpapi_keys_sha512( master_key, salt, sizeof(salt),
                                   entropy, cb_entropy, password, cb_password,
                                   enc_key, iv ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto fail;
    }

    status = BCryptOpenAlgorithmProvider( &alg, BCRYPT_AES_ALGORITHM, NULL, 0 );
    if (!BCRYPT_SUCCESS( status ))
    {
        err = RtlNtStatusToDosError( status );
        goto fail;
    }
    status = BCryptSetProperty( alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_CBC,
                                sizeof(BCRYPT_CHAIN_MODE_CBC), 0 );
    if (!BCRYPT_SUCCESS( status ))
    {
        err = RtlNtStatusToDosError( status );
        goto fail;
    }
    status = BCryptGenerateSymmetricKey( alg, &key, NULL, 0, enc_key, sizeof(enc_key), 0 );
    if (!BCRYPT_SUCCESS( status ))
    {
        err = RtlNtStatusToDosError( status );
        goto fail;
    }

    /* Query ciphertext length (with PKCS#7 block padding, even 0B input -> 16B ciphertext) */
    memcpy( iv_copy, iv, sizeof(iv) );
    status = BCryptEncrypt( key, pDataIn->cbData ? pDataIn->pbData : &dummy_plain, pDataIn->cbData,
                            NULL, iv_copy, sizeof(iv_copy), NULL, 0, &cipher_len, BCRYPT_BLOCK_PADDING );
    if (!BCRYPT_SUCCESS( status ) || cipher_len == 0)
    {
        err = BCRYPT_SUCCESS( status ) ? ERROR_INTERNAL_ERROR : RtlNtStatusToDosError( status );
        goto fail;
    }

    cipher = HeapAlloc( GetProcessHeap(), 0, cipher_len );
    if (!cipher)
    {
        err = ERROR_OUTOFMEMORY;
        goto fail;
    }

    memcpy( iv_copy, iv, sizeof(iv) );
    status = BCryptEncrypt( key, pDataIn->cbData ? pDataIn->pbData : &dummy_plain, pDataIn->cbData,
                            NULL, iv_copy, sizeof(iv_copy), cipher, cipher_len, &cipher_len, BCRYPT_BLOCK_PADDING );
    if (!BCRYPT_SUCCESS( status ))
    {
        err = RtlNtStatusToDosError( status );
        goto fail;
    }

    /* Serialize standard DPAPI v1 wire format (overflow-safe 64-bit size math) */
    sign_offset64 = (ULONGLONG)sizeof(DWORD) + sizeof(GUID) +         /* dwVersion + guidProvider (0x14) */
                    sizeof(DWORD) + sizeof(GUID) +                    /* dwMasterKeyVersion + guidMasterKey (0x14) */
                    sizeof(DWORD) + sizeof(DWORD) + cb_descr +        /* dwFlags + cbDescription + szDescription */
                    sizeof(DWORD) * 3 + sizeof(salt) +                /* algCrypt + dwAlgCryptLen + cbSalt + pbSalt */
                    sizeof(DWORD) +                                   /* cbHmacKey (0) */
                    sizeof(DWORD) * 3 + sizeof(hmac2_salt) +          /* algHash + dwAlgHashLen + cbHmac2Key + pbHmac2Key */
                    sizeof(DWORD) + cipher_len;                       /* cbData + pbData */

    total_len64 = sign_offset64 + sizeof(DWORD) + sizeof(sign);       /* cbSign + pbSign */
    if (total_len64 > MAXDWORD)
    {
        err = ERROR_OUTOFMEMORY;
        goto fail;
    }
    sign_offset = (DWORD)sign_offset64;
    total_len = (DWORD)total_len64;

    out_buf = LocalAlloc( LMEM_FIXED, total_len );
    if (!out_buf)
    {
        err = ERROR_OUTOFMEMORY;
        goto fail;
    }

    p = out_buf;
    write_dword( &p, 1 );                                /* dwVersion */
    write_bytes( &p, &DPAPI_PROVIDER_GUID, sizeof(GUID) );
    write_dword( &p, 1 );                                /* dwMasterKeyVersion */
    write_bytes( &p, &master_guid, sizeof(GUID) );
    write_dword( &p, stored_flags );                     /* dwFlags */
    write_dword( &p, cb_descr );                         /* cbDescription */
    write_bytes( &p, szDataDescr, cb_descr );
    write_dword( &p, CALG_AES_256 );                     /* algCrypt */
    write_dword( &p, 256 );                              /* dwAlgCryptLen */
    write_dword( &p, sizeof(salt) );                     /* cbSalt */
    write_bytes( &p, salt, sizeof(salt) );
    write_dword( &p, 0 );                                /* cbHmacKey */
    write_dword( &p, CALG_SHA_512 );                     /* algHash */
    write_dword( &p, 512 );                              /* dwAlgHashLen */
    write_dword( &p, sizeof(hmac2_salt) );               /* cbHmac2Key */
    write_bytes( &p, hmac2_salt, sizeof(hmac2_salt) );
    write_dword( &p, cipher_len );                       /* cbData */
    write_bytes( &p, cipher, cipher_len );

    if (!compute_dpapi_sign( BCRYPT_SHA512_ALGORITHM, sizeof(sign), master_key,
                             hmac2_salt, sizeof(hmac2_salt), out_buf, sign_offset,
                             entropy, cb_entropy, password, cb_password, sign ))
    {
        err = ERROR_INTERNAL_ERROR;
        goto fail;
    }

    write_dword( &p, sizeof(sign) );                     /* cbSign */
    write_bytes( &p, sign, sizeof(sign) );

    pDataOut->cbData = total_len;
    pDataOut->pbData = out_buf;
    out_buf = NULL;

    HeapFree( GetProcessHeap(), 0, cipher );
    BCryptDestroyKey( key );
    BCryptCloseAlgorithmProvider( alg, 0 );
    SecureZeroMemory( master_key, sizeof(master_key) );
    SecureZeroMemory( enc_key, sizeof(enc_key) );
    SecureZeroMemory( iv, sizeof(iv) );
    SecureZeroMemory( iv_copy, sizeof(iv_copy) );
    SecureZeroMemory( sign, sizeof(sign) );

    /* CryptProtectDataNoUI preserves caller's LastError on success */
    SetLastError( saved_err );
    return TRUE;

fail:
    if (out_buf) LocalFree( out_buf );
    if (cipher) HeapFree( GetProcessHeap(), 0, cipher );
    if (key) BCryptDestroyKey( key );
    if (alg) BCryptCloseAlgorithmProvider( alg, 0 );
    SecureZeroMemory( master_key, sizeof(master_key) );
    SecureZeroMemory( enc_key, sizeof(enc_key) );
    SecureZeroMemory( iv, sizeof(iv) );
    SecureZeroMemory( iv_copy, sizeof(iv_copy) );
    SecureZeroMemory( sign, sizeof(sign) );
    SetLastError( err );
    return FALSE;
}

/***********************************************************************
 *      CryptUnprotectDataNoUI (dpapi.@)
 */
BOOL WINAPI CryptUnprotectDataNoUI( DATA_BLOB *pDataIn, LPWSTR *ppszDataDescr,
                                    DATA_BLOB *pOptionalEntropy, PVOID pvReserved,
                                    CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct, DWORD dwFlags,
                                    const BYTE *pbOptionalPassword, DWORD cbOptionalPassword,
                                    DATA_BLOB *pDataOut )
{
    const BYTE *buf, *descr_ptr, *salt_ptr, *hmac_key_ptr, *hmac2_ptr, *cipher_ptr, *sign_ptr;
    const BYTE *entropy = NULL, *password = NULL;
    DWORD cb_entropy = 0, cb_password = 0;
    DWORD pos = 0, cb, dw_ver, mk_ver, stored_flags, cb_descr;
    DWORD alg_crypt, alg_crypt_len, cb_salt, cb_hmac_key;
    DWORD alg_hash, alg_hash_len, cb_hmac2, cb_cipher, cb_sign, sign_offset;
    GUID prov_guid, master_guid;
    BYTE master_key[DPAPI_MASTER_KEY_LEN];
    BYTE expected_sign[64];
    BYTE enc_key[32], iv[16];
    const WCHAR *bcrypt_cipher_alg, *bcrypt_hash_alg;
    DWORD key_bytes, iv_bytes, hash_bytes;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BYTE *plain_tmp = NULL, *plain_out = NULL;
    WCHAR *descr_out = NULL;
    ULONG plain_len = 0;
    BOOL machine_scope, is_weak;
    NTSTATUS status;
    DWORD err = ERROR_INVALID_DATA;

    TRACE( "(%p, %p, %p, %p, %p, %#lx, %p, %lu, %p)\n",
           pDataIn, ppszDataDescr, pOptionalEntropy, pvReserved,
           pPromptStruct, dwFlags, pbOptionalPassword, cbOptionalPassword, pDataOut );

    if (!pDataOut || !pDataIn || !pDataIn->pbData)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    pDataOut->cbData = 0;
    pDataOut->pbData = NULL;
    if (ppszDataDescr)
        *ppszDataDescr = NULL;

    if (dwFlags & 0x20000000)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    buf = pDataIn->pbData;
    cb = pDataIn->cbData;

    /* Outer header: 0x14 bytes */
    if (cb < 0x14)
        goto fail;

    if (!read_dword_checked( buf, cb, &pos, &dw_ver ) || dw_ver != 1)
        goto fail;

    {
        const BYTE *gptr;
        if (!read_bytes_checked( buf, cb, &pos, sizeof(GUID), &gptr ))
            goto fail;
        memcpy( &prov_guid, gptr, sizeof(GUID) );
        if (!IsEqualGUID( &prov_guid, &DPAPI_PROVIDER_GUID ))
            goto fail;
    }

    /* Inner header: 0x1c bytes minimum */
    if (cb - pos < 0x1c)
        goto fail;

    if (!read_dword_checked( buf, cb, &pos, &mk_ver ) || mk_ver != 1)
        goto fail;

    {
        const BYTE *gptr;
        if (!read_bytes_checked( buf, cb, &pos, sizeof(GUID), &gptr ))
            goto fail;
        memcpy( &master_guid, gptr, sizeof(GUID) );
    }

    if (!read_dword_checked( buf, cb, &pos, &stored_flags ) ||
        !read_dword_checked( buf, cb, &pos, &cb_descr ))
        goto fail;

    if ((cb_descr & 1) != 0 || !read_bytes_checked( buf, cb, &pos, cb_descr, &descr_ptr ))
        goto fail;

    if (cb_descr >= sizeof(WCHAR))
    {
        WCHAR last_ch;
        memcpy( &last_ch, descr_ptr + cb_descr - sizeof(WCHAR), sizeof(WCHAR) );
        if (last_ch != 0)
            goto fail;
    }

    if (!read_dword_checked( buf, cb, &pos, &alg_crypt ) ||
        !read_dword_checked( buf, cb, &pos, &alg_crypt_len ) ||
        !read_dword_checked( buf, cb, &pos, &cb_salt ) ||
        cb_salt > DPAPI_MAX_SALT_LEN ||
        !read_bytes_checked( buf, cb, &pos, cb_salt, &salt_ptr ))
        goto fail;

    if (!read_dword_checked( buf, cb, &pos, &cb_hmac_key ) ||
        !read_bytes_checked( buf, cb, &pos, cb_hmac_key, &hmac_key_ptr ))
        goto fail;

    if (!read_dword_checked( buf, cb, &pos, &alg_hash ) ||
        !read_dword_checked( buf, cb, &pos, &alg_hash_len ) ||
        !read_dword_checked( buf, cb, &pos, &cb_hmac2 ) ||
        cb_hmac2 > DPAPI_MAX_SALT_LEN ||
        !read_bytes_checked( buf, cb, &pos, cb_hmac2, &hmac2_ptr ))
        goto fail;

    if (!read_dword_checked( buf, cb, &pos, &cb_cipher ) ||
        cb_cipher == 0 ||
        !read_bytes_checked( buf, cb, &pos, cb_cipher, &cipher_ptr ))
        goto fail;

    sign_offset = pos;

    if (!read_dword_checked( buf, cb, &pos, &cb_sign ) ||
        !read_bytes_checked( buf, cb, &pos, cb_sign, &sign_ptr ))
        goto fail;

    /* Check prompt policy */
    if ((stored_flags & DPAPI_PROMPT_REQUIRED_BIT) && (dwFlags & CRYPTPROTECT_UI_FORBIDDEN))
    {
        err = ERROR_PASSWORD_RESTRICTION;
        goto fail;
    }

    /* Validate supported algorithms */
    if (alg_crypt == CALG_AES_256 && alg_crypt_len == 256 &&
        alg_hash == CALG_SHA_512 && alg_hash_len == 512 && cb_sign == 64)
    {
        bcrypt_cipher_alg = BCRYPT_AES_ALGORITHM;
        bcrypt_hash_alg = BCRYPT_SHA512_ALGORITHM;
        key_bytes = 32;
        iv_bytes = 16;
        hash_bytes = 64;
        is_weak = FALSE;
    }
    else if (alg_crypt == CALG_3DES && alg_crypt_len == 168 &&
             alg_hash == CALG_SHA1 && alg_hash_len == 160 && cb_sign == 20)
    {
        bcrypt_cipher_alg = BCRYPT_3DES_ALGORITHM;
        bcrypt_hash_alg = BCRYPT_SHA1_ALGORITHM;
        key_bytes = 24;
        iv_bytes = 8;
        hash_bytes = 20;
        is_weak = TRUE;
    }
    else
    {
        goto fail;
    }

    if (pOptionalEntropy && pOptionalEntropy->pbData && pOptionalEntropy->cbData > 0)
    {
        entropy = pOptionalEntropy->pbData;
        cb_entropy = pOptionalEntropy->cbData;
    }
    if (pbOptionalPassword && cbOptionalPassword > 0)
    {
        password = pbOptionalPassword;
        cb_password = cbOptionalPassword;
    }

    /* Scope comes from stored blob flags */
    machine_scope = (stored_flags & CRYPTPROTECT_LOCAL_MACHINE) != 0;
    if (!lookup_master_key( machine_scope, &master_guid, master_key ))
        goto fail;

    /* Verify HMAC before decryption */
    if (!compute_dpapi_sign( bcrypt_hash_alg, hash_bytes, master_key,
                             hmac2_ptr, cb_hmac2, buf, sign_offset,
                             entropy, cb_entropy, password, cb_password, expected_sign ))
        goto fail;

    if (!constant_time_equal( expected_sign, sign_ptr, hash_bytes ))
        goto fail;

    if (!is_weak)
    {
        if (!derive_dpapi_keys_sha512( master_key, salt_ptr, cb_salt,
                                       entropy, cb_entropy, password, cb_password,
                                       enc_key, iv ))
            goto fail;
    }
    else
    {
        if (!derive_dpapi_keys_sha1_3des( master_key, salt_ptr, cb_salt,
                                          entropy, cb_entropy, password, cb_password,
                                          enc_key, iv ))
            goto fail;
    }

    status = BCryptOpenAlgorithmProvider( &alg, bcrypt_cipher_alg, NULL, 0 );
    if (!BCRYPT_SUCCESS( status )) goto fail;

    status = BCryptSetProperty( alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_CBC,
                                sizeof(BCRYPT_CHAIN_MODE_CBC), 0 );
    if (!BCRYPT_SUCCESS( status )) goto fail;

    status = BCryptGenerateSymmetricKey( alg, &key, NULL, 0, enc_key, key_bytes, 0 );
    if (!BCRYPT_SUCCESS( status )) goto fail;

    plain_tmp = HeapAlloc( GetProcessHeap(), 0, cb_cipher );
    if (!plain_tmp)
    {
        err = ERROR_OUTOFMEMORY;
        goto fail;
    }

    status = BCryptDecrypt( key, (UCHAR *)cipher_ptr, cb_cipher, NULL, iv, iv_bytes,
                            plain_tmp, cb_cipher, &plain_len, BCRYPT_BLOCK_PADDING );
    if (!BCRYPT_SUCCESS( status ) || plain_len > cb_cipher)
        goto fail;

    plain_out = LocalAlloc( LPTR, plain_len ? plain_len : 1 );
    if (!plain_out)
    {
        err = ERROR_OUTOFMEMORY;
        goto fail;
    }
    if (plain_len)
        memcpy( plain_out, plain_tmp, plain_len );

    if (ppszDataDescr)
    {
        descr_out = LocalAlloc( LPTR, cb_descr + sizeof(WCHAR) );
        if (!descr_out)
        {
            err = ERROR_OUTOFMEMORY;
            goto fail;
        }
        if (cb_descr)
            memcpy( descr_out, descr_ptr, cb_descr );
    }

    pDataOut->cbData = plain_len;
    pDataOut->pbData = plain_out;
    plain_out = NULL;
    if (ppszDataDescr)
    {
        *ppszDataDescr = descr_out;
        descr_out = NULL;
    }

    SecureZeroMemory( plain_tmp, cb_cipher );
    HeapFree( GetProcessHeap(), 0, plain_tmp );
    BCryptDestroyKey( key );
    BCryptCloseAlgorithmProvider( alg, 0 );
    SecureZeroMemory( master_key, sizeof(master_key) );
    SecureZeroMemory( enc_key, sizeof(enc_key) );
    SecureZeroMemory( iv, sizeof(iv) );
    SecureZeroMemory( expected_sign, sizeof(expected_sign) );

    if ((dwFlags & CRYPTPROTECT_VERIFY_PROTECTION) && is_weak)
        SetLastError( CRYPT_I_NEW_PROTECTION_REQUIRED );
    else
        SetLastError( ERROR_SUCCESS );
    return TRUE;

fail:
    if (descr_out) LocalFree( descr_out );
    if (plain_out)
    {
        if (plain_len) SecureZeroMemory( plain_out, plain_len );
        LocalFree( plain_out );
    }
    if (plain_tmp)
    {
        SecureZeroMemory( plain_tmp, cb_cipher );
        HeapFree( GetProcessHeap(), 0, plain_tmp );
    }
    if (key) BCryptDestroyKey( key );
    if (alg) BCryptCloseAlgorithmProvider( alg, 0 );
    SecureZeroMemory( master_key, sizeof(master_key) );
    SecureZeroMemory( enc_key, sizeof(enc_key) );
    SecureZeroMemory( iv, sizeof(iv) );
    SecureZeroMemory( expected_sign, sizeof(expected_sign) );
    SetLastError( err );
    return FALSE;
}

/***********************************************************************
 *      CryptProtectMemory (dpapi.@)
 */
BOOL WINAPI CryptProtectMemory( void *pDataIn, DWORD cbDataIn, DWORD dwFlags )
{
    DWORD saved_err = GetLastError();
    NTSTATUS status;

    TRACE( "(%p, %lu, %#lx)\n", pDataIn, cbDataIn, dwFlags );

    status = crypt_memory_inplace( pDataIn, cbDataIn, dwFlags, TRUE );
    if (NT_SUCCESS( status ))
    {
        SetLastError( saved_err );
        return TRUE;
    }

    SetLastError( RtlNtStatusToDosError( status ) );
    return FALSE;
}

/***********************************************************************
 *      CryptUnprotectMemory (dpapi.@)
 */
BOOL WINAPI CryptUnprotectMemory( void *pDataIn, DWORD cbDataIn, DWORD dwFlags )
{
    DWORD saved_err = GetLastError();
    NTSTATUS status;

    TRACE( "(%p, %lu, %#lx)\n", pDataIn, cbDataIn, dwFlags );

    status = crypt_memory_inplace( pDataIn, cbDataIn, dwFlags, FALSE );
    if (NT_SUCCESS( status ))
    {
        SetLastError( saved_err );
        return TRUE;
    }

    SetLastError( RtlNtStatusToDosError( status ) );
    return FALSE;
}

/***********************************************************************
 *      CryptUpdateProtectedState (dpapi.@)
 */
BOOL WINAPI CryptUpdateProtectedState( PSID pOldSid, LPCWSTR pwszOldPassword, DWORD dwFlags,
                                       DWORD *pdwSuccessCount, DWORD *pdwFailureCount )
{
    TRACE( "(%p, %p, %#lx, %p, %p)\n", pOldSid, pwszOldPassword, dwFlags, pdwSuccessCount, pdwFailureCount );

    if (!pOldSid && !pwszOldPassword)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (pOldSid && !IsValidSid( pOldSid ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (pwszOldPassword && wcslen( pwszOldPassword ) >= 0x3fffffff)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (pdwSuccessCount) *pdwSuccessCount = 0;
    if (pdwFailureCount) *pdwFailureCount = 0;

    SetLastError( ERROR_SUCCESS );
    return TRUE;
}

/***********************************************************************
 *      CryptResetMachineCredentials (dpapi.@)
 */
DWORD WINAPI CryptResetMachineCredentials( DWORD dwFlags )
{
    GUID new_guid;
    BYTE new_key[DPAPI_MASTER_KEY_LEN];
    BYTE zeros[8] = { 0 };
    DATA_BLOB in_blob = { sizeof(zeros), zeros };
    DATA_BLOB out_blob = { 0, NULL };

    TRACE( "(%#lx)\n", dwFlags );

    if (!(dwFlags & CRYPTPROTECT_RESET_NO_SAM_ROTATION))
    {
        BOOL rotated = get_or_create_master_key( TRUE, TRUE, &new_guid, new_key );
        SecureZeroMemory( new_key, sizeof(new_key) );
        if (!rotated)
            return ERROR_INTERNAL_ERROR;
    }

    if (!CryptProtectDataNoUI( &in_blob, NULL, NULL, NULL, NULL,
                               CRYPTPROTECT_CRED_REGENERATE, NULL, 0, &out_blob ))
        return GetLastError();

    LocalFree( out_blob.pbData );
    return ERROR_SUCCESS;
}

static DWORD identify_dpapi_data_blob( const BYTE *pbBlob, DWORD cbBlob,
                                       ALG_ID *pAlgCrypt, ALG_ID *pAlgHash )
{
    DWORD pos = 0, dw_ver, mk_ver, cb_descr, alg_crypt, alg_crypt_len, cb_salt, cb_hmac_key, alg_hash;
    const BYTE *ptr;
    GUID guid;

    if (!pbBlob || cbBlob < 0x33)
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &dw_ver ) || dw_ver >= 2)
        return ERROR_INVALID_DATA;

    if (!read_bytes_checked( pbBlob, cbBlob, &pos, sizeof(GUID), &ptr ))
        return ERROR_INVALID_DATA;
    memcpy( &guid, ptr, sizeof(GUID) );
    if (!IsEqualGUID( &guid, &DPAPI_PROVIDER_GUID ))
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &mk_ver ) || mk_ver >= 2)
        return ERROR_INVALID_DATA;

    /* Skip guidMasterKey (16) + dwFlags (4) */
    if (!read_bytes_checked( pbBlob, cbBlob, &pos, sizeof(GUID) + sizeof(DWORD), &ptr ))
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &cb_descr ) ||
        !read_bytes_checked( pbBlob, cbBlob, &pos, cb_descr, &ptr ))
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &alg_crypt ) ||
        !read_dword_checked( pbBlob, cbBlob, &pos, &alg_crypt_len ) ||
        !read_dword_checked( pbBlob, cbBlob, &pos, &cb_salt ) ||
        !read_bytes_checked( pbBlob, cbBlob, &pos, cb_salt, &ptr ))
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &cb_hmac_key ) ||
        !read_bytes_checked( pbBlob, cbBlob, &pos, cb_hmac_key, &ptr ))
        return ERROR_INVALID_DATA;

    if (!read_dword_checked( pbBlob, cbBlob, &pos, &alg_hash ))
        return ERROR_INVALID_DATA;

    if (pAlgCrypt) *pAlgCrypt = alg_crypt;
    if (pAlgHash) *pAlgHash = alg_hash;
    return ERROR_SUCCESS;
}

static DWORD identify_masterkey_blob( const BYTE *pbBlob, DWORD cbBlob,
                                      ALG_ID *pAlgCrypt, ALG_ID *pAlgHash )
{
    DWORD outer_ver, mk_len, inner_ver;
    ALG_ID alg_crypt, alg_hash;

    if (!pbBlob || cbBlob < 0x80)
        return ERROR_INVALID_DATA;

    memcpy( &outer_ver, pbBlob + 0x00, sizeof(DWORD) );
    if (outer_ver >= 3)
        return ERROR_INVALID_DATA;

    memcpy( &mk_len, pbBlob + 0x60, sizeof(DWORD) );
    if (mk_len == 0 || mk_len > cbBlob - 0x80)
        return ERROR_INVALID_DATA;

    if (mk_len < sizeof(DWORD))
        return ERROR_INVALID_DATA;

    memcpy( &inner_ver, pbBlob + 0x80, sizeof(DWORD) );
    if (inner_ver == 1)
    {
        alg_crypt = CALG_RC4;
        alg_hash = CALG_SHA1;
    }
    else if (inner_ver == 2)
    {
        if (mk_len < 0x20)
            return ERROR_INVALID_DATA;
        memcpy( &alg_hash, pbBlob + 0x98, sizeof(ALG_ID) );
        memcpy( &alg_crypt, pbBlob + 0x9c, sizeof(ALG_ID) );
    }
    else
    {
        return ERROR_INVALID_DATA;
    }

    if (pAlgCrypt) *pAlgCrypt = alg_crypt;
    if (pAlgHash) *pAlgHash = alg_hash;
    return ERROR_SUCCESS;
}

static DWORD identify_capi_key_blob( const BYTE *pbBlob, DWORD cbBlob,
                                     ALG_ID *pAlgCrypt, ALG_ID *pAlgHash )
{
    DWORD cb_name, cb_sig_pub, cb_sig_priv, cb_exch_pub, cb_exch_priv;
    DWORD off = 0x28;

    if (!pbBlob || cbBlob < 0x28)
        return ERROR_INVALID_DATA;

    memcpy( &cb_name, pbBlob + 0x08, sizeof(DWORD) );
    memcpy( &cb_sig_pub, pbBlob + 0x0c, sizeof(DWORD) );
    memcpy( &cb_sig_priv, pbBlob + 0x10, sizeof(DWORD) );
    memcpy( &cb_exch_pub, pbBlob + 0x14, sizeof(DWORD) );
    memcpy( &cb_exch_priv, pbBlob + 0x18, sizeof(DWORD) );

    if (cb_name > cbBlob - off) return ERROR_INVALID_DATA;
    off += cb_name;
    if (cb_sig_pub > cbBlob - off) return ERROR_INVALID_DATA;
    off += cb_sig_pub;

    if (cb_sig_priv > 0)
    {
        if (cb_sig_priv > cbBlob - off) return ERROR_INVALID_DATA;
        return identify_dpapi_data_blob( pbBlob + off, cb_sig_priv, pAlgCrypt, pAlgHash );
    }

    if (cb_exch_pub > cbBlob - off) return ERROR_INVALID_DATA;
    off += cb_exch_pub;

    if (cb_exch_priv > 0)
    {
        if (cb_exch_priv > cbBlob - off) return ERROR_INVALID_DATA;
        return identify_dpapi_data_blob( pbBlob + off, cb_exch_priv, pAlgCrypt, pAlgHash );
    }

    return ERROR_INVALID_DATA;
}

static DWORD identify_credman_blob( const BYTE *pbBlob, DWORD cbBlob,
                                    ALG_ID *pAlgCrypt, ALG_ID *pAlgHash )
{
    DWORD magic, off;

    if (!pbBlob || cbBlob < 0x44)
        return ERROR_INVALID_DATA;

    memcpy( &magic, pbBlob, sizeof(DWORD) );
    if (magic != 0x3142494d) /* 'MIB1' LE */
        return ERROR_INVALID_DATA;

    /* Try standard 0x44 header offset first */
    if (cbBlob > 0x44 &&
        identify_dpapi_data_blob( pbBlob + 0x44, cbBlob - 0x44, pAlgCrypt, pAlgHash ) == ERROR_SUCCESS)
        return ERROR_SUCCESS;

    /* Fallback: locate embedded DPAPI data blob inside container */
    if (cbBlob >= 0x04 + 0x33)
    {
        for (off = 0x04; off <= cbBlob - 0x33; off++)
        {
            if (memcmp( pbBlob + off + sizeof(DWORD), &DPAPI_PROVIDER_GUID, sizeof(GUID) ) == 0)
            {
                if (identify_dpapi_data_blob( pbBlob + off, cbBlob - off, pAlgCrypt, pAlgHash ) == ERROR_SUCCESS)
                    return ERROR_SUCCESS;
            }
        }
    }

    return ERROR_INVALID_DATA;
}

/***********************************************************************
 *      iCryptIdentifyProtection (dpapi.@)
 */
DWORD WINAPI iCryptIdentifyProtection( DWORD dwBlobType, const BYTE *pbBlob, DWORD cbBlob,
                                       ALG_ID *pAlgCrypt, ALG_ID *pAlgHash )
{
    TRACE( "(%lu, %p, %lu, %p, %p)\n", dwBlobType, pbBlob, cbBlob, pAlgCrypt, pAlgHash );

    switch (dwBlobType)
    {
    case DPAPI_BLOB_TYPE_DATA:
        return identify_dpapi_data_blob( pbBlob, cbBlob, pAlgCrypt, pAlgHash );
    case DPAPI_BLOB_TYPE_MASTERKEY:
        return identify_masterkey_blob( pbBlob, cbBlob, pAlgCrypt, pAlgHash );
    case DPAPI_BLOB_TYPE_CAPI_KEY:
        return identify_capi_key_blob( pbBlob, cbBlob, pAlgCrypt, pAlgHash );
    case DPAPI_BLOB_TYPE_CREDMAN:
        return identify_credman_blob( pbBlob, cbBlob, pAlgCrypt, pAlgHash );
    default:
        return ERROR_NOT_SUPPORTED;
    }
}
