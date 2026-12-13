/*
 * Copyright 2023 Christopher S. Denton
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
#include <stddef.h>
#include <stdlib.h>
#include <limits.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "ntsecapi.h"
#include "bcrypt.h"
#include "symcrypt.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcrypt);

SYMCRYPT_ENVIRONMENT_DEFS( WindowsUsermodeWin8_1nLater );

#ifdef _WIN64
C_ASSERT(sizeof(BCRYPT_CIPHER_FUNCTION_TABLE) == 0x60);
C_ASSERT(offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider) == 0x08);
C_ASSERT(sizeof(BCRYPT_HASH_FUNCTION_TABLE) == 0x60);
C_ASSERT(offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash) == 0x50);
C_ASSERT(offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations) == 0x58);
C_ASSERT(sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE) == 0x70);
C_ASSERT(sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE) == 0x68);
C_ASSERT(sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE) == 0x60);
C_ASSERT(sizeof(BCRYPT_RNG_FUNCTION_TABLE) == 0x30);
C_ASSERT(sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE) == 0x58);
C_ASSERT(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey) == 0x30);
C_ASSERT(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation) == 0x38);
C_ASSERT(sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE) == 0x60);
C_ASSERT(sizeof(BCRYPT_MULTI_HASH_OPERATION) == 0x18);
#else
C_ASSERT(sizeof(BCRYPT_CIPHER_FUNCTION_TABLE) == 0x30);
C_ASSERT(offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider) == 0x04);
C_ASSERT(sizeof(BCRYPT_HASH_FUNCTION_TABLE) == 0x30);
C_ASSERT(offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash) == 0x28);
C_ASSERT(offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations) == 0x2c);
C_ASSERT(sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE) == 0x38);
C_ASSERT(sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE) == 0x34);
C_ASSERT(sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE) == 0x30);
C_ASSERT(sizeof(BCRYPT_RNG_FUNCTION_TABLE) == 0x18);
C_ASSERT(sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE) == 0x2c);
C_ASSERT(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey) == 0x18);
C_ASSERT(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation) == 0x1c);
C_ASSERT(sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE) == 0x30);
C_ASSERT(sizeof(BCRYPT_MULTI_HASH_OPERATION) == 0x10);
#endif

void * SYMCRYPT_CALL SymCryptCallbackAlloc( SIZE_T size )
{
    return _aligned_malloc( size, SYMCRYPT_ASYM_ALIGN_VALUE );
}

void SYMCRYPT_CALL SymCryptCallbackFree( void *ptr )
{
    _aligned_free( ptr );
}

SYMCRYPT_ERROR SYMCRYPT_CALL SymCryptCallbackRandom( BYTE *buf, SIZE_T size )
{
    return RtlGenRandom( buf, size ) ? SYMCRYPT_NO_ERROR : SYMCRYPT_EXTERNAL_FAILURE;
}

SYMCRYPT_ERROR SYMCRYPT_CALL SymCryptRsaSignVerifyPct( const SYMCRYPT_RSAKEY *key )
{
    return SYMCRYPT_NO_ERROR;
}

SYMCRYPT_ERROR SYMCRYPT_CALL SymCryptDsaPct( const SYMCRYPT_DLKEY *key )
{
    return SYMCRYPT_NO_ERROR;
}

void SYMCRYPT_CALL SymCryptRsaSelftest( void )
{
}

SYMCRYPT_ERROR SYMCRYPT_CALL SymCryptEcDsaPct( const SYMCRYPT_ECKEY *key )
{
    return SYMCRYPT_NO_ERROR;
}

void SYMCRYPT_CALL SymCryptDsaSelftest( void )
{
}

void SYMCRYPT_CALL SymCryptEcDsaSelftest( void )
{
}

void SYMCRYPT_CALL SymCryptDhSecretAgreementSelftest( void )
{
}

void SYMCRYPT_CALL SymCryptEcDhSecretAgreementSelftest( void )
{
}

UINT32 g_SymCryptFipsSelftestsPerformed;

/* Lazily resolved bcrypt.dll entrypoints (avoiding static circular dependency). */
static INIT_ONCE bcrypt_init_once = INIT_ONCE_STATIC_INIT;
static HMODULE bcrypt_module;

