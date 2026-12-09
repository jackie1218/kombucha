/*
 * Unit tests for bcryptprimitives.dll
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
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "bcrypt.h"

#include "wine/test.h"

static BOOL (WINAPI *pProcessPrng)(BYTE *, SIZE_T);
static BOOL (WINAPI *pProcessPrngGuid)(GUID *);
static NTSTATUS (WINAPI *pGetCipherInterface)(LPCWSTR, LPCWSTR, BCRYPT_CIPHER_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetHashInterface)(LPCWSTR, LPCWSTR, BCRYPT_HASH_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetAsymmetricEncryptionInterface)(LPCWSTR, LPCWSTR, BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetSecretAgreementInterface)(LPCWSTR, LPCWSTR, BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetSignatureInterface)(LPCWSTR, LPCWSTR, BCRYPT_SIGNATURE_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetRngInterface)(LPCWSTR, BCRYPT_RNG_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetKeyDerivationInterface)(LPCWSTR, LPCWSTR, BCRYPT_KEY_DERIVATION_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pGetKeyEncapsulationInterface)(LPCWSTR, LPCWSTR, BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE **, ULONG);
static NTSTATUS (WINAPI *pMSCryptConvertRsaPrivateBlobToFullRsaBlob)(PUCHAR, ULONG, PUCHAR, ULONG, ULONG *);

static void test_table_layouts(void)
{
#ifdef _WIN64
    ok(sizeof(BCRYPT_CIPHER_FUNCTION_TABLE) == 0x60, "got %Iu\n", sizeof(BCRYPT_CIPHER_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider) == 0x08, "got %Iu\n",
       offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider));
    ok(sizeof(BCRYPT_HASH_FUNCTION_TABLE) == 0x60, "got %Iu\n", sizeof(BCRYPT_HASH_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash) == 0x50, "got %Iu\n",
       offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash));
    ok(offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations) == 0x58, "got %Iu\n",
       offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations));
    ok(sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE) == 0x70, "got %Iu\n",
       sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE) == 0x68, "got %Iu\n",
       sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE) == 0x60, "got %Iu\n",
       sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_RNG_FUNCTION_TABLE) == 0x30, "got %Iu\n", sizeof(BCRYPT_RNG_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE) == 0x58, "got %Iu\n",
       sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey) == 0x30, "got %Iu\n",
       offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey));
    ok(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation) == 0x38, "got %Iu\n",
       offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation));
    ok(sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE) == 0x60, "got %Iu\n",
       sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE));
#else
    ok(sizeof(BCRYPT_CIPHER_FUNCTION_TABLE) == 0x30, "got %Iu\n", sizeof(BCRYPT_CIPHER_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider) == 0x04, "got %Iu\n",
       offsetof(BCRYPT_CIPHER_FUNCTION_TABLE, OpenAlgorithmProvider));
    ok(sizeof(BCRYPT_HASH_FUNCTION_TABLE) == 0x30, "got %Iu\n", sizeof(BCRYPT_HASH_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash) == 0x28, "got %Iu\n",
       offsetof(BCRYPT_HASH_FUNCTION_TABLE, CreateMultiHash));
    ok(offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations) == 0x2c, "got %Iu\n",
       offsetof(BCRYPT_HASH_FUNCTION_TABLE, ProcessMultiOperations));
    ok(sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE) == 0x38, "got %Iu\n",
       sizeof(BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE) == 0x34, "got %Iu\n",
       sizeof(BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE) == 0x30, "got %Iu\n",
       sizeof(BCRYPT_SIGNATURE_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_RNG_FUNCTION_TABLE) == 0x18, "got %Iu\n", sizeof(BCRYPT_RNG_FUNCTION_TABLE));
    ok(sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE) == 0x2c, "got %Iu\n",
       sizeof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE));
    ok(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey) == 0x18, "got %Iu\n",
       offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, DestroyKey));
    ok(offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation) == 0x1c, "got %Iu\n",
       offsetof(BCRYPT_KEY_DERIVATION_FUNCTION_TABLE, KeyDerivation));
    ok(sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE) == 0x30, "got %Iu\n",
       sizeof(BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE));
#endif
}

static void test_cipher_interface(void)
{
    static const LPCWSTR valid_algs[] =
    {
        L"RC4", L"AES", L"DES", L"DESX", L"3DES", L"3DES_112", L"RC2", L"XTS-AES", L"CHACHA20_POLY1305"
    };
    static const LPCWSTR invalid_algs[] = { L"aes", L"SHA256", L"RSA", L"NOPE", NULL };
    BCRYPT_CIPHER_FUNCTION_TABLE *tbl = NULL;
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_KEY_HANDLE key;
    UCHAR secret[16] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                         0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10 };
    UCHAR plain[16] = "0123456789abcdef";
    UCHAR cipher[16], dec[16], iv[16];
    ULONG i, res;
    NTSTATUS status;

    ok(pGetCipherInterface != NULL, "GetCipherInterface not found\n");
    if (!pGetCipherInterface) return;

    for (i = 0; i < ARRAY_SIZE(valid_algs); i++)
    {
        tbl = NULL;
        status = pGetCipherInterface(NULL, valid_algs[i], &tbl, 0);
        ok(status == STATUS_SUCCESS, "%s: got %#lx\n", wine_dbgstr_w(valid_algs[i]), status);
        ok(tbl != NULL, "%s: NULL table\n", wine_dbgstr_w(valid_algs[i]));
        if (tbl)
        {
            ok(tbl->Version.MajorVersion == 1 && tbl->Version.MinorVersion == 0,
               "got version %u.%u\n", tbl->Version.MajorVersion, tbl->Version.MinorVersion);
            ok(tbl->OpenAlgorithmProvider && tbl->GetProperty && tbl->SetProperty &&
               tbl->CloseAlgorithmProvider && tbl->GenerateSymmetricKey && tbl->Encrypt &&
               tbl->Decrypt && tbl->ImportKey && tbl->ExportKey && tbl->DuplicateKey &&
               tbl->DestroyKey, "NULL slot in cipher table\n");
        }
    }

    status = pGetCipherInterface(MS_PRIMITIVE_PROVIDER, L"AES", &tbl, 0x1234);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = pGetCipherInterface(L"ArbitraryProvider", L"AES", &tbl, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    for (i = 0; i < ARRAY_SIZE(invalid_algs); i++)
    {
        tbl = (void *)0xdeadbeef;
        status = pGetCipherInterface(NULL, invalid_algs[i], &tbl, 0);
        ok(status == STATUS_NOT_SUPPORTED, "%s: got %#lx\n", wine_dbgstr_w(invalid_algs[i]), status);
    }

    /* Round-trip AES-128-CBC via provider table */
    status = pGetCipherInterface(MS_PRIMITIVE_PROVIDER, L"AES", &tbl, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->OpenAlgorithmProvider(&alg, L"AES", 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->GenerateSymmetricKey(alg, &key, NULL, 0, secret, sizeof(secret), 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    memset(iv, 0x11, sizeof(iv));
    res = 0;
    status = tbl->Encrypt(key, plain, sizeof(plain), NULL, iv, sizeof(iv), cipher, sizeof(cipher), &res, 0);
    ok(status == STATUS_SUCCESS && res == sizeof(cipher), "got %#lx, %lu\n", status, res);

    memset(iv, 0x11, sizeof(iv));
    res = 0;
    status = tbl->Decrypt(key, cipher, sizeof(cipher), NULL, iv, sizeof(iv), dec, sizeof(dec), &res, 0);
    ok(status == STATUS_SUCCESS && res == sizeof(dec), "got %#lx, %lu\n", status, res);
    ok(!memcmp(dec, plain, sizeof(plain)), "decrypted mismatch\n");

    status = tbl->DestroyKey(key);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->CloseAlgorithmProvider(alg, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
}

static void test_hash_interface(void)
{
    static const LPCWSTR valid_algs[] =
    {
        L"MD2", L"MD4", L"MD5", L"SHA1", L"SHA256", L"SHA384", L"SHA512",
        L"AES-GMAC", L"AES-CMAC", L"SHA3-256", L"SHA3-384", L"SHA3-512",
        L"CSHAKE128", L"CSHAKE256", L"KMAC128", L"KMAC256", L"SHAKE128", L"SHAKE256"
    };
    static const LPCWSTR invalid_algs[] = { L"sha256", L"AES", L"NOPE", NULL };
    static const UCHAR expected_abc_sha256[32] =
    {
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad
    };
    BCRYPT_HASH_FUNCTION_TABLE *tbl = NULL;
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_HASH_HANDLE hash;
    UCHAR digest[32];
    ULONG i;
    NTSTATUS status;

    ok(pGetHashInterface != NULL, "GetHashInterface not found\n");
    if (!pGetHashInterface) return;

    for (i = 0; i < ARRAY_SIZE(valid_algs); i++)
    {
        tbl = NULL;
        status = pGetHashInterface(NULL, valid_algs[i], &tbl, 0);
        ok(status == STATUS_SUCCESS, "%s: got %#lx\n", wine_dbgstr_w(valid_algs[i]), status);
        ok(tbl != NULL, "%s: NULL table\n", wine_dbgstr_w(valid_algs[i]));
        if (tbl)
        {
            ok(tbl->Version.MajorVersion == 2 && tbl->Version.MinorVersion == 0,
               "got version %u.%u\n", tbl->Version.MajorVersion, tbl->Version.MinorVersion);
            ok(tbl->OpenAlgorithmProvider && tbl->GetProperty && tbl->SetProperty &&
               tbl->CloseAlgorithmProvider && tbl->CreateHash && tbl->HashData &&
               tbl->FinishHash && tbl->DuplicateHash && tbl->DestroyHash &&
               tbl->CreateMultiHash && tbl->ProcessMultiOperations,
               "NULL slot in hash table\n");
        }
    }

    for (i = 0; i < ARRAY_SIZE(invalid_algs); i++)
    {
        status = pGetHashInterface(NULL, invalid_algs[i], &tbl, 0);
        ok(status == STATUS_NOT_SUPPORTED, "%s: got %#lx\n", wine_dbgstr_w(invalid_algs[i]), status);
    }

    /* Direct vtable SHA-256("abc") KAT */
    status = pGetHashInterface(MS_PRIMITIVE_PROVIDER, L"SHA256", &tbl, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->OpenAlgorithmProvider(&alg, L"SHA256", 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->CreateHash(alg, &hash, NULL, 0, NULL, 0, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->HashData(hash, (UCHAR *)"abc", 3, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->FinishHash(hash, digest, sizeof(digest), 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    ok(!memcmp(digest, expected_abc_sha256, sizeof(digest)), "SHA-256 KAT mismatch\n");
    status = tbl->DestroyHash(hash);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
    status = tbl->CloseAlgorithmProvider(alg, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);
}

static void test_other_interfaces(void)
{
    static const LPCWSTR secret_algs[] = { L"DH", L"ECDH", L"ECDH_P256", L"ECDH_P384", L"ECDH_P521" };
    static const LPCWSTR sig_algs[] = { L"ECDSA", L"ECDSA_P256", L"ECDSA_P384", L"ECDSA_P521",
                                        L"RSA_SIGN", L"DSA", L"ML-DSA", L"Composite-ML-DSA" };
    static const LPCWSTR kdf_algs[] = { L"SP800_108_CTR_HMAC", L"SP800_56A_CONCAT", L"PBKDF2",
                                        L"CAPI_KDF", L"TLS1_1_KDF", L"TLS1_2_KDF", L"HKDF" };
    static const LPCWSTR kem_algs[] = { L"ML-KEM", L"Composite-ML-KEM" };
    BCRYPT_ASYMMETRIC_ENCRYPTION_FUNCTION_TABLE *asym_tbl;
    BCRYPT_SECRET_AGREEMENT_FUNCTION_TABLE *sa_tbl;
    BCRYPT_SIGNATURE_FUNCTION_TABLE *sig_tbl;
    BCRYPT_RNG_FUNCTION_TABLE *rng_tbl;
    BCRYPT_KEY_DERIVATION_FUNCTION_TABLE *kdf_tbl;
    BCRYPT_KEY_ENCAPSULATION_FUNCTION_TABLE *kem_tbl;
    BCRYPT_ALG_HANDLE alg;
    UCHAR rnd[32], zero[32] = { 0 };
    ULONG i;
    NTSTATUS status;

    /* BP-05: Asymmetric Encryption */
    ok(pGetAsymmetricEncryptionInterface != NULL, "GetAsymmetricEncryptionInterface not found\n");
    if (pGetAsymmetricEncryptionInterface)
    {
        asym_tbl = NULL;
        status = pGetAsymmetricEncryptionInterface(NULL, L"RSA", &asym_tbl, 0);
        ok(status == STATUS_SUCCESS && asym_tbl != NULL, "got %#lx\n", status);
        if (asym_tbl)
        {
            ok(asym_tbl->Version.MajorVersion == 1 && asym_tbl->Version.MinorVersion == 0,
               "got %u.%u\n", asym_tbl->Version.MajorVersion, asym_tbl->Version.MinorVersion);
            ok(asym_tbl->OpenAlgorithmProvider && asym_tbl->GetProperty && asym_tbl->SetProperty &&
               asym_tbl->CloseAlgorithmProvider && asym_tbl->GenerateKeyPair && asym_tbl->FinalizeKeyPair &&
               asym_tbl->Encrypt && asym_tbl->Decrypt && asym_tbl->ImportKeyPair && asym_tbl->ExportKey &&
               asym_tbl->DestroyKey && asym_tbl->SignHash && asym_tbl->VerifySignature,
               "NULL slot in asym table\n");
        }
        ok(pGetAsymmetricEncryptionInterface(NULL, L"RSA_SIGN", &asym_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
        ok(pGetAsymmetricEncryptionInterface(NULL, L"ECDSA", &asym_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
        ok(pGetAsymmetricEncryptionInterface(NULL, L"rsa", &asym_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
    }

    /* BP-06: Secret Agreement */
    ok(pGetSecretAgreementInterface != NULL, "GetSecretAgreementInterface not found\n");
    if (pGetSecretAgreementInterface)
    {
        for (i = 0; i < ARRAY_SIZE(secret_algs); i++)
        {
            sa_tbl = NULL;
            status = pGetSecretAgreementInterface(NULL, secret_algs[i], &sa_tbl, 0);
            ok(status == STATUS_SUCCESS && sa_tbl != NULL, "%s: got %#lx\n",
               wine_dbgstr_w(secret_algs[i]), status);
            if (sa_tbl)
            {
                ok(sa_tbl->Version.MajorVersion == 1 && sa_tbl->Version.MinorVersion == 0,
                   "got %u.%u\n", sa_tbl->Version.MajorVersion, sa_tbl->Version.MinorVersion);
                ok(sa_tbl->OpenAlgorithmProvider && sa_tbl->GetProperty && sa_tbl->SetProperty &&
                   sa_tbl->CloseAlgorithmProvider && sa_tbl->SecretAgreement && sa_tbl->DeriveKey &&
                   sa_tbl->DestroySecret && sa_tbl->GenerateKeyPair && sa_tbl->FinalizeKeyPair &&
                   sa_tbl->ImportKeyPair && sa_tbl->ExportKey && sa_tbl->DestroyKey,
                   "NULL slot in secret agreement table\n");
            }
        }
        ok(pGetSecretAgreementInterface(NULL, L"ECDSA_P256", &sa_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
        ok(pGetSecretAgreementInterface(NULL, L"ecdh", &sa_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
    }

    /* BP-07: Signature */
    ok(pGetSignatureInterface != NULL, "GetSignatureInterface not found\n");
    if (pGetSignatureInterface)
    {
        for (i = 0; i < ARRAY_SIZE(sig_algs); i++)
        {
            sig_tbl = NULL;
            status = pGetSignatureInterface(NULL, sig_algs[i], &sig_tbl, 0);
            ok(status == STATUS_SUCCESS && sig_tbl != NULL, "%s: got %#lx\n",
               wine_dbgstr_w(sig_algs[i]), status);
            if (sig_tbl)
            {
                ok(sig_tbl->Version.MajorVersion == 1 && sig_tbl->Version.MinorVersion == 0,
                   "got %u.%u\n", sig_tbl->Version.MajorVersion, sig_tbl->Version.MinorVersion);
                ok(sig_tbl->OpenAlgorithmProvider && sig_tbl->GetProperty && sig_tbl->SetProperty &&
                   sig_tbl->CloseAlgorithmProvider && sig_tbl->GenerateKeyPair && sig_tbl->FinalizeKeyPair &&
                   sig_tbl->SignHash && sig_tbl->VerifySignature && sig_tbl->ImportKeyPair &&
                   sig_tbl->ExportKey && sig_tbl->DestroyKey, "NULL slot in signature table\n");
            }
        }
        ok(pGetSignatureInterface(NULL, L"RSA", &sig_tbl, 0) == STATUS_NOT_SUPPORTED,
           "RSA must not be accepted by GetSignatureInterface\n");
    }

    /* BP-08: RNG (3-arg stdcall ABI check!) */
    ok(pGetRngInterface != NULL, "GetRngInterface not found\n");
    if (pGetRngInterface)
    {
        rng_tbl = NULL;
        status = pGetRngInterface(NULL, &rng_tbl, 0);
        ok(status == STATUS_SUCCESS && rng_tbl != NULL, "got %#lx\n", status);
        status = pGetRngInterface(MS_PRIMITIVE_PROVIDER, &rng_tbl, 0x1234);
        ok(status == STATUS_SUCCESS && rng_tbl != NULL, "got %#lx\n", status);
        if (rng_tbl)
        {
            ok(rng_tbl->Version.MajorVersion == 1 && rng_tbl->Version.MinorVersion == 0,
               "got %u.%u\n", rng_tbl->Version.MajorVersion, rng_tbl->Version.MinorVersion);
            ok(rng_tbl->OpenAlgorithmProvider && rng_tbl->GetProperty && rng_tbl->SetProperty &&
               rng_tbl->CloseAlgorithmProvider && rng_tbl->GenRandom, "NULL slot in rng table\n");

            status = rng_tbl->OpenAlgorithmProvider(&alg, L"NOPE", 0);
            ok(status == STATUS_NOT_SUPPORTED, "got %#lx\n", status);

            status = rng_tbl->OpenAlgorithmProvider(&alg, L"RNG", 0);
            ok(status == STATUS_SUCCESS, "got %#lx\n", status);
            memset(rnd, 0, sizeof(rnd));
            status = rng_tbl->GenRandom(alg, rnd, sizeof(rnd), 0);
            ok(status == STATUS_SUCCESS, "got %#lx\n", status);
            ok(memcmp(rnd, zero, sizeof(rnd)) != 0, "RNG returned all zeroes\n");
            status = rng_tbl->GenRandom(alg, NULL, 0, 0);
            ok(status == STATUS_SUCCESS, "got %#lx\n", status);
            status = rng_tbl->GenRandom(alg, NULL, 4, 0);
            ok(status == STATUS_INVALID_PARAMETER, "got %#lx\n", status);
            status = rng_tbl->CloseAlgorithmProvider(alg, 0);
            ok(status == STATUS_SUCCESS, "got %#lx\n", status);
        }
    }

    /* BP-09: Key Derivation */
    ok(pGetKeyDerivationInterface != NULL, "GetKeyDerivationInterface not found\n");
    if (pGetKeyDerivationInterface)
    {
        for (i = 0; i < ARRAY_SIZE(kdf_algs); i++)
        {
            kdf_tbl = NULL;
            status = pGetKeyDerivationInterface(NULL, kdf_algs[i], &kdf_tbl, 0);
            ok(status == STATUS_SUCCESS && kdf_tbl != NULL, "%s: got %#lx\n",
               wine_dbgstr_w(kdf_algs[i]), status);
            if (kdf_tbl)
            {
                ok(kdf_tbl->Version.MajorVersion == 1 && kdf_tbl->Version.MinorVersion == 0,
                   "got %u.%u\n", kdf_tbl->Version.MajorVersion, kdf_tbl->Version.MinorVersion);
                ok(kdf_tbl->OpenAlgorithmProvider && kdf_tbl->GetProperty && kdf_tbl->SetProperty &&
                   kdf_tbl->CloseAlgorithmProvider && kdf_tbl->GenerateSymmetricKey && kdf_tbl->DestroyKey &&
                   kdf_tbl->KeyDerivation && kdf_tbl->ExportKey && kdf_tbl->ImportKey && kdf_tbl->DuplicateKey,
                   "NULL slot in kdf table\n");
            }
        }
        ok(pGetKeyDerivationInterface(NULL, L"SHA256", &kdf_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
    }

    /* BP-10: Key Encapsulation */
    ok(pGetKeyEncapsulationInterface != NULL, "GetKeyEncapsulationInterface not found\n");
    if (pGetKeyEncapsulationInterface)
    {
        for (i = 0; i < ARRAY_SIZE(kem_algs); i++)
        {
            kem_tbl = NULL;
            status = pGetKeyEncapsulationInterface(NULL, kem_algs[i], &kem_tbl, 0);
            ok(status == STATUS_SUCCESS && kem_tbl != NULL, "%s: got %#lx\n",
               wine_dbgstr_w(kem_algs[i]), status);
            if (kem_tbl)
            {
                ok(kem_tbl->Version.MajorVersion == 1 && kem_tbl->Version.MinorVersion == 0,
                   "got %u.%u\n", kem_tbl->Version.MajorVersion, kem_tbl->Version.MinorVersion);
                ok(kem_tbl->OpenAlgorithmProvider && kem_tbl->GetProperty && kem_tbl->SetProperty &&
                   kem_tbl->CloseAlgorithmProvider && kem_tbl->GenerateKeyPair && kem_tbl->FinalizeKeyPair &&
                   kem_tbl->Encapsulate && kem_tbl->Decapsulate && kem_tbl->ImportKeyPair &&
                   kem_tbl->ExportKey && kem_tbl->DestroyKey, "NULL slot in kem table\n");
            }
        }
        ok(pGetKeyEncapsulationInterface(NULL, L"RSA", &kem_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
        ok(pGetKeyEncapsulationInterface(NULL, L"ml-kem", &kem_tbl, 0) == STATUS_NOT_SUPPORTED,
           "expected STATUS_NOT_SUPPORTED\n");
    }
}

static void test_process_prng(void)
{
    BYTE buf1[32], buf2[32], big[4096], b1;
    GUID guids[100];
    ULONG i, j;
    BOOL ret;

    /* BP-11 */
    ok(pProcessPrng != NULL, "ProcessPrng not found\n");
    if (pProcessPrng)
    {
        ret = pProcessPrng(NULL, 0);
        ok(ret == TRUE, "got %d\n", ret);
        ret = pProcessPrng(&b1, 0);
        ok(ret == TRUE, "got %d\n", ret);
        ret = pProcessPrng(&b1, 1);
        ok(ret == TRUE, "got %d\n", ret);
        ret = pProcessPrng(buf1, sizeof(buf1));
        ok(ret == TRUE, "got %d\n", ret);
        ret = pProcessPrng(buf2, sizeof(buf2));
        ok(ret == TRUE, "got %d\n", ret);
        ok(memcmp(buf1, buf2, sizeof(buf1)) != 0, "two 32-byte outputs matched\n");
        ret = pProcessPrng(big, sizeof(big));
        ok(ret == TRUE, "got %d\n", ret);
    }

    /* BP-12 */
    ok(pProcessPrngGuid != NULL, "ProcessPrngGuid not found\n");
    if (pProcessPrngGuid)
    {
        for (i = 0; i < ARRAY_SIZE(guids); i++)
        {
            ret = pProcessPrngGuid(&guids[i]);
            ok(ret == TRUE, "got %d\n", ret);
            ok((guids[i].Data3 & 0xf000) == 0x4000, "wrong version nibble %04x\n", guids[i].Data3);
            ok((guids[i].Data4[0] & 0xc0) == 0x80, "wrong variant bits %02x\n", guids[i].Data4[0]);
            for (j = 0; j < i; j++)
                ok(memcmp(&guids[i], &guids[j], sizeof(GUID)) != 0, "duplicate GUID\n");
        }
    }
}

static void test_rsa_blob_conversion(void)
{
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_KEY_HANDLE key, full_key;
    BCRYPT_RSAKEY_BLOB *hdr, bad_hdr;
    UCHAR *priv_blob, *full_blob, *bad_blob;
    UCHAR msg[16] = "hello rsa crt!!", enc[256], dec[256];
    ULONG priv_len, full_len, req_len, expected_full, enc_len, dec_len;
    ULONG bitlens[2] = { 1024, 2048 };
    ULONG k;
    NTSTATUS status;

    ok(pMSCryptConvertRsaPrivateBlobToFullRsaBlob != NULL,
       "MSCryptConvertRsaPrivateBlobToFullRsaBlob not found\n");
    if (!pMSCryptConvertRsaPrivateBlobToFullRsaBlob) return;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_RSA_ALGORITHM, NULL, 0);
    ok(status == STATUS_SUCCESS, "got %#lx\n", status);

    /* BP-13: Valid 1024-bit and 2048-bit RSA2 -> RSA3 conversion */
    for (k = 0; k < ARRAY_SIZE(bitlens); k++)
    {
        status = BCryptGenerateKeyPair(alg, &key, bitlens[k], 0);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);
        status = BCryptFinalizeKeyPair(key, 0);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);

        priv_len = 0;
        status = BCryptExportKey(key, NULL, BCRYPT_RSAPRIVATE_BLOB, NULL, 0, &priv_len, 0);
        ok(status == STATUS_SUCCESS && priv_len > sizeof(BCRYPT_RSAKEY_BLOB), "got %#lx, %lu\n", status, priv_len);
        priv_blob = malloc(priv_len);
        status = BCryptExportKey(key, NULL, BCRYPT_RSAPRIVATE_BLOB, priv_blob, priv_len, &priv_len, 0);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);

        hdr = (BCRYPT_RSAKEY_BLOB *)priv_blob;
        ok(hdr->Magic == BCRYPT_RSAPRIVATE_MAGIC, "got %#lx\n", hdr->Magic);
        expected_full = sizeof(*hdr) + hdr->cbPublicExp + 2 * hdr->cbModulus + 3 * hdr->cbPrime1 + 2 * hdr->cbPrime2;

        /* (a) Size query */
        req_len = 0;
        status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(priv_blob, priv_len, NULL, 0, &req_len);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);
        ok(req_len == expected_full, "got %lu, expected %lu\n", req_len, expected_full);

        /* (b) Undersized output buffer */
        full_blob = malloc(req_len);
        full_len = 0;
        status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(priv_blob, priv_len, full_blob, req_len - 1, &full_len);
        ok(status == STATUS_BUFFER_TOO_SMALL, "got %#lx\n", status);
        ok(full_len == req_len, "got %lu\n", full_len);

        /* (c) Exact output buffer */
        full_len = 0;
        status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(priv_blob, priv_len, full_blob, req_len, &full_len);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);
        ok(full_len == req_len, "got %lu\n", full_len);
        ok(((BCRYPT_RSAKEY_BLOB *)full_blob)->Magic == BCRYPT_RSAFULLPRIVATE_MAGIC,
           "got magic %#lx\n", ((BCRYPT_RSAKEY_BLOB *)full_blob)->Magic);

        /* Re-import RSA3 and decrypt ciphertext encrypted with original key */
        full_key = NULL;
        status = BCryptImportKeyPair(alg, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, &full_key, full_blob, full_len, 0);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);

        enc_len = 0;
        status = BCryptEncrypt(key, msg, sizeof(msg), NULL, NULL, 0, enc, sizeof(enc), &enc_len, BCRYPT_PAD_PKCS1);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);

        dec_len = 0;
        memset(dec, 0, sizeof(dec));
        status = BCryptDecrypt(full_key, enc, enc_len, NULL, NULL, 0, dec, sizeof(dec), &dec_len, BCRYPT_PAD_PKCS1);
        ok(status == STATUS_SUCCESS, "got %#lx\n", status);
        ok(dec_len == sizeof(msg) && !memcmp(dec, msg, sizeof(msg)), "decrypted payload mismatch\n");

        /* Corrupted modulus (p*q != n) must fail */
        bad_blob = malloc(priv_len);
        memcpy(bad_blob, priv_blob, priv_len);
        bad_blob[sizeof(*hdr) + hdr->cbPublicExp + hdr->cbModulus - 1] ^= 0x02;
        status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(bad_blob, priv_len, full_blob, req_len, &full_len);
        ok(status == NTE_BAD_DATA, "corrupted modulus got %#lx\n", status);
        free(bad_blob);

        /* BP-14 error cases on valid blob shape */
        if (k == 0)
        {
            /* Truncated input */
            status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(priv_blob, priv_len - 1, full_blob, req_len, &full_len);
            ok(status == NTE_BAD_DATA, "truncated input got %#lx\n", status);

            /* RSA3 magic rejected */
            status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(full_blob, full_len, NULL, 0, &full_len);
            ok(status == NTE_BAD_DATA, "RSA3 magic got %#lx\n", status);
        }

        BCryptDestroyKey(full_key);
        BCryptDestroyKey(key);
        free(full_blob);
        free(priv_blob);
    }

    /* BP-14: NULL ptrs, short input, wrong magic, overflow, invalid BitLength */
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(NULL, 24, NULL, 0, &req_len);
    ok(status == STATUS_INVALID_PARAMETER, "got %#lx\n", status);

    memset(&bad_hdr, 0, sizeof(bad_hdr));
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob((PUCHAR)&bad_hdr, sizeof(bad_hdr), NULL, 0, NULL);
    ok(status == STATUS_INVALID_PARAMETER, "got %#lx\n", status);

    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob((PUCHAR)&bad_hdr, sizeof(bad_hdr) - 1, NULL, 0, &req_len);
    ok(status == NTE_BAD_DATA, "got %#lx\n", status);

    bad_hdr.Magic = BCRYPT_RSAPUBLIC_MAGIC;
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob((PUCHAR)&bad_hdr, sizeof(bad_hdr), NULL, 0, &req_len);
    ok(status == NTE_BAD_DATA, "got %#lx\n", status);

    /* Integer overflow */
    bad_hdr.Magic = BCRYPT_RSAPRIVATE_MAGIC;
    bad_hdr.BitLength = 1024;
    bad_hdr.cbPublicExp = 0x80000000;
    bad_hdr.cbModulus = 0x80000000;
    bad_hdr.cbPrime1 = 64;
    bad_hdr.cbPrime2 = 64;
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob((PUCHAR)&bad_hdr, sizeof(bad_hdr), NULL, 0, &req_len);
    ok(status == NTE_BAD_DATA, "got %#lx\n", status);

    /* BitLength < 256 -> NTE_NOT_SUPPORTED */
    bad_blob = calloc(1, 128);
    hdr = (BCRYPT_RSAKEY_BLOB *)bad_blob;
    hdr->Magic = BCRYPT_RSAPRIVATE_MAGIC;
    hdr->BitLength = 128;
    hdr->cbPublicExp = 3;
    hdr->cbModulus = 16;
    hdr->cbPrime1 = 8;
    hdr->cbPrime2 = 8;
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(bad_blob, 128, NULL, 0, &req_len);
    ok(status == NTE_NOT_SUPPORTED, "BitLength=128 got %#lx\n", status);

    /* BitLength > 16384 -> NTE_NOT_SUPPORTED */
    free(bad_blob);
    bad_blob = calloc(1, 8256);
    hdr = (BCRYPT_RSAKEY_BLOB *)bad_blob;
    hdr->Magic = BCRYPT_RSAPRIVATE_MAGIC;
    hdr->BitLength = 32768;
    hdr->cbPublicExp = 3;
    hdr->cbModulus = 4096;
    hdr->cbPrime1 = 2048;
    hdr->cbPrime2 = 2048;
    status = pMSCryptConvertRsaPrivateBlobToFullRsaBlob(bad_blob, 8256, NULL, 0, &req_len);
    ok(status == NTE_NOT_SUPPORTED, "BitLength=32768 got %#lx\n", status);
    free(bad_blob);

    BCryptCloseAlgorithmProvider(alg, 0);
}

START_TEST(bcryptprimitives)
{
    HMODULE mod = LoadLibraryA("bcryptprimitives.dll");
    ok(mod != NULL, "failed to load bcryptprimitives.dll: %lu\n", GetLastError());
    if (!mod) return;

    pProcessPrng = (void *)GetProcAddress(mod, "ProcessPrng");
    pProcessPrngGuid = (void *)GetProcAddress(mod, "ProcessPrngGuid");
    pGetCipherInterface = (void *)GetProcAddress(mod, "GetCipherInterface");
    pGetHashInterface = (void *)GetProcAddress(mod, "GetHashInterface");
    pGetAsymmetricEncryptionInterface = (void *)GetProcAddress(mod, "GetAsymmetricEncryptionInterface");
    pGetSecretAgreementInterface = (void *)GetProcAddress(mod, "GetSecretAgreementInterface");
    pGetSignatureInterface = (void *)GetProcAddress(mod, "GetSignatureInterface");
    pGetRngInterface = (void *)GetProcAddress(mod, "GetRngInterface");
    pGetKeyDerivationInterface = (void *)GetProcAddress(mod, "GetKeyDerivationInterface");
    pGetKeyEncapsulationInterface = (void *)GetProcAddress(mod, "GetKeyEncapsulationInterface");
    pMSCryptConvertRsaPrivateBlobToFullRsaBlob = (void *)GetProcAddress(mod, "MSCryptConvertRsaPrivateBlobToFullRsaBlob");

    test_table_layouts();
    test_cipher_interface();
    test_hash_interface();
    test_other_interfaces();
    test_process_prng();
    test_rsa_blob_conversion();

    FreeLibrary(mod);
}