static NTSTATUS (WINAPI *pBCryptOpenAlgorithmProvider)(BCRYPT_ALG_HANDLE *, LPCWSTR, LPCWSTR, ULONG);
static NTSTATUS (WINAPI *pBCryptGetProperty)(BCRYPT_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptSetProperty)(BCRYPT_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptCloseAlgorithmProvider)(BCRYPT_ALG_HANDLE, ULONG);
static NTSTATUS (WINAPI *pBCryptGenerateSymmetricKey)(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptEncrypt)(BCRYPT_KEY_HANDLE, PUCHAR, ULONG, VOID *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptDecrypt)(BCRYPT_KEY_HANDLE, PUCHAR, ULONG, VOID *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptImportKey)(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE, LPCWSTR, BCRYPT_KEY_HANDLE *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptExportKey)(BCRYPT_KEY_HANDLE, BCRYPT_KEY_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptDuplicateKey)(BCRYPT_KEY_HANDLE, BCRYPT_KEY_HANDLE *, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptDestroyKey)(BCRYPT_KEY_HANDLE);
static NTSTATUS (WINAPI *pBCryptCreateHash)(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptHashData)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptFinishHash)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptDuplicateHash)(BCRYPT_HASH_HANDLE, BCRYPT_HASH_HANDLE *, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptDestroyHash)(BCRYPT_HASH_HANDLE);
static NTSTATUS (WINAPI *pBCryptCreateMultiHash)(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE *, ULONG, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptProcessMultiOperations)(BCRYPT_HANDLE, BCRYPT_MULTI_OPERATION_TYPE, PVOID, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptGenerateKeyPair)(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE *, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptFinalizeKeyPair)(BCRYPT_KEY_HANDLE, ULONG);
static NTSTATUS (WINAPI *pBCryptImportKeyPair)(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE, LPCWSTR, BCRYPT_KEY_HANDLE *, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptSignHash)(BCRYPT_KEY_HANDLE, VOID *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptVerifySignature)(BCRYPT_KEY_HANDLE, VOID *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptSecretAgreement)(BCRYPT_KEY_HANDLE, BCRYPT_KEY_HANDLE, BCRYPT_SECRET_HANDLE *, ULONG);
static NTSTATUS (WINAPI *pBCryptDeriveKey)(BCRYPT_SECRET_HANDLE, LPCWSTR, BCryptBufferDesc *, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptDestroySecret)(BCRYPT_SECRET_HANDLE);
static NTSTATUS (WINAPI *pBCryptGenRandom)(BCRYPT_ALG_HANDLE, PUCHAR, ULONG, ULONG);
static NTSTATUS (WINAPI *pBCryptKeyDerivation)(BCRYPT_KEY_HANDLE, BCryptBufferDesc *, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptEncapsulate)(BCRYPT_KEY_HANDLE, PUCHAR, ULONG, ULONG *, PUCHAR, ULONG, ULONG *, ULONG);
static NTSTATUS (WINAPI *pBCryptDecapsulate)(BCRYPT_KEY_HANDLE, PUCHAR, ULONG, PUCHAR, ULONG, ULONG *, ULONG);

static BOOL CALLBACK init_bcrypt_funcs( INIT_ONCE *once, void *param, void **context )
{
    bcrypt_module = LoadLibraryW( L"bcrypt.dll" );
    if (!bcrypt_module) return FALSE;

#define LOAD_FUNC(name) p##name = (void *)GetProcAddress( bcrypt_module, #name )
    LOAD_FUNC( BCryptOpenAlgorithmProvider );
    LOAD_FUNC( BCryptGetProperty );
    LOAD_FUNC( BCryptSetProperty );
    LOAD_FUNC( BCryptCloseAlgorithmProvider );
    LOAD_FUNC( BCryptGenerateSymmetricKey );
    LOAD_FUNC( BCryptEncrypt );
    LOAD_FUNC( BCryptDecrypt );
    LOAD_FUNC( BCryptImportKey );
    LOAD_FUNC( BCryptExportKey );
    LOAD_FUNC( BCryptDuplicateKey );
    LOAD_FUNC( BCryptDestroyKey );
    LOAD_FUNC( BCryptCreateHash );
    LOAD_FUNC( BCryptHashData );
    LOAD_FUNC( BCryptFinishHash );
    LOAD_FUNC( BCryptDuplicateHash );
    LOAD_FUNC( BCryptDestroyHash );
    LOAD_FUNC( BCryptCreateMultiHash );
    LOAD_FUNC( BCryptProcessMultiOperations );
    LOAD_FUNC( BCryptGenerateKeyPair );
    LOAD_FUNC( BCryptFinalizeKeyPair );
    LOAD_FUNC( BCryptImportKeyPair );
    LOAD_FUNC( BCryptSignHash );
    LOAD_FUNC( BCryptVerifySignature );
    LOAD_FUNC( BCryptSecretAgreement );
    LOAD_FUNC( BCryptDeriveKey );
    LOAD_FUNC( BCryptDestroySecret );
    LOAD_FUNC( BCryptGenRandom );
    LOAD_FUNC( BCryptKeyDerivation );
    LOAD_FUNC( BCryptEncapsulate );
    LOAD_FUNC( BCryptDecapsulate );
#undef LOAD_FUNC
    return TRUE;
}

static BOOL ensure_bcrypt( void )
{
    return InitOnceExecuteOnce( &bcrypt_init_once, init_bcrypt_funcs, NULL, NULL ) && bcrypt_module;
}

static BOOL alg_in_list( LPCWSTR alg_id, const LPCWSTR *list, SIZE_T count )
{
    SIZE_T i;

    if (!alg_id) return FALSE;
    for (i = 0; i < count; i++)
        if (!wcscmp( alg_id, list[i] )) return TRUE;
    return FALSE;
}

static const LPCWSTR cipher_algs[] =
{
    L"RC4", L"AES", L"DES", L"DESX", L"3DES", L"3DES_112", L"RC2", L"XTS-AES", L"CHACHA20_POLY1305"
};

static const LPCWSTR hash_algs[] =
{
    L"MD2", L"MD4", L"MD5", L"SHA1", L"SHA256", L"SHA384", L"SHA512",
    L"AES-GMAC", L"AES-CMAC", L"SHA3-256", L"SHA3-384", L"SHA3-512",
    L"CSHAKE128", L"CSHAKE256", L"KMAC128", L"KMAC256", L"SHAKE128", L"SHAKE256"
};

static const LPCWSTR asym_enc_algs[] =
{
    L"RSA"
};

static const LPCWSTR secret_agr_algs[] =
{
    L"DH", L"ECDH", L"ECDH_P256", L"ECDH_P384", L"ECDH_P521"
};

static const LPCWSTR signature_algs[] =
{
    L"ECDSA", L"ECDSA_P256", L"ECDSA_P384", L"ECDSA_P521",
    L"RSA_SIGN", L"DSA", L"ML-DSA", L"Composite-ML-DSA"
};

static const LPCWSTR rng_algs[] =
{
    L"RNG", L"FIPS186DSARNG", L"DUALECRNG"
};

static const LPCWSTR kdf_algs[] =
{
    L"SP800_108_CTR_HMAC", L"SP800_56A_CONCAT", L"PBKDF2",
    L"CAPI_KDF", L"TLS1_1_KDF", L"TLS1_2_KDF", L"HKDF"
};

static const LPCWSTR kem_algs[] =
{
    L"ML-KEM", L"Composite-ML-KEM"
};

static NTSTATUS WINAPI prov_get_property( BCRYPT_HANDLE h, LPCWSTR prop, PUCHAR buf, ULONG size,
                                          ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptGetProperty) return STATUS_NOT_SUPPORTED;
    return pBCryptGetProperty( h, prop, buf, size, res, flags );
}

static NTSTATUS WINAPI prov_set_property( BCRYPT_HANDLE h, LPCWSTR prop, PUCHAR buf, ULONG size, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptSetProperty) return STATUS_NOT_SUPPORTED;
    return pBCryptSetProperty( h, prop, buf, size, flags );
}

static NTSTATUS WINAPI prov_close_alg( BCRYPT_ALG_HANDLE h, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptCloseAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptCloseAlgorithmProvider( h, flags );
}

static NTSTATUS WINAPI cipher_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, cipher_algs, ARRAY_SIZE(cipher_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI hash_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    static const ULONG allowed = BCRYPT_PROV_DISPATCH | BCRYPT_ALG_HANDLE_HMAC_FLAG |
                                 BCRYPT_HASH_REUSABLE_FLAG | BCRYPT_MULTI_FLAG;
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~allowed) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, hash_algs, ARRAY_SIZE(hash_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI asym_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, asym_enc_algs, ARRAY_SIZE(asym_enc_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI secret_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, secret_agr_algs, ARRAY_SIZE(secret_agr_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI sig_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, signature_algs, ARRAY_SIZE(signature_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI rng_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, rng_algs, ARRAY_SIZE(rng_algs) )) return STATUS_NOT_SUPPORTED;
    if (!wcscmp( alg_id, L"DUALECRNG" ) && (flags & BCRYPT_PROV_DISPATCH)) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, L"RNG", MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI kdf_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    if (!ph || !alg_id) return STATUS_INVALID_PARAMETER;
    if (flags & ~BCRYPT_PROV_DISPATCH) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, kdf_algs, ARRAY_SIZE(kdf_algs) )) return STATUS_NOT_SUPPORTED;
    if (!ensure_bcrypt() || !pBCryptOpenAlgorithmProvider) return STATUS_NOT_SUPPORTED;
    return pBCryptOpenAlgorithmProvider( ph, alg_id, MS_PRIMITIVE_PROVIDER, flags & ~BCRYPT_PROV_DISPATCH );
}

static NTSTATUS WINAPI prov_generate_symmetric_key( BCRYPT_ALG_HANDLE alg, BCRYPT_KEY_HANDLE *key,
                                                    PUCHAR obj, ULONG obj_len, PUCHAR secret,
                                                    ULONG secret_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptGenerateSymmetricKey) return STATUS_NOT_SUPPORTED;
    return pBCryptGenerateSymmetricKey( alg, key, obj, obj_len, secret, secret_len, flags );
}

static NTSTATUS WINAPI prov_encrypt( BCRYPT_KEY_HANDLE key, PUCHAR in, ULONG in_len, VOID *pad,
                                     PUCHAR iv, ULONG iv_len, PUCHAR out, ULONG out_len,
                                     ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptEncrypt) return STATUS_NOT_SUPPORTED;
    return pBCryptEncrypt( key, in, in_len, pad, iv, iv_len, out, out_len, res, flags );
}

static NTSTATUS WINAPI prov_decrypt( BCRYPT_KEY_HANDLE key, PUCHAR in, ULONG in_len, VOID *pad,
                                     PUCHAR iv, ULONG iv_len, PUCHAR out, ULONG out_len,
                                     ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptDecrypt) return STATUS_NOT_SUPPORTED;
    return pBCryptDecrypt( key, in, in_len, pad, iv, iv_len, out, out_len, res, flags );
}

static NTSTATUS WINAPI prov_import_key( BCRYPT_ALG_HANDLE alg, BCRYPT_KEY_HANDLE imp, LPCWSTR type,
                                        BCRYPT_KEY_HANDLE *key, PUCHAR obj, ULONG obj_len,
                                        PUCHAR in, ULONG in_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptImportKey) return STATUS_NOT_SUPPORTED;
    return pBCryptImportKey( alg, imp, type, key, obj, obj_len, in, in_len, flags );
}

static NTSTATUS WINAPI prov_export_key( BCRYPT_KEY_HANDLE key, BCRYPT_KEY_HANDLE exp, LPCWSTR type,
                                        PUCHAR out, ULONG out_len, ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptExportKey) return STATUS_NOT_SUPPORTED;
    return pBCryptExportKey( key, exp, type, out, out_len, res, flags );
}

static NTSTATUS WINAPI prov_duplicate_key( BCRYPT_KEY_HANDLE key, BCRYPT_KEY_HANDLE *new_key,
                                           PUCHAR obj, ULONG obj_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptDuplicateKey) return STATUS_NOT_SUPPORTED;
    return pBCryptDuplicateKey( key, new_key, obj, obj_len, flags );
}

static NTSTATUS WINAPI prov_destroy_key( BCRYPT_KEY_HANDLE key )
{
    if (!ensure_bcrypt() || !pBCryptDestroyKey) return STATUS_NOT_SUPPORTED;
    return pBCryptDestroyKey( key );
}

static NTSTATUS WINAPI prov_create_hash( BCRYPT_ALG_HANDLE alg, BCRYPT_HASH_HANDLE *hash,
                                         PUCHAR obj, ULONG obj_len, PUCHAR secret, ULONG secret_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptCreateHash) return STATUS_NOT_SUPPORTED;
    return pBCryptCreateHash( alg, hash, obj, obj_len, secret, secret_len, flags );
}

static NTSTATUS WINAPI prov_hash_data( BCRYPT_HASH_HANDLE hash, PUCHAR in, ULONG in_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptHashData) return STATUS_NOT_SUPPORTED;
    return pBCryptHashData( hash, in, in_len, flags );
}

static NTSTATUS WINAPI prov_finish_hash( BCRYPT_HASH_HANDLE hash, PUCHAR out, ULONG out_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptFinishHash) return STATUS_NOT_SUPPORTED;
    return pBCryptFinishHash( hash, out, out_len, flags );
}

static NTSTATUS WINAPI prov_duplicate_hash( BCRYPT_HASH_HANDLE hash, BCRYPT_HASH_HANDLE *new_hash,
                                            PUCHAR obj, ULONG obj_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptDuplicateHash) return STATUS_NOT_SUPPORTED;
    return pBCryptDuplicateHash( hash, new_hash, obj, obj_len, flags );
}

static NTSTATUS WINAPI prov_destroy_hash( BCRYPT_HASH_HANDLE hash )
{
    if (!ensure_bcrypt() || !pBCryptDestroyHash) return STATUS_NOT_SUPPORTED;
    return pBCryptDestroyHash( hash );
}

static NTSTATUS WINAPI prov_create_multi_hash( BCRYPT_ALG_HANDLE alg, BCRYPT_HASH_HANDLE *hash, ULONG nhashes,
                                               PUCHAR obj, ULONG obj_len, PUCHAR secret, ULONG secret_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptCreateMultiHash) return STATUS_NOT_SUPPORTED;
    return pBCryptCreateMultiHash( alg, hash, nhashes, obj, obj_len, secret, secret_len, flags );
}

static NTSTATUS WINAPI prov_process_multi_ops( BCRYPT_HANDLE obj, BCRYPT_MULTI_OPERATION_TYPE op_type,
                                               PVOID ops, ULONG ops_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptProcessMultiOperations) return STATUS_NOT_SUPPORTED;
    return pBCryptProcessMultiOperations( obj, op_type, ops, ops_len, flags );
}

static NTSTATUS WINAPI prov_generate_key_pair( BCRYPT_ALG_HANDLE alg, BCRYPT_KEY_HANDLE *key,
                                               ULONG len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptGenerateKeyPair) return STATUS_NOT_SUPPORTED;
    return pBCryptGenerateKeyPair( alg, key, len, flags );
}

static NTSTATUS WINAPI prov_finalize_key_pair( BCRYPT_KEY_HANDLE key, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptFinalizeKeyPair) return STATUS_NOT_SUPPORTED;
    return pBCryptFinalizeKeyPair( key, flags );
}

static NTSTATUS WINAPI prov_import_key_pair( BCRYPT_ALG_HANDLE alg, BCRYPT_KEY_HANDLE imp, LPCWSTR type,
                                             BCRYPT_KEY_HANDLE *key, PUCHAR in, ULONG in_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptImportKeyPair) return STATUS_NOT_SUPPORTED;
    return pBCryptImportKeyPair( alg, imp, type, key, in, in_len, flags );
}

static NTSTATUS WINAPI prov_sign_hash( BCRYPT_KEY_HANDLE key, VOID *pad, PUCHAR hash, ULONG hash_len,
                                       PUCHAR sig, ULONG sig_len, ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptSignHash) return STATUS_NOT_SUPPORTED;
    return pBCryptSignHash( key, pad, hash, hash_len, sig, sig_len, res, flags );
}

static NTSTATUS WINAPI prov_verify_signature( BCRYPT_KEY_HANDLE key, VOID *pad, PUCHAR hash, ULONG hash_len,
                                              PUCHAR sig, ULONG sig_len, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptVerifySignature) return STATUS_NOT_SUPPORTED;
    return pBCryptVerifySignature( key, pad, hash, hash_len, sig, sig_len, flags );
}

static NTSTATUS WINAPI prov_secret_agreement( BCRYPT_KEY_HANDLE priv, BCRYPT_KEY_HANDLE pub,
                                              BCRYPT_SECRET_HANDLE *secret, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptSecretAgreement) return STATUS_NOT_SUPPORTED;
    return pBCryptSecretAgreement( priv, pub, secret, flags );
}

static NTSTATUS WINAPI prov_derive_key( BCRYPT_SECRET_HANDLE secret, LPCWSTR kdf, BCryptBufferDesc *params,
                                        PUCHAR out, ULONG out_len, ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptDeriveKey) return STATUS_NOT_SUPPORTED;
    return pBCryptDeriveKey( secret, kdf, params, out, out_len, res, flags );
}

static NTSTATUS WINAPI prov_destroy_secret( BCRYPT_SECRET_HANDLE secret )
{
    if (!ensure_bcrypt() || !pBCryptDestroySecret) return STATUS_NOT_SUPPORTED;
    return pBCryptDestroySecret( secret );
}

static NTSTATUS WINAPI prov_gen_random( BCRYPT_ALG_HANDLE alg, PUCHAR buf, ULONG len, ULONG flags )
{
    if (flags & ~BCRYPT_RNG_USE_ENTROPY_IN_BUFFER) return STATUS_INVALID_PARAMETER;
    if (!buf && len) return STATUS_INVALID_PARAMETER;
    if (!len) return STATUS_SUCCESS;
    if (!ensure_bcrypt() || !pBCryptGenRandom) return STATUS_NOT_SUPPORTED;
    return pBCryptGenRandom( alg, buf, len, flags );
}

static NTSTATUS WINAPI prov_key_derivation( BCRYPT_KEY_HANDLE key, BCryptBufferDesc *params,
                                            PUCHAR out, ULONG out_len, ULONG *res, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptKeyDerivation) return STATUS_NOT_SUPPORTED;
    return pBCryptKeyDerivation( key, params, out, out_len, res, flags );
}

static NTSTATUS WINAPI kem_open_alg( BCRYPT_ALG_HANDLE *ph, LPCWSTR alg_id, ULONG flags )
{
    FIXME( "(%p, %s, %#lx): stub\n", ph, debugstr_w(alg_id), flags );
    return STATUS_NOT_SUPPORTED;
}

static NTSTATUS WINAPI kem_encapsulate( BCRYPT_KEY_HANDLE key, PUCHAR secret, ULONG secret_len, ULONG *res_secret,
                                        PUCHAR cipher, ULONG cipher_len, ULONG *res_cipher, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptEncapsulate) return STATUS_NOT_SUPPORTED;
    return pBCryptEncapsulate( key, secret, secret_len, res_secret, cipher, cipher_len, res_cipher, flags );
}

static NTSTATUS WINAPI kem_decapsulate( BCRYPT_KEY_HANDLE key, PUCHAR cipher, ULONG cipher_len,
                                        PUCHAR secret, ULONG secret_len, ULONG *res_secret, ULONG flags )
{
    if (!ensure_bcrypt() || !pBCryptDecapsulate) return STATUS_NOT_SUPPORTED;
    return pBCryptDecapsulate( key, cipher, cipher_len, secret, secret_len, res_secret, flags );
}

static BCRYPT_CIPHER_FUNCTION_TABLE cipher_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    cipher_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_generate_symmetric_key,
    prov_encrypt,
    prov_decrypt,
    prov_import_key,
    prov_export_key,
    prov_duplicate_key,
    prov_destroy_key,
};

static BCRYPT_HASH_FUNCTION_TABLE hash_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 2, 0 ),
    hash_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_create_hash,
    prov_hash_data,
    prov_finish_hash,
    prov_duplicate_hash,
    prov_destroy_hash,
    prov_create_multi_hash,
    prov_process_multi_ops,
};

static BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE asym_enc_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    asym_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_generate_key_pair,
    prov_finalize_key_pair,
    prov_encrypt,
    prov_decrypt,
    prov_import_key_pair,
    prov_export_key,
    prov_destroy_key,
    prov_sign_hash,
    prov_verify_signature,
};

static BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE secret_agr_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    secret_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_secret_agreement,
    prov_derive_key,
    prov_destroy_secret,
    prov_generate_key_pair,
    prov_finalize_key_pair,
    prov_import_key_pair,
    prov_export_key,
    prov_destroy_key,
};

static BCRYPT_SIGNATURE_FUNCTION_TABLE signature_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    sig_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_generate_key_pair,
    prov_finalize_key_pair,
    prov_sign_hash,
    prov_verify_signature,
    prov_import_key_pair,
    prov_export_key,
    prov_destroy_key,
};

static BCRYPT_RNG_FUNCTION_TABLE rng_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    rng_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_gen_random,
};

static BCRYPT_KEY_DERIVATION_FUNCTION_TABLE kdf_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    kdf_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_generate_symmetric_key,
    prov_destroy_key,
    prov_key_derivation,
    prov_export_key,
    prov_import_key,
    prov_duplicate_key,
};

static BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE kem_function_table =
{
    BCRYPT_MAKE_INTERFACE_VERSION( 1, 0 ),
    kem_open_alg,
    prov_get_property,
    prov_set_property,
    prov_close_alg,
    prov_generate_key_pair,
    prov_finalize_key_pair,
    kem_encapsulate,
    kem_decapsulate,
    prov_import_key_pair,
    prov_export_key,
    prov_destroy_key,
};

NTSTATUS WINAPI GetCipherInterface( LPCWSTR provider, LPCWSTR alg_id,
                                    BCRYPT_CIPHER_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, cipher_algs, ARRAY_SIZE(cipher_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &cipher_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetHashInterface( LPCWSTR provider, LPCWSTR alg_id,
                                  BCRYPT_HASH_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, hash_algs, ARRAY_SIZE(hash_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &hash_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetAsymmetricEncryptionInterface( LPCWSTR provider, LPCWSTR alg_id,
                                                  BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, asym_enc_algs, ARRAY_SIZE(asym_enc_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &asym_enc_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetSecretAgreementInterface( LPCWSTR provider, LPCWSTR alg_id,
                                             BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, secret_agr_algs, ARRAY_SIZE(secret_agr_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &secret_agr_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetSignatureInterface( LPCWSTR provider, LPCWSTR alg_id,
                                       BCRYPT_SIGNATURE_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, signature_algs, ARRAY_SIZE(signature_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &signature_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetRngInterface( LPCWSTR provider, BCRYPT_RNG_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %p, %#lx)\n", debugstr_w(provider), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    *table = &rng_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetKeyDerivationInterface( LPCWSTR provider, LPCWSTR alg_id,
                                           BCRYPT_KEY_DERIVATION_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, kdf_algs, ARRAY_SIZE(kdf_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &kdf_function_table;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetKeyEncapsulationInterface( LPCWSTR provider, LPCWSTR alg_id,
                                              BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE **table, ULONG flags )
{
    TRACE( "(%s, %s, %p, %#lx)\n", debugstr_w(provider), debugstr_w(alg_id), table, flags );

    if (!table) return STATUS_INVALID_PARAMETER;
    if (!alg_in_list( alg_id, kem_algs, ARRAY_SIZE(kem_algs) )) return STATUS_NOT_SUPPORTED;
    *table = &kem_function_table;
    return STATUS_SUCCESS;
}

BOOL WINAPI ProcessPrng( BYTE *data, SIZE_T size )
{
    while (size)
    {
        SIZE_T len = min( size, (SIZE_T)ULONG_MAX );

        if (!RtlGenRandom( data, len ))
        {
            /* This should be unreachable */
            return FALSE;
        }

        data += len;
        size -= len;
    }
    return TRUE;
}

BOOL WINAPI ProcessPrngGuid( GUID *guid )
{
    if (!guid) return FALSE;
    if (!ProcessPrng( (BYTE *)guid, sizeof(*guid) )) return FALSE;

    guid->Data4[0] = (guid->Data4[0] & 0x3f) | 0x80;
    guid->Data3 = (guid->Data3 & 0x0fff) | 0x4000;
    return TRUE;
}

NTSTATUS WINAPI MSCryptConvertRsaPrivateBlobToFullRsaBlob( PUCHAR input, ULONG input_len,
                                                           PUCHAR output, ULONG output_len, ULONG *result )
{
    const BCRYPT_RSAKEY_BLOB *hdr;
    const BYTE *pub_exp, *modulus, *primes[2];
    SIZE_T prime_sizes[2];
    ULONGLONG expected_in, required_out;
    UINT64 exp64 = 0;
    ULONG i, exp_start;
    SYMCRYPT_RSA_PARAMS params;
    SYMCRYPT_RSAKEY *rsa_key = NULL;
    BYTE *tmp = NULL, *ptr;
    BYTE *exponents[2], *coeff, *priv_exp;
    SYMCRYPT_ERROR sc_err;

    TRACE( "(%p, %lu, %p, %lu, %p)\n", input, input_len, output, output_len, result );

    if (!input || !result) return STATUS_INVALID_PARAMETER;
    if (input_len < sizeof(*hdr)) return NTE_BAD_DATA;

    hdr = (const BCRYPT_RSAKEY_BLOB *)input;
    if (hdr->Magic != BCRYPT_RSAPRIVATE_MAGIC) return NTE_BAD_DATA;
    if (!hdr->cbPublicExp || !hdr->cbModulus || !hdr->cbPrime1 || !hdr->cbPrime2) return NTE_BAD_DATA;

    expected_in = (ULONGLONG)sizeof(*hdr) + hdr->cbPublicExp + hdr->cbModulus + hdr->cbPrime1 + hdr->cbPrime2;
    required_out = (ULONGLONG)sizeof(*hdr) + hdr->cbPublicExp + 2 * (ULONGLONG)hdr->cbModulus +
                   3 * (ULONGLONG)hdr->cbPrime1 + 2 * (ULONGLONG)hdr->cbPrime2;
    if (expected_in > 0xffffffffULL || required_out > 0xffffffffULL || input_len < expected_in)
        return NTE_BAD_DATA;

    if (hdr->BitLength < 256 || hdr->BitLength > 16384 || hdr->cbModulus != (hdr->BitLength + 7) / 8)
        return NTE_NOT_SUPPORTED;

    *result = (ULONG)required_out;
    if (!output) return STATUS_SUCCESS;
    if (output_len < (ULONG)required_out) return STATUS_BUFFER_TOO_SMALL;

    pub_exp = (const BYTE *)(hdr + 1);
    modulus = pub_exp + hdr->cbPublicExp;
    primes[0] = modulus + hdr->cbModulus;
    primes[1] = primes[0] + hdr->cbPrime1;
    prime_sizes[0] = hdr->cbPrime1;
    prime_sizes[1] = hdr->cbPrime2;

    exp_start = 0;
    while (exp_start < hdr->cbPublicExp && !pub_exp[exp_start]) exp_start++;
    if (hdr->cbPublicExp - exp_start > sizeof(exp64)) return NTE_BAD_DATA;
    for (i = exp_start; i < hdr->cbPublicExp; i++)
        exp64 = (exp64 << 8) | pub_exp[i];
    if (exp64 < 3 || !(exp64 & 1)) return NTE_BAD_DATA;

    params.version = 1;
    params.nBitsOfModulus = hdr->BitLength;
    params.nPrimes = 2;
    params.nPubExp = 1;

    if (!(rsa_key = SymCryptRsakeyAllocate( &params, 0 ))) return STATUS_NO_MEMORY;

    sc_err = SymCryptRsakeySetValue( modulus, hdr->cbModulus, &exp64, 1, primes, prime_sizes, 2,
                                     SYMCRYPT_NUMBER_FORMAT_MSB_FIRST,
                                     SYMCRYPT_FLAG_KEY_NO_FIPS | SYMCRYPT_FLAG_RSAKEY_ENCRYPT | SYMCRYPT_FLAG_RSAKEY_SIGN,
                                     rsa_key );
    if (sc_err != SYMCRYPT_NO_ERROR)
    {
        SymCryptRsakeyFree( rsa_key );
        return NTE_BAD_DATA;
    }

    if (!(tmp = malloc( (SIZE_T)required_out )))
    {
        SymCryptRsakeyFree( rsa_key );
        return STATUS_NO_MEMORY;
    }

    memcpy( tmp, hdr, (SIZE_T)expected_in );
    ((BCRYPT_RSAKEY_BLOB *)tmp)->Magic = BCRYPT_RSAFULLPRIVATE_MAGIC;

    ptr = tmp + (SIZE_T)expected_in;
    exponents[0] = ptr;
    exponents[1] = exponents[0] + hdr->cbPrime1;
    coeff        = exponents[1] + hdr->cbPrime2;
    priv_exp     = coeff + hdr->cbPrime1;

    sc_err = SymCryptRsakeyGetCrtValue( rsa_key, exponents, prime_sizes, 2, coeff, hdr->cbPrime1,
                                        priv_exp, hdr->cbModulus, SYMCRYPT_NUMBER_FORMAT_MSB_FIRST, 0 );
    SymCryptRsakeyFree( rsa_key );

    if (sc_err != SYMCRYPT_NO_ERROR)
    {
        SecureZeroMemory( tmp, (SIZE_T)required_out );
        free( tmp );
        return NTE_BAD_DATA;
    }

    memcpy( output, tmp, (SIZE_T)required_out );
    SecureZeroMemory( tmp, (SIZE_T)required_out );
    free( tmp );
    *result = (ULONG)required_out;
    return STATUS_SUCCESS;
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved )
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls( hinst );
        SymCryptInit();
        break;
    }
    return TRUE;
}
