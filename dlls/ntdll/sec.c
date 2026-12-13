/*
 *	Security functions
 *
 *	Copyright 1996-1998 Marcus Meissner
 * 	Copyright 2003 CodeWeavers Inc. (Ulrich Czekalla)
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
#include <time.h>
#include <ctype.h>
#include <math.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "ntdll_misc.h"
#include "ddk/ntddk.h"
#include "symcrypt.h"
#include "wine/exception.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/* wrappers for symcrypt */
SYMCRYPT_CPU_FEATURES SYMCRYPT_CALL SymCryptCpuFeaturesNeverPresent(void) { return 0; }
void SYMCRYPT_CALL SymCryptFatal( UINT32 fatalCode ) { }
void SYMCRYPT_CALL SymCryptInjectError( PBYTE pbBuf, SIZE_T cbBuf ) { }
#if SYMCRYPT_CPU_X86 | SYMCRYPT_CPU_AMD64
SYMCRYPT_ERROR SYMCRYPT_CALL SymCryptSaveXmm( PSYMCRYPT_EXTENDED_SAVE_DATA pSaveArea ) { return SYMCRYPT_NO_ERROR; }
void SYMCRYPT_CALL SymCryptRestoreXmm( PSYMCRYPT_EXTENDED_SAVE_DATA pSaveArea ) { }
#endif
__ASM_GLOBAL_IMPORT(memcmp)
__ASM_GLOBAL_IMPORT(memcpy)
__ASM_GLOBAL_IMPORT(memset)

#define SELF_RELATIVE_FIELD(sd,field) ((BYTE *)(sd) + ((SECURITY_DESCRIPTOR_RELATIVE *)(sd))->field)

static const SID world_sid = { SID_REVISION, 1, { SECURITY_WORLD_SID_AUTHORITY} , { SECURITY_WORLD_RID } };
static const DWORD world_access_acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + sizeof(world_sid) - sizeof(DWORD);

static void get_world_access_acl( PACL acl )
{
    PACCESS_ALLOWED_ACE ace = (PACCESS_ALLOWED_ACE)(acl + 1);

    acl->AclRevision = ACL_REVISION;
    acl->Sbz1 = 0;
    acl->AclSize = world_access_acl_size;
    acl->AceCount = 1;
    acl->Sbz2 = 0;
    ace->Header.AceType = ACCESS_ALLOWED_ACE_TYPE;
    ace->Header.AceFlags = CONTAINER_INHERIT_ACE;
    ace->Header.AceSize = sizeof(ACCESS_ALLOWED_ACE) + sizeof(world_sid) - sizeof(DWORD);
    ace->Mask = 0xf3ffffff; /* Everything except reserved bits */
    memcpy( &ace->SidStart, &world_sid, sizeof(world_sid) );
}

/* helper function to retrieve active length of an ACL */
static size_t acl_bytesInUse(PACL pAcl)
{
    int i;
    size_t bytesInUse = sizeof(ACL);
    PACE_HEADER ace = (PACE_HEADER) (pAcl + 1);
    for (i = 0; i < pAcl->AceCount; i++)
    {
	bytesInUse += ace->AceSize;
	ace = (PACE_HEADER)(((BYTE*)ace)+ace->AceSize);
    }
    return bytesInUse;
}

/* helper function to copy an ACL */
static BOOLEAN copy_acl(DWORD nDestinationAclLength, PACL pDestinationAcl, PACL pSourceAcl)
{
    DWORD size;

    if (!pSourceAcl || !RtlValidAcl(pSourceAcl))
        return FALSE;

    size = pSourceAcl->AclSize;
    if (nDestinationAclLength < size)
        return FALSE;

    memmove(pDestinationAcl, pSourceAcl, size);
    return TRUE;
}

/* generically adds an ACE to an ACL */
static NTSTATUS add_access_ace(PACL pAcl, DWORD dwAceRevision, DWORD dwAceFlags,
                               DWORD dwAccessMask, PSID pSid, DWORD dwAceType)
{
    ACE_HEADER *pAceHeader;
    DWORD dwLengthSid;
    DWORD dwAceSize;
    DWORD *pAccessMask;
    DWORD *pSidStart;

    if (!RtlValidSid(pSid))
        return STATUS_INVALID_SID;

    if (pAcl->AclRevision > MAX_ACL_REVISION || dwAceRevision > MAX_ACL_REVISION)
        return STATUS_REVISION_MISMATCH;

    if (!RtlValidAcl(pAcl))
        return STATUS_INVALID_ACL;

    if (!RtlFirstFreeAce(pAcl, &pAceHeader))
        return STATUS_INVALID_ACL;

    if (!pAceHeader)
        return STATUS_ALLOTTED_SPACE_EXCEEDED;

    /* calculate generic size of the ACE */
    dwLengthSid = RtlLengthSid(pSid);
    dwAceSize = sizeof(ACE_HEADER) + sizeof(DWORD) + dwLengthSid;
    if ((char *)pAceHeader + dwAceSize > (char *)pAcl + pAcl->AclSize)
        return STATUS_ALLOTTED_SPACE_EXCEEDED;

    /* fill the new ACE */
    pAceHeader->AceType = dwAceType;
    pAceHeader->AceFlags = dwAceFlags;
    pAceHeader->AceSize = dwAceSize;

    /* skip past the ACE_HEADER of the ACE */
    pAccessMask = (DWORD *)(pAceHeader + 1);
    *pAccessMask = dwAccessMask;

    /* skip past ACE->Mask */
    pSidStart = pAccessMask + 1;
    RtlCopySid(dwLengthSid, pSidStart, pSid);

    pAcl->AclRevision = max(pAcl->AclRevision, dwAceRevision);
    pAcl->AceCount++;

    return STATUS_SUCCESS;
}

/*
 *	SID FUNCTIONS
 */

/******************************************************************************
 *  RtlAllocateAndInitializeSid		[NTDLL.@]
 *
 */
NTSTATUS WINAPI RtlAllocateAndInitializeSid (
	PSID_IDENTIFIER_AUTHORITY pIdentifierAuthority,
	BYTE nSubAuthorityCount,
	DWORD nSubAuthority0, DWORD nSubAuthority1,
	DWORD nSubAuthority2, DWORD nSubAuthority3,
	DWORD nSubAuthority4, DWORD nSubAuthority5,
	DWORD nSubAuthority6, DWORD nSubAuthority7,
	PSID *pSid )
{
    SID *tmp_sid;

    TRACE("(%p, 0x%04x,0x%08lx,0x%08lx,0x%08lx,0x%08lx,0x%08lx,0x%08lx,0x%08lx,0x%08lx,%p)\n",
		pIdentifierAuthority,nSubAuthorityCount,
		nSubAuthority0, nSubAuthority1,	nSubAuthority2, nSubAuthority3,
		nSubAuthority4, nSubAuthority5,	nSubAuthority6, nSubAuthority7, pSid);

    if (nSubAuthorityCount > 8) return STATUS_INVALID_SID;

    if (!(tmp_sid= RtlAllocateHeap( GetProcessHeap(), 0,
                                    RtlLengthRequiredSid(nSubAuthorityCount))))
        return STATUS_NO_MEMORY;

    tmp_sid->Revision = SID_REVISION;

    if (pIdentifierAuthority)
        tmp_sid->IdentifierAuthority = *pIdentifierAuthority;
    tmp_sid->SubAuthorityCount = nSubAuthorityCount;

    switch( nSubAuthorityCount )
    {
        case 8: tmp_sid->SubAuthority[7]= nSubAuthority7;
            /* fall through */
        case 7: tmp_sid->SubAuthority[6]= nSubAuthority6;
            /* fall through */
        case 6: tmp_sid->SubAuthority[5]= nSubAuthority5;
            /* fall through */
        case 5: tmp_sid->SubAuthority[4]= nSubAuthority4;
            /* fall through */
        case 4: tmp_sid->SubAuthority[3]= nSubAuthority3;
            /* fall through */
        case 3: tmp_sid->SubAuthority[2]= nSubAuthority2;
            /* fall through */
        case 2: tmp_sid->SubAuthority[1]= nSubAuthority1;
            /* fall through */
        case 1: tmp_sid->SubAuthority[0]= nSubAuthority0;
        break;
    }
    *pSid = tmp_sid;
    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlEqualSid		[NTDLL.@]
 *
 * Determine if two SIDs are equal.
 *
 * PARAMS
 *  pSid1 [I] Source SID
 *  pSid2 [I] SID to compare with
 *
 * RETURNS
 *  TRUE, if pSid1 is equal to pSid2,
 *  FALSE otherwise.
 */
BOOL WINAPI RtlEqualSid( PSID pSid1, PSID pSid2 )
{
    if (!RtlValidSid(pSid1) || !RtlValidSid(pSid2))
        return FALSE;

    if (*RtlSubAuthorityCountSid(pSid1) != *RtlSubAuthorityCountSid(pSid2))
        return FALSE;

    if (memcmp(pSid1, pSid2, RtlLengthSid(pSid1)) != 0)
        return FALSE;

    return TRUE;
}

/******************************************************************************
 * RtlEqualPrefixSid	[NTDLL.@]
 */
BOOL WINAPI RtlEqualPrefixSid (PSID pSid1, PSID pSid2)
{
    if (!RtlValidSid(pSid1) || !RtlValidSid(pSid2))
        return FALSE;

    if (*RtlSubAuthorityCountSid(pSid1) != *RtlSubAuthorityCountSid(pSid2))
        return FALSE;

    if (memcmp(pSid1, pSid2, RtlLengthRequiredSid(((SID*)pSid1)->SubAuthorityCount - 1)) != 0)
        return FALSE;

    return TRUE;
}


/******************************************************************************
 *  RtlFreeSid		[NTDLL.@]
 *
 * Free the resources used by a SID.
 *
 * PARAMS
 *  pSid [I] SID to Free.
 *
 * RETURNS
 *  STATUS_SUCCESS.
 */
DWORD WINAPI RtlFreeSid(PSID pSid)
{
	TRACE("(%p)\n", pSid);
	RtlFreeHeap( GetProcessHeap(), 0, pSid );
	return STATUS_SUCCESS;
}

/**************************************************************************
 * RtlLengthRequiredSid	[NTDLL.@]
 *
 * Determine the amount of memory a SID will use
 *
 * PARAMS
 *   nrofsubauths [I] Number of Sub Authorities in the SID.
 *
 * RETURNS
 *   The size, in bytes, of a SID with nrofsubauths Sub Authorities.
 */
DWORD WINAPI RtlLengthRequiredSid(DWORD nrofsubauths)
{
	return (nrofsubauths-1)*sizeof(DWORD) + sizeof(SID);
}

/**************************************************************************
 *                 RtlLengthSid				[NTDLL.@]
 *
 * Determine the amount of memory a SID is using
 *
 * PARAMS
 *  pSid [I] SID to get the size of.
 *
 * RETURNS
 *  The size, in bytes, of pSid.
 */
DWORD WINAPI RtlLengthSid(PSID pSid)
{
	return RtlLengthRequiredSid(*RtlSubAuthorityCountSid(pSid));
}

/**************************************************************************
 *                 RtlInitializeSid			[NTDLL.@]
 */
NTSTATUS WINAPI RtlInitializeSid(
	PSID pSid,
	PSID_IDENTIFIER_AUTHORITY pIdentifierAuthority,
	BYTE nSubAuthorityCount)
{
	int i;
	SID* pisid=pSid;

	if (nSubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
	  return STATUS_INVALID_PARAMETER;

	pisid->Revision = SID_REVISION;
	pisid->SubAuthorityCount = nSubAuthorityCount;
	if (pIdentifierAuthority)
	  pisid->IdentifierAuthority = *pIdentifierAuthority;

	for (i = 0; i < nSubAuthorityCount; i++)
	  *RtlSubAuthoritySid(pSid, i) = 0;

	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlSubAuthoritySid			[NTDLL.@]
 *
 * Return the Sub Authority of a SID
 *
 * PARAMS
 *   pSid          [I] SID to get the Sub Authority from.
 *   nSubAuthority [I] Sub Authority number.
 *
 * RETURNS
 *   A pointer to The Sub Authority value of pSid.
 */
LPDWORD WINAPI RtlSubAuthoritySid( PSID pSid, DWORD nSubAuthority )
{
    return &(((SID*)pSid)->SubAuthority[nSubAuthority]);
}

/**************************************************************************
 * RtlIdentifierAuthoritySid	[NTDLL.@]
 *
 * Return the Identifier Authority of a SID.
 *
 * PARAMS
 *   pSid [I] SID to get the Identifier Authority from.
 *
 * RETURNS
 *   A pointer to the Identifier Authority value of pSid.
 */
PSID_IDENTIFIER_AUTHORITY WINAPI RtlIdentifierAuthoritySid( PSID pSid )
{
    return &(((SID*)pSid)->IdentifierAuthority);
}

/**************************************************************************
 *                 RtlSubAuthorityCountSid		[NTDLL.@]
 *
 * Get the number of Sub Authorities in a SID.
 *
 * PARAMS
 *   pSid [I] SID to get the count from.
 *
 * RETURNS
 *  A pointer to the Sub Authority count of pSid.
 */
LPBYTE WINAPI RtlSubAuthorityCountSid(PSID pSid)
{
    return &(((SID*)pSid)->SubAuthorityCount);
}

/**************************************************************************
 *                 RtlCopySid				[NTDLL.@]
 */
NTSTATUS WINAPI RtlCopySid( DWORD destlen, PSID dest, PSID source )
{
	DWORD len = RtlLengthSid(source);

	if (destlen < len) return STATUS_BUFFER_TOO_SMALL;
	memmove(dest, source, len);
	return STATUS_SUCCESS;
}

/******************************************************************************
 * RtlValidSid [NTDLL.@]
 *
 * Determine if a SID is valid.
 *
 * PARAMS
 *   pSid [I] SID to check
 *
 * RETURNS
 *   TRUE if pSid is valid,
 *   FALSE otherwise.
 */
BOOLEAN WINAPI RtlValidSid( PSID pSid )
{
    BOOL ret;
    __TRY
    {
        ret = TRUE;
        if (!pSid || ((SID*)pSid)->Revision != SID_REVISION ||
            ((SID*)pSid)->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
        {
            ret = FALSE;
        }
    }
    __EXCEPT_PAGE_FAULT
    {
        WARN("(%p): invalid pointer!\n", pSid);
        return FALSE;
    }
    __ENDTRY
    return ret;
}


/*
 *	security descriptor functions
 */

/**************************************************************************
 * RtlCreateSecurityDescriptor			[NTDLL.@]
 *
 * Initialise a SECURITY_DESCRIPTOR.
 *
 * PARAMS
 *  lpsd [O] Descriptor to initialise.
 *  rev  [I] Revision, must be set to SECURITY_DESCRIPTOR_REVISION.
 *
 * RETURNS
 *  Success: STATUS_SUCCESS.
 *  Failure: STATUS_UNKNOWN_REVISION if rev is incorrect.
 */
NTSTATUS WINAPI RtlCreateSecurityDescriptor(
	PSECURITY_DESCRIPTOR lpsd,
	DWORD rev)
{
	if (rev!=SECURITY_DESCRIPTOR_REVISION)
		return STATUS_UNKNOWN_REVISION;
	memset(lpsd,'\0',sizeof(SECURITY_DESCRIPTOR));
	((SECURITY_DESCRIPTOR*)lpsd)->Revision = SECURITY_DESCRIPTOR_REVISION;
	return STATUS_SUCCESS;
}

/**************************************************************************
 * RtlCopySecurityDescriptor            [NTDLL.@]
 *
 * Copies an absolute or self-relative SECURITY_DESCRIPTOR.
 *
 * PARAMS
 *  pSourceSD      [O] SD to copy from.
 *  pDestinationSD [I] Destination SD.
 *
 * RETURNS
 *  Success: STATUS_SUCCESS.
 *  Failure: STATUS_UNKNOWN_REVISION if rev is incorrect.
 */
NTSTATUS WINAPI RtlCopySecurityDescriptor(PSECURITY_DESCRIPTOR pSourceSD, PSECURITY_DESCRIPTOR pDestinationSD)
{
    PSID Owner, Group;
    PACL Dacl, Sacl;
    DWORD length;

    if (((SECURITY_DESCRIPTOR *)pSourceSD)->Control & SE_SELF_RELATIVE)
    {
        SECURITY_DESCRIPTOR_RELATIVE *src = pSourceSD;
        SECURITY_DESCRIPTOR_RELATIVE *dst = pDestinationSD;

        if (src->Revision != SECURITY_DESCRIPTOR_REVISION)
            return STATUS_UNKNOWN_REVISION;

        *dst = *src;
        if (src->Owner)
        {
            Owner = (PSID)SELF_RELATIVE_FIELD( src, Owner );
            length = RtlLengthSid( Owner );
            RtlCopySid(length, SELF_RELATIVE_FIELD( dst, Owner ), Owner);
        }
        if (src->Group)
        {
            Group = (PSID)SELF_RELATIVE_FIELD( src, Group );
            length = RtlLengthSid( Group );
            RtlCopySid(length, SELF_RELATIVE_FIELD( dst, Group ), Group);
        }
        if ((src->Control & SE_SACL_PRESENT) && src->Sacl)
        {
            Sacl = (PACL)SELF_RELATIVE_FIELD( src, Sacl );
            copy_acl(Sacl->AclSize, (PACL)SELF_RELATIVE_FIELD( dst, Sacl ), Sacl);
        }
        if ((src->Control & SE_DACL_PRESENT) && src->Dacl)
        {
            Dacl = (PACL)SELF_RELATIVE_FIELD( src, Dacl );
            copy_acl(Dacl->AclSize, (PACL)SELF_RELATIVE_FIELD( dst, Dacl ), Dacl);
        }
    }
    else
    {
        SECURITY_DESCRIPTOR *src = pSourceSD;
        SECURITY_DESCRIPTOR *dst = pDestinationSD;

        if (src->Revision != SECURITY_DESCRIPTOR_REVISION)
            return STATUS_UNKNOWN_REVISION;

        *dst = *src;
        if (src->Owner)
        {
            length = RtlLengthSid( src->Owner );
            dst->Owner = RtlAllocateHeap(GetProcessHeap(), 0, length);
            RtlCopySid(length, dst->Owner, src->Owner);
        }
        if (src->Group)
        {
            length = RtlLengthSid( src->Group );
            dst->Group = RtlAllocateHeap(GetProcessHeap(), 0, length);
            RtlCopySid(length, dst->Group, src->Group);
        }
        if (src->Control & SE_SACL_PRESENT)
        {
            length = src->Sacl->AclSize;
            dst->Sacl = RtlAllocateHeap(GetProcessHeap(), 0, length);
            copy_acl(length, dst->Sacl, src->Sacl);
        }
        if (src->Control & SE_DACL_PRESENT)
        {
            length = src->Dacl->AclSize;
            dst->Dacl = RtlAllocateHeap(GetProcessHeap(), 0, length);
            copy_acl(length, dst->Dacl, src->Dacl);
        }
    }

    return STATUS_SUCCESS;
}

/**************************************************************************
 * RtlValidSecurityDescriptor			[NTDLL.@]
 */
BOOLEAN WINAPI RtlValidSecurityDescriptor(PSECURITY_DESCRIPTOR descriptor)
{
    SECURITY_DESCRIPTOR *sd = descriptor;
    return sd && sd->Revision == SECURITY_DESCRIPTOR_REVISION;
}

/**************************************************************************
 * RtlValidRelativeSecurityDescriptor		[NTDLL.@]
 */
BOOLEAN WINAPI RtlValidRelativeSecurityDescriptor(PSECURITY_DESCRIPTOR descriptor,
    ULONG length, SECURITY_INFORMATION info)
{
    const SECURITY_DESCRIPTOR_RELATIVE *sd = descriptor;

    TRACE("%p,%lu,%#lx\n", descriptor, length, info);
    if (!sd || length < sizeof(*sd)) return FALSE;
    if (sd->Revision != SECURITY_DESCRIPTOR_REVISION) return FALSE;
    if (!(sd->Control & SE_SELF_RELATIVE)) return FALSE;
    return RtlValidSecurityDescriptor(descriptor);
}

/**************************************************************************
 *  RtlLengthSecurityDescriptor			[NTDLL.@]
 */
ULONG WINAPI RtlLengthSecurityDescriptor(
	PSECURITY_DESCRIPTOR pSecurityDescriptor)
{
	ULONG size;

	if ( pSecurityDescriptor == NULL )
		return 0;

	if (((SECURITY_DESCRIPTOR *)pSecurityDescriptor)->Control & SE_SELF_RELATIVE)
        {
            SECURITY_DESCRIPTOR_RELATIVE *sd = pSecurityDescriptor;
            size = sizeof(*sd);
            if (sd->Owner) size += RtlLengthSid((PSID)SELF_RELATIVE_FIELD(sd,Owner));
            if (sd->Group) size += RtlLengthSid((PSID)SELF_RELATIVE_FIELD(sd,Group));
            if ((sd->Control & SE_SACL_PRESENT) && sd->Sacl)
		size += ((PACL)SELF_RELATIVE_FIELD(sd,Sacl))->AclSize;
            if ((sd->Control & SE_DACL_PRESENT) && sd->Dacl)
		size += ((PACL)SELF_RELATIVE_FIELD(sd,Dacl))->AclSize;
        }
        else
        {
            SECURITY_DESCRIPTOR *sd = pSecurityDescriptor;
            size = sizeof(*sd);
            if (sd->Owner) size += RtlLengthSid( sd->Owner );
            if (sd->Group) size += RtlLengthSid( sd->Group );
            if ((sd->Control & SE_SACL_PRESENT) && sd->Sacl) size += sd->Sacl->AclSize;
            if ((sd->Control & SE_DACL_PRESENT) && sd->Dacl) size += sd->Dacl->AclSize;
        }
	return size;
}

/******************************************************************************
 *  RtlGetDaclSecurityDescriptor		[NTDLL.@]
 *
 */
NTSTATUS WINAPI RtlGetDaclSecurityDescriptor(
	IN PSECURITY_DESCRIPTOR pSecurityDescriptor,
	OUT PBOOLEAN lpbDaclPresent,
	OUT PACL *pDacl,
	OUT PBOOLEAN lpbDaclDefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	TRACE("(%p,%p,%p,%p)\n",
	pSecurityDescriptor, lpbDaclPresent, pDacl, lpbDaclDefaulted);

	if (lpsd->Revision != SECURITY_DESCRIPTOR_REVISION)
	  return STATUS_UNKNOWN_REVISION ;

	if ( (*lpbDaclPresent = (SE_DACL_PRESENT & lpsd->Control) ? 1 : 0) )
	{
            if (lpsd->Control & SE_SELF_RELATIVE)
            {
                SECURITY_DESCRIPTOR_RELATIVE *sdr = pSecurityDescriptor;
                if (sdr->Dacl) *pDacl = (PACL)SELF_RELATIVE_FIELD( sdr, Dacl );
                else *pDacl = NULL;
            }
            else *pDacl = lpsd->Dacl;

            *lpbDaclDefaulted = (lpsd->Control & SE_DACL_DEFAULTED) != 0;
        }
        else
        {
            *pDacl = NULL;
            *lpbDaclDefaulted = 0;
        }

	return STATUS_SUCCESS;
}

/**************************************************************************
 *  RtlSetDaclSecurityDescriptor		[NTDLL.@]
 */
NTSTATUS WINAPI RtlSetDaclSecurityDescriptor (
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	BOOLEAN daclpresent,
	PACL dacl,
	BOOLEAN dacldefaulted )
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if (lpsd->Revision!=SECURITY_DESCRIPTOR_REVISION)
		return STATUS_UNKNOWN_REVISION;
	if (lpsd->Control & SE_SELF_RELATIVE)
		return STATUS_INVALID_SECURITY_DESCR;

	if (!daclpresent)
	{
		lpsd->Control &= ~SE_DACL_PRESENT;
		return STATUS_SUCCESS;
	}

	lpsd->Control |= SE_DACL_PRESENT;
	lpsd->Dacl = dacl;

	if (dacldefaulted)
		lpsd->Control |= SE_DACL_DEFAULTED;
	else
		lpsd->Control &= ~SE_DACL_DEFAULTED;

	return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlGetSaclSecurityDescriptor		[NTDLL.@]
 *
 */
NTSTATUS WINAPI RtlGetSaclSecurityDescriptor(
	IN PSECURITY_DESCRIPTOR pSecurityDescriptor,
	OUT PBOOLEAN lpbSaclPresent,
	OUT PACL *pSacl,
	OUT PBOOLEAN lpbSaclDefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	TRACE("(%p,%p,%p,%p)\n",
	pSecurityDescriptor, lpbSaclPresent, pSacl, lpbSaclDefaulted);

	if (lpsd->Revision != SECURITY_DESCRIPTOR_REVISION)
	  return STATUS_UNKNOWN_REVISION;

	if ( (*lpbSaclPresent = (SE_SACL_PRESENT & lpsd->Control) ? 1 : 0) )
	{
            if (lpsd->Control & SE_SELF_RELATIVE)
            {
                SECURITY_DESCRIPTOR_RELATIVE *sdr = pSecurityDescriptor;
                if (sdr->Sacl) *pSacl = (PACL)SELF_RELATIVE_FIELD( sdr, Sacl );
                else *pSacl = NULL;
            }
            else *pSacl = lpsd->Sacl;

            *lpbSaclDefaulted = (lpsd->Control & SE_SACL_DEFAULTED) != 0;
	}
	return STATUS_SUCCESS;
}

/**************************************************************************
 * RtlSetSaclSecurityDescriptor			[NTDLL.@]
 */
NTSTATUS WINAPI RtlSetSaclSecurityDescriptor (
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	BOOLEAN saclpresent,
	PACL sacl,
	BOOLEAN sacldefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if (lpsd->Revision!=SECURITY_DESCRIPTOR_REVISION)
		return STATUS_UNKNOWN_REVISION;
	if (lpsd->Control & SE_SELF_RELATIVE)
		return STATUS_INVALID_SECURITY_DESCR;
	if (!saclpresent) {
		lpsd->Control &= ~SE_SACL_PRESENT;
		return 0;
	}
	lpsd->Control |= SE_SACL_PRESENT;
	lpsd->Sacl = sacl;
	if (sacldefaulted)
		lpsd->Control |= SE_SACL_DEFAULTED;
	else
		lpsd->Control &= ~SE_SACL_DEFAULTED;
	return STATUS_SUCCESS;
}

/**************************************************************************
 * RtlGetOwnerSecurityDescriptor		[NTDLL.@]
 */
NTSTATUS WINAPI RtlGetOwnerSecurityDescriptor(
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	PSID *Owner,
	PBOOLEAN OwnerDefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if ( !lpsd  || !Owner || !OwnerDefaulted )
		return STATUS_INVALID_PARAMETER;

        if ( lpsd->Control & SE_OWNER_DEFAULTED )
            *OwnerDefaulted = TRUE;
        else
            *OwnerDefaulted = FALSE;

        if (lpsd->Control & SE_SELF_RELATIVE)
        {
            SECURITY_DESCRIPTOR_RELATIVE *sd = pSecurityDescriptor;
            if (sd->Owner) *Owner = (PSID)SELF_RELATIVE_FIELD( sd, Owner );
            else *Owner = NULL;
        }
        else
            *Owner = lpsd->Owner;

	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlSetOwnerSecurityDescriptor		[NTDLL.@]
 */
NTSTATUS WINAPI RtlSetOwnerSecurityDescriptor(
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	PSID owner,
	BOOLEAN ownerdefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if (lpsd->Revision!=SECURITY_DESCRIPTOR_REVISION)
		return STATUS_UNKNOWN_REVISION;
	if (lpsd->Control & SE_SELF_RELATIVE)
		return STATUS_INVALID_SECURITY_DESCR;

	lpsd->Owner = owner;
	if (ownerdefaulted)
		lpsd->Control |= SE_OWNER_DEFAULTED;
	else
		lpsd->Control &= ~SE_OWNER_DEFAULTED;
	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlSetGroupSecurityDescriptor		[NTDLL.@]
 */
NTSTATUS WINAPI RtlSetGroupSecurityDescriptor (
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	PSID group,
	BOOLEAN groupdefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if (lpsd->Revision!=SECURITY_DESCRIPTOR_REVISION)
		return STATUS_UNKNOWN_REVISION;
	if (lpsd->Control & SE_SELF_RELATIVE)
		return STATUS_INVALID_SECURITY_DESCR;

	lpsd->Group = group;
	if (groupdefaulted)
		lpsd->Control |= SE_GROUP_DEFAULTED;
	else
		lpsd->Control &= ~SE_GROUP_DEFAULTED;
	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlGetGroupSecurityDescriptor		[NTDLL.@]
 */
NTSTATUS WINAPI RtlGetGroupSecurityDescriptor(
	PSECURITY_DESCRIPTOR pSecurityDescriptor,
	PSID *Group,
	PBOOLEAN GroupDefaulted)
{
	SECURITY_DESCRIPTOR* lpsd=pSecurityDescriptor;

	if ( !lpsd || !Group || !GroupDefaulted )
		return STATUS_INVALID_PARAMETER;

        if ( lpsd->Control & SE_GROUP_DEFAULTED )
            *GroupDefaulted = TRUE;
        else
            *GroupDefaulted = FALSE;

        if (lpsd->Control & SE_SELF_RELATIVE)
        {
            SECURITY_DESCRIPTOR_RELATIVE *sd = pSecurityDescriptor;
            if (sd->Group) *Group = (PSID)SELF_RELATIVE_FIELD( sd, Group );
            else *Group = NULL;
        }
        else
            *Group = lpsd->Group;

	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlMakeSelfRelativeSD		[NTDLL.@]
 */
NTSTATUS WINAPI RtlMakeSelfRelativeSD(
	IN PSECURITY_DESCRIPTOR pAbsoluteSecurityDescriptor,
	IN PSECURITY_DESCRIPTOR pSelfRelativeSecurityDescriptor,
	IN OUT LPDWORD lpdwBufferLength)
{
    DWORD offsetRel;
    ULONG length;
    SECURITY_DESCRIPTOR* pAbs = pAbsoluteSecurityDescriptor;
    SECURITY_DESCRIPTOR_RELATIVE *pRel = pSelfRelativeSecurityDescriptor;

    TRACE(" %p %p %p(%ld)\n", pAbs, pRel, lpdwBufferLength,
        lpdwBufferLength ? *lpdwBufferLength: -1);

    if (!lpdwBufferLength || !pAbs)
        return STATUS_INVALID_PARAMETER;

    length = RtlLengthSecurityDescriptor(pAbs);
    if (!(pAbs->Control & SE_SELF_RELATIVE)) length -= (sizeof(*pAbs) - sizeof(*pRel));
    if (*lpdwBufferLength < length)
    {
        *lpdwBufferLength = length;
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (!pRel)
        return STATUS_INVALID_PARAMETER;

    if (pAbs->Control & SE_SELF_RELATIVE)
    {
        memcpy(pRel, pAbs, length);
        return STATUS_SUCCESS;
    }

    pRel->Revision = pAbs->Revision;
    pRel->Sbz1 = pAbs->Sbz1;
    pRel->Control = pAbs->Control | SE_SELF_RELATIVE;

    offsetRel = sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    if (pAbs->Owner)
    {
        pRel->Owner = offsetRel;
        length = RtlLengthSid(pAbs->Owner);
        memcpy((LPBYTE)pRel + offsetRel, pAbs->Owner, length);
        offsetRel += length;
    }
    else
    {
        pRel->Owner = 0;
    }

    if (pAbs->Group)
    {
        pRel->Group = offsetRel;
        length = RtlLengthSid(pAbs->Group);
        memcpy((LPBYTE)pRel + offsetRel, pAbs->Group, length);
        offsetRel += length;
    }
    else
    {
        pRel->Group = 0;
    }

    if (pAbs->Sacl)
    {
        pRel->Sacl = offsetRel;
        length = pAbs->Sacl->AclSize;
        memcpy((LPBYTE)pRel + offsetRel, pAbs->Sacl, length);
        offsetRel += length;
    }
    else
    {
        pRel->Sacl = 0;
    }

    if (pAbs->Dacl)
    {
        pRel->Dacl = offsetRel;
        length = pAbs->Dacl->AclSize;
        memcpy((LPBYTE)pRel + offsetRel, pAbs->Dacl, length);
    }
    else
    {
        pRel->Dacl = 0;
    }

    return STATUS_SUCCESS;
}


/**************************************************************************
 *                 RtlSelfRelativeToAbsoluteSD [NTDLL.@]
 */
NTSTATUS WINAPI RtlSelfRelativeToAbsoluteSD(
        IN PSECURITY_DESCRIPTOR pSelfRelativeSecurityDescriptor,
	OUT PSECURITY_DESCRIPTOR pAbsoluteSecurityDescriptor,
	OUT LPDWORD lpdwAbsoluteSecurityDescriptorSize,
	OUT PACL pDacl,
	OUT LPDWORD lpdwDaclSize,
	OUT PACL pSacl,
	OUT LPDWORD lpdwSaclSize,
	OUT PSID pOwner,
	OUT LPDWORD lpdwOwnerSize,
	OUT PSID pPrimaryGroup,
	OUT LPDWORD lpdwPrimaryGroupSize)
{
    NTSTATUS status = STATUS_SUCCESS;
    SECURITY_DESCRIPTOR* pAbs = pAbsoluteSecurityDescriptor;
    SECURITY_DESCRIPTOR_RELATIVE* pRel = pSelfRelativeSecurityDescriptor;

    if (!pRel ||
        !lpdwAbsoluteSecurityDescriptorSize ||
        !lpdwDaclSize ||
        !lpdwSaclSize ||
        !lpdwOwnerSize ||
        !lpdwPrimaryGroupSize ||
        ~pRel->Control & SE_SELF_RELATIVE)
        return STATUS_INVALID_PARAMETER;

    /* Confirm buffers are sufficiently large */
    if (*lpdwAbsoluteSecurityDescriptorSize < sizeof(SECURITY_DESCRIPTOR))
    {
        *lpdwAbsoluteSecurityDescriptorSize = sizeof(SECURITY_DESCRIPTOR);
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if ((pRel->Control & SE_DACL_PRESENT) && pRel->Dacl &&
        *lpdwDaclSize  < ((PACL)SELF_RELATIVE_FIELD(pRel,Dacl))->AclSize)
    {
        *lpdwDaclSize = ((PACL)SELF_RELATIVE_FIELD(pRel,Dacl))->AclSize;
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if ((pRel->Control & SE_SACL_PRESENT) && pRel->Sacl &&
        *lpdwSaclSize  < ((PACL)SELF_RELATIVE_FIELD(pRel,Sacl))->AclSize)
    {
        *lpdwSaclSize = ((PACL)SELF_RELATIVE_FIELD(pRel,Sacl))->AclSize;
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if (pRel->Owner &&
        *lpdwOwnerSize < RtlLengthSid((PSID)SELF_RELATIVE_FIELD(pRel,Owner)))
    {
        *lpdwOwnerSize = RtlLengthSid((PSID)SELF_RELATIVE_FIELD(pRel,Owner));
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if (pRel->Group &&
        *lpdwPrimaryGroupSize < RtlLengthSid((PSID)SELF_RELATIVE_FIELD(pRel,Group)))
    {
        *lpdwPrimaryGroupSize = RtlLengthSid((PSID)SELF_RELATIVE_FIELD(pRel,Group));
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if (status != STATUS_SUCCESS)
        return status;

    /* Copy structures, and clear the ones we don't set */
    pAbs->Revision = pRel->Revision;
    pAbs->Control = pRel->Control & ~SE_SELF_RELATIVE;
    pAbs->Sacl = NULL;
    pAbs->Dacl = NULL;
    pAbs->Owner = NULL;
    pAbs->Group = NULL;

    if ((pRel->Control & SE_SACL_PRESENT) && pRel->Sacl)
    {
        PACL pAcl = (PACL)SELF_RELATIVE_FIELD( pRel, Sacl );

        memcpy(pSacl, pAcl, pAcl->AclSize);
        pAbs->Sacl = pSacl;
    }

    if ((pRel->Control & SE_DACL_PRESENT) && pRel->Dacl)
    {
        PACL pAcl = (PACL)SELF_RELATIVE_FIELD( pRel, Dacl );
        memcpy(pDacl, pAcl, pAcl->AclSize);
        pAbs->Dacl = pDacl;
    }

    if (pRel->Owner)
    {
        PSID psid = (PSID)SELF_RELATIVE_FIELD( pRel, Owner );
        memcpy(pOwner, psid, RtlLengthSid(psid));
        pAbs->Owner = pOwner;
    }

    if (pRel->Group)
    {
        PSID psid = (PSID)SELF_RELATIVE_FIELD( pRel, Group );
        memcpy(pPrimaryGroup, psid, RtlLengthSid(psid));
        pAbs->Group = pPrimaryGroup;
    }

    return status;
}

/******************************************************************************
 * RtlGetControlSecurityDescriptor (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetControlSecurityDescriptor(
    PSECURITY_DESCRIPTOR pSecurityDescriptor,
    PSECURITY_DESCRIPTOR_CONTROL pControl,
    LPDWORD lpdwRevision)
{
    SECURITY_DESCRIPTOR *lpsd = pSecurityDescriptor;

    TRACE("(%p,%p,%p)\n",pSecurityDescriptor,pControl,lpdwRevision);

    *lpdwRevision = lpsd->Revision;

    if (*lpdwRevision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    *pControl = lpsd->Control;

    return STATUS_SUCCESS;
}

/******************************************************************************
 * RtlSetControlSecurityDescriptor (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetControlSecurityDescriptor(
    PSECURITY_DESCRIPTOR SecurityDescriptor,
    SECURITY_DESCRIPTOR_CONTROL ControlBitsOfInterest,
    SECURITY_DESCRIPTOR_CONTROL ControlBitsToSet)
{
    SECURITY_DESCRIPTOR_CONTROL const immutable
       = SE_OWNER_DEFAULTED  | SE_GROUP_DEFAULTED
       | SE_DACL_PRESENT     | SE_DACL_DEFAULTED
       | SE_SACL_PRESENT     | SE_SACL_DEFAULTED
       | SE_RM_CONTROL_VALID | SE_SELF_RELATIVE
       ;

    SECURITY_DESCRIPTOR *lpsd = SecurityDescriptor;

    TRACE("(%p 0x%04x 0x%04x)\n", SecurityDescriptor,
          ControlBitsOfInterest, ControlBitsToSet);

    if ((ControlBitsOfInterest | ControlBitsToSet) & immutable)
        return STATUS_INVALID_PARAMETER;

    lpsd->Control |=  (ControlBitsOfInterest &  ControlBitsToSet);
    lpsd->Control &= ~(ControlBitsOfInterest & ~ControlBitsToSet);

    return STATUS_SUCCESS;
}


/**************************************************************************
 *                 RtlAbsoluteToSelfRelativeSD [NTDLL.@]
 */
NTSTATUS WINAPI RtlAbsoluteToSelfRelativeSD(
    PSECURITY_DESCRIPTOR AbsoluteSecurityDescriptor,
    PSECURITY_DESCRIPTOR SelfRelativeSecurityDescriptor,
    PULONG BufferLength)
{
    SECURITY_DESCRIPTOR *abs = AbsoluteSecurityDescriptor;

    TRACE("%p %p %p\n", AbsoluteSecurityDescriptor,
          SelfRelativeSecurityDescriptor, BufferLength);

    if (abs->Control & SE_SELF_RELATIVE)
        return STATUS_BAD_DESCRIPTOR_FORMAT;

    return RtlMakeSelfRelativeSD(AbsoluteSecurityDescriptor, 
        SelfRelativeSecurityDescriptor, BufferLength);
}

/******************************************************************************
 *  RtlNewSecurityObject		[NTDLL.@]
 */
NTSTATUS WINAPI RtlNewSecurityObject(PSECURITY_DESCRIPTOR parent, PSECURITY_DESCRIPTOR creator,
    PSECURITY_DESCRIPTOR *descr, BOOLEAN is_container, HANDLE token, PGENERIC_MAPPING mapping)
{
    return RtlNewSecurityObjectEx(parent, creator, descr, NULL, is_container, 0, token, mapping);
}

/******************************************************************************
 *  RtlNewSecurityObjectEx              [NTDLL.@]
 */
NTSTATUS WINAPI RtlNewSecurityObjectEx(PSECURITY_DESCRIPTOR parent, PSECURITY_DESCRIPTOR creator,
    PSECURITY_DESCRIPTOR *descr, GUID *type, BOOLEAN is_container, ULONG flags, HANDLE token, PGENERIC_MAPPING mapping )
{
    SECURITY_DESCRIPTOR_RELATIVE *relative;
    DWORD needed, offset;
    NTSTATUS status;
    BYTE *buffer;

    FIXME("%p, %p, %p, %p, %d, %#lx, %p %p - semi-stub\n", parent, creator, descr, type, is_container, flags, token, mapping);

    needed = sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    needed += sizeof(world_sid);
    needed += sizeof(world_sid);
    needed += world_access_acl_size;
    needed += world_access_acl_size;

    if (!(buffer = RtlAllocateHeap( GetProcessHeap(), 0, needed ))) return STATUS_NO_MEMORY;
    relative = (SECURITY_DESCRIPTOR_RELATIVE *)buffer;
    if ((status = RtlCreateSecurityDescriptor( relative, SECURITY_DESCRIPTOR_REVISION )))
    {
        RtlFreeHeap( GetProcessHeap(), 0, buffer );
        return status;
    }
    relative->Control |= SE_SELF_RELATIVE;
    offset = sizeof(SECURITY_DESCRIPTOR_RELATIVE);

    memcpy( buffer + offset, &world_sid, sizeof(world_sid) );
    relative->Owner = offset;
    offset += sizeof(world_sid);

    memcpy( buffer + offset, &world_sid, sizeof(world_sid) );
    relative->Group = offset;
    offset += sizeof(world_sid);

    get_world_access_acl( (ACL *)(buffer + offset) );
    relative->Dacl = offset;
    offset += world_access_acl_size;

    get_world_access_acl( (ACL *)(buffer + offset) );
    relative->Sacl = offset;

    *descr = relative;
    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlNewSecurityObjectWithMultipleInheritance        [NTDLL.@]
 */
NTSTATUS WINAPI RtlNewSecurityObjectWithMultipleInheritance(PSECURITY_DESCRIPTOR parent, PSECURITY_DESCRIPTOR creator,
    PSECURITY_DESCRIPTOR *descr, GUID **types, ULONG count, BOOLEAN is_container, ULONG flags,
    HANDLE token, PGENERIC_MAPPING mapping )
{
    FIXME("semi-stub\n");
    return RtlNewSecurityObjectEx(parent, creator, descr, NULL, is_container, flags, token, mapping);
}

/******************************************************************************
 *  RtlDeleteSecurityObject		[NTDLL.@]
 */
NTSTATUS WINAPI RtlDeleteSecurityObject( PSECURITY_DESCRIPTOR *descr )
{
    FIXME("%p stub.\n", descr);
    RtlFreeHeap( GetProcessHeap(), 0, *descr );
    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlCreateAndSetSD   [NTDLL.@]
 */
NTSTATUS WINAPI RtlCreateAndSetSD( void *ace_data, ULONG ace_count, PSID owner_sid,
                                   PSID group_sid, PSECURITY_DESCRIPTOR *new_sd )
{
    SECURITY_DESCRIPTOR abs_sd;
    ACL *dacl = NULL;
    ULONG dacl_size = sizeof(ACL);
    ULONG rel_size = 0;
    PSECURITY_DESCRIPTOR rel_sd;
    NTSTATUS status;

    TRACE( "(%p, %lu, %p, %p, %p)\n", ace_data, ace_count, owner_sid, group_sid, new_sd );

    if (!new_sd) return STATUS_INVALID_PARAMETER;
    *new_sd = NULL;

    if ((status = RtlCreateSecurityDescriptor( &abs_sd, SECURITY_DESCRIPTOR_REVISION )))
        return status;

    if (owner_sid && (status = RtlSetOwnerSecurityDescriptor( &abs_sd, owner_sid, FALSE )))
        return status;
    if (group_sid && (status = RtlSetGroupSecurityDescriptor( &abs_sd, group_sid, FALSE )))
        return status;

    if (ace_count)
    {
        typedef struct { UCHAR AceType; UCHAR InheritFlags; UCHAR AceFlags; ACCESS_MASK Mask; PSID *Sid; } ACE_DATA_LOCAL;
        const ACE_DATA_LOCAL *aces = ace_data;
        ULONG i;

        if (!aces) return STATUS_INVALID_PARAMETER;
        for (i = 0; i < ace_count; i++)
        {
            if (!aces[i].Sid || !*aces[i].Sid || !RtlValidSid( *aces[i].Sid ))
                return STATUS_INVALID_SID;
            dacl_size += FIELD_OFFSET( ACCESS_ALLOWED_ACE, SidStart ) + RtlLengthSid( *aces[i].Sid );
        }
        dacl = RtlAllocateHeap( GetProcessHeap(), 0, dacl_size );
        if (!dacl) return STATUS_NO_MEMORY;
        if ((status = RtlCreateAcl( dacl, dacl_size, ACL_REVISION )))
        {
            RtlFreeHeap( GetProcessHeap(), 0, dacl );
            return status;
        }
        for (i = 0; i < ace_count; i++)
        {
            if (aces[i].AceType == ACCESS_DENIED_ACE_TYPE)
                status = RtlAddAccessDeniedAceEx( dacl, ACL_REVISION, aces[i].InheritFlags, aces[i].Mask, *aces[i].Sid );
            else
                status = RtlAddAccessAllowedAceEx( dacl, ACL_REVISION, aces[i].InheritFlags, aces[i].Mask, *aces[i].Sid );
            if (status)
            {
                RtlFreeHeap( GetProcessHeap(), 0, dacl );
                return status;
            }
        }
        if ((status = RtlSetDaclSecurityDescriptor( &abs_sd, TRUE, dacl, FALSE )))
        {
            RtlFreeHeap( GetProcessHeap(), 0, dacl );
            return status;
        }
    }

    status = RtlAbsoluteToSelfRelativeSD( &abs_sd, NULL, &rel_size );
    if (status != STATUS_BUFFER_TOO_SMALL)
    {
        RtlFreeHeap( GetProcessHeap(), 0, dacl );
        return status ? status : STATUS_INTERNAL_ERROR;
    }

    rel_sd = RtlAllocateHeap( GetProcessHeap(), 0, rel_size );
    if (!rel_sd)
    {
        RtlFreeHeap( GetProcessHeap(), 0, dacl );
        return STATUS_NO_MEMORY;
    }

    status = RtlAbsoluteToSelfRelativeSD( &abs_sd, rel_sd, &rel_size );
    RtlFreeHeap( GetProcessHeap(), 0, dacl );
    if (status)
    {
        RtlFreeHeap( GetProcessHeap(), 0, rel_sd );
        return status;
    }

    *new_sd = rel_sd;
    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlCreateUserSecurityObject   [NTDLL.@]
 */
NTSTATUS WINAPI RtlCreateUserSecurityObject( void *ace_data, ULONG ace_count, PSID owner_sid,
                                             PSID group_sid, BOOLEAN is_directory,
                                             PGENERIC_MAPPING generic_mapping,
                                             PSECURITY_DESCRIPTOR *new_sd )
{
    PSECURITY_DESCRIPTOR creator_sd = NULL;
    NTSTATUS status;

    TRACE( "(%p, %lu, %p, %p, %u, %p, %p)\n", ace_data, ace_count, owner_sid, group_sid,
           is_directory, generic_mapping, new_sd );

    status = RtlCreateAndSetSD( ace_data, ace_count, owner_sid, group_sid, &creator_sd );
    if (status) return status;

    status = RtlNewSecurityObject( NULL, creator_sd, new_sd, is_directory, NULL, generic_mapping );
    RtlFreeHeap( GetProcessHeap(), 0, creator_sd );
    return status;
}

/******************************************************************************
 *  RtlNewInstanceSecurityObject   [NTDLL.@]
 */
NTSTATUS WINAPI RtlNewInstanceSecurityObject( BOOLEAN parent_sd_changed, BOOLEAN creator_sd_changed,
                                              PLUID old_client_token_mod_id, PLUID new_client_token_mod_id,
                                              PSECURITY_DESCRIPTOR parent_sd, PSECURITY_DESCRIPTOR creator_sd,
                                              PSECURITY_DESCRIPTOR *new_sd, BOOLEAN is_directory,
                                              HANDLE token, PGENERIC_MAPPING generic_mapping )
{
    TRACE( "(%u, %u, %p, %p, %p, %p, %p, %u, %p, %p)\n", parent_sd_changed, creator_sd_changed,
           old_client_token_mod_id, new_client_token_mod_id, parent_sd, creator_sd, new_sd,
           is_directory, token, generic_mapping );

    return RtlNewSecurityObject( parent_sd, creator_sd, new_sd, is_directory, token, generic_mapping );
}

/******************************************************************************
 *  RtlNewSecurityGrantedAccess   [NTDLL.@]
 */
NTSTATUS WINAPI RtlNewSecurityGrantedAccess( ACCESS_MASK desired_access, PPRIVILEGE_SET privileges,
                                             PULONG length, HANDLE token, PGENERIC_MAPPING generic_mapping,
                                             PACCESS_MASK remaining_desired_access )
{
    ACCESS_MASK access = desired_access;

    TRACE( "(%#lx, %p, %p, %p, %p, %p)\n", desired_access, privileges, length, token,
           generic_mapping, remaining_desired_access );

    if (!privileges || !length || !generic_mapping || !remaining_desired_access)
        return STATUS_INVALID_PARAMETER;

    RtlMapGenericMask( &access, generic_mapping );
    if (*length < sizeof(PRIVILEGE_SET))
    {
        *length = sizeof(PRIVILEGE_SET);
        return STATUS_BUFFER_TOO_SMALL;
    }

    privileges->PrivilegeCount = 0;
    privileges->Control = 0;
    *length = sizeof(PRIVILEGE_SET);
    *remaining_desired_access = access;
    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlQuerySecurityObject   [NTDLL.@]
 */
NTSTATUS WINAPI RtlQuerySecurityObject( PSECURITY_DESCRIPTOR obj_sd, SECURITY_INFORMATION sec_info,
                                        PSECURITY_DESCRIPTOR result_sd, ULONG length,
                                        PULONG length_needed )
{
    SECURITY_DESCRIPTOR abs_sd;
    PSID sid = NULL;
    PACL acl = NULL;
    BOOLEAN defaulted = FALSE, present = FALSE;
    ULONG needed = 0;
    NTSTATUS status;

    TRACE( "(%p, %#lx, %p, %lu, %p)\n", obj_sd, sec_info, result_sd, length, length_needed );

    if (!obj_sd || !length_needed) return STATUS_INVALID_PARAMETER;
    if (!RtlValidSecurityDescriptor( obj_sd )) return STATUS_INVALID_SECURITY_DESCR;

    if ((status = RtlCreateSecurityDescriptor( &abs_sd, SECURITY_DESCRIPTOR_REVISION )))
        return status;

    if (sec_info & OWNER_SECURITY_INFORMATION)
    {
        if ((status = RtlGetOwnerSecurityDescriptor( obj_sd, &sid, &defaulted ))) return status;
        if ((status = RtlSetOwnerSecurityDescriptor( &abs_sd, sid, defaulted ))) return status;
    }
    if (sec_info & GROUP_SECURITY_INFORMATION)
    {
        if ((status = RtlGetGroupSecurityDescriptor( obj_sd, &sid, &defaulted ))) return status;
        if ((status = RtlSetGroupSecurityDescriptor( &abs_sd, sid, defaulted ))) return status;
    }
    if (sec_info & DACL_SECURITY_INFORMATION)
    {
        if ((status = RtlGetDaclSecurityDescriptor( obj_sd, &present, &acl, &defaulted ))) return status;
        if ((status = RtlSetDaclSecurityDescriptor( &abs_sd, present, acl, defaulted ))) return status;
    }
    if (sec_info & (SACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION | 0x000000E0))
    {
        if ((status = RtlGetSaclSecurityDescriptor( obj_sd, &present, &acl, &defaulted ))) return status;
        if ((status = RtlSetSaclSecurityDescriptor( &abs_sd, present, acl, defaulted ))) return status;
    }

    needed = length;
    status = RtlAbsoluteToSelfRelativeSD( &abs_sd, result_sd, &needed );
    *length_needed = needed;
    return status;
}

/******************************************************************************
 *  RtlSetSecurityObject   [NTDLL.@]
 */
NTSTATUS WINAPI RtlSetSecurityObject( SECURITY_INFORMATION sec_info, PSECURITY_DESCRIPTOR mod_sd,
                                      PSECURITY_DESCRIPTOR *obj_sd, PGENERIC_MAPPING generic_mapping,
                                      HANDLE token )
{
    SECURITY_DESCRIPTOR abs_sd;
    PSID sid = NULL;
    PACL acl = NULL;
    BOOLEAN defaulted = FALSE, present = FALSE;
    ULONG rel_size = 0;
    PSECURITY_DESCRIPTOR new_sd;
    NTSTATUS status;

    TRACE( "(%#lx, %p, %p, %p, %p)\n", sec_info, mod_sd, obj_sd, generic_mapping, token );

    if (!mod_sd || !obj_sd || !*obj_sd) return STATUS_INVALID_PARAMETER;
    if (!RtlValidSecurityDescriptor( mod_sd ) || !RtlValidSecurityDescriptor( *obj_sd ))
        return STATUS_INVALID_SECURITY_DESCR;

    if ((status = RtlCreateSecurityDescriptor( &abs_sd, SECURITY_DESCRIPTOR_REVISION )))
        return status;

    if ((status = RtlGetOwnerSecurityDescriptor( (sec_info & OWNER_SECURITY_INFORMATION) ? mod_sd : *obj_sd,
                                                 &sid, &defaulted ))) return status;
    if ((status = RtlSetOwnerSecurityDescriptor( &abs_sd, sid, defaulted ))) return status;

    if ((status = RtlGetGroupSecurityDescriptor( (sec_info & GROUP_SECURITY_INFORMATION) ? mod_sd : *obj_sd,
                                                 &sid, &defaulted ))) return status;
    if ((status = RtlSetGroupSecurityDescriptor( &abs_sd, sid, defaulted ))) return status;

    if ((status = RtlGetDaclSecurityDescriptor( (sec_info & DACL_SECURITY_INFORMATION) ? mod_sd : *obj_sd,
                                                &present, &acl, &defaulted ))) return status;
    if ((status = RtlSetDaclSecurityDescriptor( &abs_sd, present, acl, defaulted ))) return status;

    if ((status = RtlGetSaclSecurityDescriptor( (sec_info & SACL_SECURITY_INFORMATION) ? mod_sd : *obj_sd,
                                                &present, &acl, &defaulted ))) return status;
    if ((status = RtlSetSaclSecurityDescriptor( &abs_sd, present, acl, defaulted ))) return status;

    status = RtlAbsoluteToSelfRelativeSD( &abs_sd, NULL, &rel_size );
    if (status != STATUS_BUFFER_TOO_SMALL)
        return status ? status : STATUS_INTERNAL_ERROR;

    new_sd = RtlAllocateHeap( GetProcessHeap(), 0, rel_size );
    if (!new_sd) return STATUS_NO_MEMORY;

    status = RtlAbsoluteToSelfRelativeSD( &abs_sd, new_sd, &rel_size );
    if (status)
    {
        RtlFreeHeap( GetProcessHeap(), 0, new_sd );
        return status;
    }

    RtlFreeHeap( GetProcessHeap(), 0, *obj_sd );
    *obj_sd = new_sd;
    return STATUS_SUCCESS;
}

/*
 *	access control list's
 */

/**************************************************************************
 *                 RtlCreateAcl				[NTDLL.@]
 *
 * NOTES
 *    This should return NTSTATUS
 */
NTSTATUS WINAPI RtlCreateAcl(PACL acl,DWORD size,DWORD rev)
{
	TRACE("%p 0x%08lx 0x%08lx\n", acl, size, rev);

	if (rev < MIN_ACL_REVISION || rev > MAX_ACL_REVISION)
		return STATUS_INVALID_PARAMETER;
	if (size<sizeof(ACL))
		return STATUS_BUFFER_TOO_SMALL;
	if (size>0xFFFF)
		return STATUS_INVALID_PARAMETER;

	memset(acl,'\0',sizeof(ACL));
	acl->AclRevision	= rev;
	acl->AclSize		= size;
	acl->AceCount		= 0;
	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlFirstFreeAce			[NTDLL.@]
 * looks for the AceCount+1 ACE, and if it is still within the alloced
 * ACL, return a pointer to it
 */
BOOLEAN WINAPI RtlFirstFreeAce(
	PACL acl,
	PACE_HEADER *x)
{
	PACE_HEADER	ace;
	int		i;

	*x = 0;
	ace = (PACE_HEADER)(acl+1);
	for (i=0;i<acl->AceCount;i++) {
		if ((BYTE *)ace >= (BYTE *)acl + acl->AclSize)
			return FALSE;
		ace = (PACE_HEADER)(((BYTE*)ace)+ace->AceSize);
	}
	if ((BYTE *)ace <= (BYTE *)acl + acl->AclSize)
		*x = ace;
	return TRUE;
}

/**************************************************************************
 *                 RtlAddAce				[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAce(
	PACL acl,
	DWORD rev,
	DWORD xnrofaces,
	PACE_HEADER acestart,
	DWORD acelen)
{
	PACE_HEADER	ace,targetace;
	int		nrofaces;

	if (!RtlValidAcl(acl))
		return STATUS_INVALID_PARAMETER;
	if (!RtlFirstFreeAce(acl,&targetace))
		return STATUS_INVALID_PARAMETER;
	if (!targetace)
		return STATUS_ALLOTTED_SPACE_EXCEEDED;
	nrofaces=0;ace=acestart;
	while (((BYTE *)ace - (BYTE *)acestart) < acelen) {
		nrofaces++;
		ace = (PACE_HEADER)(((BYTE*)ace)+ace->AceSize);
	}
	if ((BYTE *)targetace + acelen > (BYTE *)acl + acl->AclSize) /* too much aces */
		return STATUS_INVALID_PARAMETER;
	memcpy(targetace,acestart,acelen);
	acl->AceCount+=nrofaces;
	if (rev > acl->AclRevision)
		acl->AclRevision = rev;
	return STATUS_SUCCESS;
}

/**************************************************************************
 *                 RtlDeleteAce				[NTDLL.@]
 */
NTSTATUS  WINAPI RtlDeleteAce(PACL pAcl, DWORD dwAceIndex)
{
	NTSTATUS status;
	PACE_HEADER pAce;

	status = RtlGetAce(pAcl,dwAceIndex,(LPVOID*)&pAce);

	if (STATUS_SUCCESS == status)
	{
		PACE_HEADER pcAce;
		DWORD len = 0;

		/* skip over the ACE we are deleting */
		pcAce = (PACE_HEADER)(((BYTE*)pAce)+pAce->AceSize);
		dwAceIndex++;

		/* calculate the length of the rest */
		for (; dwAceIndex < pAcl->AceCount; dwAceIndex++)
		{
			len += pcAce->AceSize;
			pcAce = (PACE_HEADER)(((BYTE*)pcAce) + pcAce->AceSize);
		}

		/* slide them all backwards */
		memmove(pAce, ((BYTE*)pAce)+pAce->AceSize, len);
		pAcl->AceCount--;
	}

	TRACE("pAcl=%p dwAceIndex=%ld status=0x%08lx\n", pAcl, dwAceIndex, status);

	return status;
}

/******************************************************************************
 *  RtlAddAccessAllowedAce		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessAllowedAce(
	IN OUT PACL pAcl,
	IN DWORD dwAceRevision,
	IN DWORD AccessMask,
	IN PSID pSid)
{
	return RtlAddAccessAllowedAceEx( pAcl, dwAceRevision, 0, AccessMask, pSid);
}
 
/******************************************************************************
 *  RtlAddAccessAllowedAceEx		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessAllowedAceEx(
	IN OUT PACL pAcl,
	IN DWORD dwAceRevision,
	IN DWORD AceFlags,
	IN DWORD AccessMask,
	IN PSID pSid)
{
   TRACE("(%p,0x%08lx,0x%08lx,%p)\n", pAcl, dwAceRevision, AccessMask, pSid);

    return add_access_ace(pAcl, dwAceRevision, AceFlags,
                          AccessMask, pSid, ACCESS_ALLOWED_ACE_TYPE);
}

/******************************************************************************
 *  RtlAddAccessAllowedObjectAce		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessAllowedObjectAce(
    IN OUT PACL pAcl,
    IN DWORD dwAceRevision,
    IN DWORD dwAceFlags,
    IN DWORD dwAccessMask,
    IN GUID* pObjectTypeGuid,
    IN GUID* pInheritedObjectTypeGuid,
    IN PSID pSid)
{
    FIXME("%p %lx %lx %lx %p %p %p - stub\n", pAcl, dwAceRevision, dwAceFlags, dwAccessMask,
          pObjectTypeGuid, pInheritedObjectTypeGuid, pSid);
    return STATUS_NOT_IMPLEMENTED;
}

/******************************************************************************
 *  RtlAddAccessDeniedAce		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessDeniedAce(
	IN OUT PACL pAcl,
	IN DWORD dwAceRevision,
	IN DWORD AccessMask,
	IN PSID pSid)
{
	return RtlAddAccessDeniedAceEx( pAcl, dwAceRevision, 0, AccessMask, pSid);
}

/******************************************************************************
 *  RtlAddAccessDeniedAceEx		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessDeniedAceEx(
	IN OUT PACL pAcl,
	IN DWORD dwAceRevision,
	IN DWORD AceFlags,
	IN DWORD AccessMask,
	IN PSID pSid)
{
   TRACE("(%p,0x%08lx,0x%08lx,%p)\n", pAcl, dwAceRevision, AccessMask, pSid);

    return add_access_ace(pAcl, dwAceRevision, AceFlags,
                          AccessMask, pSid, ACCESS_DENIED_ACE_TYPE);
}

/******************************************************************************
 *  RtlAddAccessDeniedObjectAce [NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAccessDeniedObjectAce(
    IN OUT PACL pAcl,
    IN DWORD dwAceRevision,
    IN DWORD dwAceFlags,
    IN DWORD dwAccessMask,
    IN GUID* pObjectTypeGuid,
    IN GUID* pInheritedObjectTypeGuid,
    IN PSID pSid)
{
    FIXME("%p %lx %lx %lx %p %p %p - stub\n", pAcl, dwAceRevision, dwAceFlags, dwAccessMask,
          pObjectTypeGuid, pInheritedObjectTypeGuid, pSid);
    return STATUS_NOT_IMPLEMENTED;
}

/************************************************************************** 
 *  RtlAddAuditAccessAce     [NTDLL.@] 
 */ 
NTSTATUS WINAPI RtlAddAuditAccessAceEx(
    IN OUT PACL pAcl, 
    IN DWORD dwAceRevision, 
    IN DWORD dwAceFlags,
    IN DWORD dwAccessMask, 
    IN PSID pSid, 
    IN BOOL bAuditSuccess, 
    IN BOOL bAuditFailure) 
{ 
    TRACE("(%p,%ld,0x%08lx,0x%08lx,%p,%u,%u)\n",pAcl,dwAceRevision,dwAceFlags,dwAccessMask,
          pSid,bAuditSuccess,bAuditFailure);

    if (bAuditSuccess)
        dwAceFlags |= SUCCESSFUL_ACCESS_ACE_FLAG;

    if (bAuditFailure)
        dwAceFlags |= FAILED_ACCESS_ACE_FLAG;

    return add_access_ace(pAcl, dwAceRevision, dwAceFlags,
                          dwAccessMask, pSid, SYSTEM_AUDIT_ACE_TYPE);
} 

/**************************************************************************
 *  RtlAddAuditAccessAce     [NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAuditAccessAce(
    IN OUT PACL pAcl,
    IN DWORD dwAceRevision,
    IN DWORD dwAccessMask,
    IN PSID pSid,
    IN BOOL bAuditSuccess,
    IN BOOL bAuditFailure)
{
    return RtlAddAuditAccessAceEx(pAcl, dwAceRevision, 0, dwAccessMask, pSid, bAuditSuccess, bAuditFailure);
}

/******************************************************************************
 *  RtlAddAuditAccessObjectAce [NTDLL.@]
 */
NTSTATUS WINAPI RtlAddAuditAccessObjectAce(
    IN OUT PACL pAcl,
    IN DWORD dwAceRevision,
    IN DWORD dwAceFlags,
    IN DWORD dwAccessMask,
    IN GUID* pObjectTypeGuid,
    IN GUID* pInheritedObjectTypeGuid,
    IN PSID pSid,
    IN BOOL bAuditSuccess,
    IN BOOL bAuditFailure)
{
    FIXME("%p %lx %lx %lx %p %p %p %d %d - stub\n", pAcl, dwAceRevision, dwAceFlags, dwAccessMask,
          pObjectTypeGuid, pInheritedObjectTypeGuid, pSid, bAuditSuccess, bAuditFailure);
    return STATUS_NOT_IMPLEMENTED;
}

/**************************************************************************
 *  RtlAddMandatoryAce     [NTDLL.@]
 */
NTSTATUS WINAPI RtlAddMandatoryAce(
    IN OUT PACL pAcl,
    IN DWORD dwAceRevision,
    IN DWORD dwAceFlags,
    IN DWORD dwMandatoryFlags,
    IN DWORD dwAceType,
    IN PSID pSid)
{
    TRACE("(%p, %lu, 0x%08lx, 0x%08lx, %lu, %p)\n",
          pAcl, dwAceRevision, dwAceFlags, dwMandatoryFlags, dwAceType, pSid);

    if (dwAceType != SYSTEM_MANDATORY_LABEL_ACE_TYPE)
        return STATUS_INVALID_PARAMETER;
    if (dwMandatoryFlags & ~SYSTEM_MANDATORY_LABEL_VALID_MASK)
        return STATUS_INVALID_PARAMETER;

    return add_access_ace(pAcl, dwAceRevision, dwAceFlags, dwMandatoryFlags, pSid, dwAceType);
}

/**************************************************************************
 *  RtlAddProcessTrustLabelAce		[NTDLL.@]
 */
NTSTATUS WINAPI RtlAddProcessTrustLabelAce( ACL *acl, DWORD revision, DWORD flags,
                                            PSID sid, DWORD type, DWORD mask )
{
    TRACE( "%p %lx %lx %p %lx %lx\n", acl, revision, flags, sid, type, mask );

    if (type != SYSTEM_PROCESS_TRUST_LABEL_ACE_TYPE) return STATUS_INVALID_PARAMETER;
    if (mask & ~SYSTEM_PROCESS_TRUST_LABEL_VALID_MASK) return STATUS_INVALID_PARAMETER;

    return add_access_ace( acl, revision, flags, mask, sid, type );
}

/******************************************************************************
 *  RtlValidAcl		[NTDLL.@]
 */
BOOLEAN WINAPI RtlValidAcl(PACL pAcl)
{
        BOOLEAN ret;
	TRACE("(%p)\n", pAcl);

	__TRY
	{
		PACE_HEADER	ace;
		int		i;

                if (pAcl->AclRevision < MIN_ACL_REVISION ||
                    pAcl->AclRevision > MAX_ACL_REVISION)
                    ret = FALSE;
                else
                {
                    ace = (PACE_HEADER)(pAcl+1);
                    ret = TRUE;
                    for (i=0;i<=pAcl->AceCount;i++)
                    {
                        if ((char *)ace > (char *)pAcl + pAcl->AclSize)
                        {
                            ret = FALSE;
                            break;
                        }
                        if (i != pAcl->AceCount)
                            ace = (PACE_HEADER)(((BYTE*)ace)+ace->AceSize);
                    }
                }
	}
	__EXCEPT_PAGE_FAULT
	{
		WARN("(%p): invalid pointer!\n", pAcl);
		return FALSE;
	}
	__ENDTRY
        return ret;
}

/******************************************************************************
 *  RtlGetAce		[NTDLL.@]
 */
NTSTATUS WINAPI RtlGetAce(PACL pAcl,DWORD dwAceIndex,LPVOID *pAce )
{
	PACE_HEADER ace;

	TRACE("(%p,%ld,%p)\n",pAcl,dwAceIndex,pAce);

	if (dwAceIndex >= pAcl->AceCount)
		return STATUS_INVALID_PARAMETER;

	ace = (PACE_HEADER)(pAcl + 1);
	for (;dwAceIndex;dwAceIndex--)
		ace = (PACE_HEADER)(((BYTE*)ace)+ace->AceSize);

	*pAce = ace;

	return STATUS_SUCCESS;
}

/*************************************************************************
 * RtlAreAllAccessesGranted   [NTDLL.@]
 */
BOOLEAN WINAPI RtlAreAllAccessesGranted( ACCESS_MASK granted, ACCESS_MASK desired )
{
    return (granted & desired) == desired;
}

/*************************************************************************
 * RtlAreAnyAccessesGranted   [NTDLL.@]
 */
BOOLEAN WINAPI RtlAreAnyAccessesGranted( ACCESS_MASK granted, ACCESS_MASK desired )
{
    return (granted & desired) != 0;
}

/*************************************************************************
 * RtlMapGenericMask   [NTDLL.@]
 */
void WINAPI RtlMapGenericMask( ACCESS_MASK *mask, const GENERIC_MAPPING *mapping )
{
    if (*mask & GENERIC_READ) *mask |= mapping->GenericRead;
    if (*mask & GENERIC_WRITE) *mask |= mapping->GenericWrite;
    if (*mask & GENERIC_EXECUTE) *mask |= mapping->GenericExecute;
    if (*mask & GENERIC_ALL) *mask |= mapping->GenericAll;
    *mask &= ~(GENERIC_READ | GENERIC_WRITE | GENERIC_EXECUTE | GENERIC_ALL);
}

/*************************************************************************
 * RtlCopyLuid   [NTDLL.@]
 */
void WINAPI RtlCopyLuid( LUID *dest, const LUID *src )
{
    *dest = *src;
}

/*************************************************************************
 * RtlEqualLuid   [NTDLL.@]
 */
BOOLEAN WINAPI RtlEqualLuid( const LUID *luid1, const LUID *luid2 )
{
  return (luid1->LowPart == luid2->LowPart && luid1->HighPart == luid2->HighPart);
}

/*************************************************************************
 * RtlCopyLuidAndAttributesArray   [NTDLL.@]
 */
void WINAPI RtlCopyLuidAndAttributesArray( ULONG count, const LUID_AND_ATTRIBUTES *src, PLUID_AND_ATTRIBUTES dest )
{
    ULONG i;

    for (i = 0; i < count; i++) dest[i] = src[i];
}

/*
 *	misc
 */

/******************************************************************************
 *  RtlAdjustPrivilege		[NTDLL.@]
 *
 * Enables or disables a privilege from the calling thread or process.
 *
 * PARAMS
 *  Privilege     [I] Privilege index to change.
 *  Enable        [I] If TRUE, then enable the privilege otherwise disable.
 *  CurrentThread [I] If TRUE, then enable in calling thread, otherwise process.
 *  Enabled       [O] Whether privilege was previously enabled or disabled.
 *
 * RETURNS
 *  Success: STATUS_SUCCESS.
 *  Failure: NTSTATUS code.
 *
 * SEE ALSO
 *  NtAdjustPrivilegesToken, NtOpenThreadToken, NtOpenProcessToken.
 *
 */
NTSTATUS WINAPI
RtlAdjustPrivilege(ULONG Privilege,
                   BOOLEAN Enable,
                   BOOLEAN CurrentThread,
                   PBOOLEAN Enabled)
{
    TOKEN_PRIVILEGES NewState;
    TOKEN_PRIVILEGES OldState;
    ULONG ReturnLength;
    HANDLE TokenHandle;
    NTSTATUS Status;

    TRACE("(%ld, %s, %s, %p)\n", Privilege, Enable ? "TRUE" : "FALSE",
        CurrentThread ? "TRUE" : "FALSE", Enabled);

    if (CurrentThread)
    {
        Status = NtOpenThreadToken(GetCurrentThread(),
                                   TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                                   FALSE,
                                   &TokenHandle);
    }
    else
    {
        Status = NtOpenProcessToken(GetCurrentProcess(),
                                    TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                                    &TokenHandle);
    }

    if (Status)
    {
        WARN("Retrieving token handle failed (Status %lx)\n", Status);
        return Status;
    }

    OldState.PrivilegeCount = 1;

    NewState.PrivilegeCount = 1;
    NewState.Privileges[0].Luid.LowPart = Privilege;
    NewState.Privileges[0].Luid.HighPart = 0;
    NewState.Privileges[0].Attributes = (Enable) ? SE_PRIVILEGE_ENABLED : 0;

    Status = NtAdjustPrivilegesToken(TokenHandle,
                                     FALSE,
                                     &NewState,
                                     sizeof(TOKEN_PRIVILEGES),
                                     &OldState,
                                     &ReturnLength);
    NtClose (TokenHandle);
    if (Status == STATUS_NOT_ALL_ASSIGNED)
    {
        TRACE("Failed to assign all privileges\n");
        return STATUS_PRIVILEGE_NOT_HELD;
    }
    if (Status)
    {
        WARN("NtAdjustPrivilegesToken() failed (Status %lx)\n", Status);
        return Status;
    }

    if (OldState.PrivilegeCount == 0)
        *Enabled = Enable;
    else
        *Enabled = (OldState.Privileges[0].Attributes & SE_PRIVILEGE_ENABLED);

    return STATUS_SUCCESS;
}

/******************************************************************************
 *  RtlImpersonateSelf		[NTDLL.@]
 *
 * Makes an impersonation token that represents the process user and assigns
 * to the current thread.
 *
 * PARAMS
 *  ImpersonationLevel [I] Level at which to impersonate.
 *
 * RETURNS
 *  Success: STATUS_SUCCESS.
 *  Failure: NTSTATUS code.
 */
NTSTATUS WINAPI
RtlImpersonateSelf(SECURITY_IMPERSONATION_LEVEL ImpersonationLevel)
{
    SECURITY_QUALITY_OF_SERVICE qos;
    NTSTATUS Status;
    OBJECT_ATTRIBUTES attr;
    HANDLE ProcessToken;
    HANDLE ImpersonationToken;

    TRACE("(%08x)\n", ImpersonationLevel);

    Status = NtOpenProcessToken( NtCurrentProcess(), TOKEN_DUPLICATE,
                                 &ProcessToken);
    if (Status != STATUS_SUCCESS)
        return Status;

    qos.Length = sizeof(qos);
    qos.ImpersonationLevel = ImpersonationLevel;
    qos.ContextTrackingMode = SECURITY_STATIC_TRACKING;
    qos.EffectiveOnly = FALSE;
    InitializeObjectAttributes( &attr, NULL, 0, NULL, NULL );
    attr.SecurityQualityOfService = &qos;

    Status = NtDuplicateToken( ProcessToken, TOKEN_IMPERSONATE, &attr, FALSE,
                               TokenImpersonation, &ImpersonationToken );
    if (Status != STATUS_SUCCESS)
    {
        NtClose( ProcessToken );
        return Status;
    }

    Status = NtSetInformationThread( GetCurrentThread(),
                                     ThreadImpersonationToken,
                                     &ImpersonationToken,
                                     sizeof(ImpersonationToken) );

    NtClose( ImpersonationToken );
    NtClose( ProcessToken );

    return Status;
}


/******************************************************************************
 * RtlConvertSidToUnicodeString (NTDLL.@)
 *
 * The returned SID is used to access the USER registry hive usually
 *
 * the native function returns something like
 * "S-1-5-21-0000000000-000000000-0000000000-500";
 */
NTSTATUS WINAPI RtlConvertSidToUnicodeString(
       PUNICODE_STRING String,
       PSID pSid,
       BOOLEAN AllocateString)
{
    WCHAR buffer[2 + 10 + 10 + 10 * SID_MAX_SUB_AUTHORITIES];
    WCHAR *p = buffer;
    const SID *sid = pSid;
    DWORD i, len;

    *p++ = 'S';
    p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u", sid->Revision );
    p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u",
                   MAKELONG( MAKEWORD( sid->IdentifierAuthority.Value[5],
                                       sid->IdentifierAuthority.Value[4] ),
                             MAKEWORD( sid->IdentifierAuthority.Value[3],
                                       sid->IdentifierAuthority.Value[2] )));
    for (i = 0; i < sid->SubAuthorityCount; i++)
        p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u", sid->SubAuthority[i] );

    len = (p + 1 - buffer) * sizeof(WCHAR);

    String->Length = len - sizeof(WCHAR);
    if (AllocateString)
    {
        String->MaximumLength = len;
        if (!(String->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, len )))
            return STATUS_NO_MEMORY;
    }
    else if (len > String->MaximumLength) return STATUS_BUFFER_OVERFLOW;

    memcpy( String->Buffer, buffer, len );
    return STATUS_SUCCESS;
}

/******************************************************************************
 * RtlQueryInformationAcl (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryInformationAcl(
    PACL pAcl,
    LPVOID pAclInformation,
    DWORD nAclInformationLength,
    ACL_INFORMATION_CLASS dwAclInformationClass)
{
    NTSTATUS status = STATUS_SUCCESS;

    TRACE("pAcl=%p pAclInfo=%p len=%ld, class=%d\n",
        pAcl, pAclInformation, nAclInformationLength, dwAclInformationClass);

    switch (dwAclInformationClass)
    {
        case AclRevisionInformation:
        {
            PACL_REVISION_INFORMATION paclrev = pAclInformation;

            if (nAclInformationLength < sizeof(ACL_REVISION_INFORMATION))
                status = STATUS_INVALID_PARAMETER;
            else
                paclrev->AclRevision = pAcl->AclRevision;

            break;
        }

        case AclSizeInformation:
        {
            PACL_SIZE_INFORMATION paclsize = pAclInformation;

            if (nAclInformationLength < sizeof(ACL_SIZE_INFORMATION))
                status = STATUS_INVALID_PARAMETER;
            else
            {
                paclsize->AceCount = pAcl->AceCount;
                paclsize->AclBytesInUse = acl_bytesInUse(pAcl);
		if (pAcl->AclSize < paclsize->AclBytesInUse)
                {
                    WARN("Acl uses %d bytes, but only has %ld allocated!  Returning smaller of the two values.\n", pAcl->AclSize, paclsize->AclBytesInUse);
                    paclsize->AclBytesFree = 0;
                    paclsize->AclBytesInUse = pAcl->AclSize;
                }
                else
                    paclsize->AclBytesFree = pAcl->AclSize - paclsize->AclBytesInUse;
            }

            break;
        }

        default:
            WARN("Unknown AclInformationClass value: %d\n", dwAclInformationClass);
            status = STATUS_INVALID_PARAMETER;
    }

    return status;
}

NTSTATUS WINAPI RtlConvertToAutoInheritSecurityObject(
        PSECURITY_DESCRIPTOR pdesc,
        PSECURITY_DESCRIPTOR cdesc,
        PSECURITY_DESCRIPTOR* ndesc,
        GUID* objtype,
        BOOL isdir,
        PGENERIC_MAPPING genmap )
{
    FIXME("%p %p %p %p %d %p - stub\n", pdesc, cdesc, ndesc, objtype, isdir, genmap);

    return STATUS_NOT_IMPLEMENTED;
}

/******************************************************************************
 * RtlDefaultNpAcl (NTDLL.@)
 */
NTSTATUS WINAPI RtlDefaultNpAcl(PACL *pAcl)
{
    FIXME("%p - stub\n", pAcl);

    *pAcl = NULL;
    return STATUS_SUCCESS;
}

/******************************************************************************
 * RtlCreateServiceSid [NTDLL.@]
 */
NTSTATUS WINAPI RtlCreateServiceSid( PUNICODE_STRING name, PSID pSid, LPDWORD len )
{
    static const SID_IDENTIFIER_AUTHORITY nt_authority = { SECURITY_NT_AUTHORITY };
    DWORD sid_length;
    NTSTATUS status;
    UNICODE_STRING name_upper;
    SID *sid = (SID *)pSid;
    ULONG count = 1 + SYMCRYPT_SHA1_RESULT_SIZE / sizeof(sid->SubAuthority[0]);

    if (name == NULL || len == NULL) return STATUS_INVALID_PARAMETER;

    sid_length = RtlLengthRequiredSid( count );
    if (*len < sid_length)
    {
        *len = sid_length;
        return STATUS_BUFFER_TOO_SMALL;
    }

    sid->Revision = SID_REVISION;
    sid->IdentifierAuthority = nt_authority;
    sid->SubAuthorityCount = count;
    sid->SubAuthority[0] = SECURITY_SERVICE_ID_BASE_RID;
    *len = sid_length;

    if ((status = RtlUpcaseUnicodeString( &name_upper, name, TRUE ))) return status;

    SymCryptSha1( (BYTE *)name_upper.Buffer, name_upper.Length, (BYTE *)(sid->SubAuthority + 1) );
    RtlFreeUnicodeString( &name_upper );
    return STATUS_SUCCESS;
}

/******************************************************************************
 * RtlDeriveCapabilitySidsFromName (NTDLL.@)
 */
NTSTATUS WINAPI RtlDeriveCapabilitySidsFromName( UNICODE_STRING *cap_name, PSID cap_group_sid, PSID cap_sid )
{
    static const SID_IDENTIFIER_AUTHORITY app_authority = { SECURITY_APP_PACKAGE_AUTHORITY };
    static const SID_IDENTIFIER_AUTHORITY nt_authority = { SECURITY_NT_AUTHORITY };
    UNICODE_STRING cap_upcase;
    NTSTATUS status;
    ULONG hash[8];
    SID *sid;

    TRACE( "cap_name %s, cap_group_sid %p, cap_sid %p.\n", debugstr_us(cap_name), cap_group_sid, cap_sid );

    if ((status = RtlUpcaseUnicodeString( &cap_upcase, cap_name, TRUE ))) return status;
    SymCryptSha256( (BYTE *)cap_upcase.Buffer, cap_upcase.Length, (BYTE *)hash );
    RtlFreeUnicodeString( &cap_upcase );

    sid = cap_sid;
    sid->Revision = SID_REVISION;
    sid->IdentifierAuthority = app_authority;
    sid->SubAuthorityCount = 2 + ARRAY_SIZE(hash);
    sid->SubAuthority[0] = SECURITY_BATCH_RID;
    sid->SubAuthority[1] = SECURITY_CAPABILITY_APP_RID;
    memcpy( sid->SubAuthority + 2, hash, sizeof(hash) );

    sid = cap_group_sid;
    sid->Revision = SID_REVISION;
    sid->IdentifierAuthority = nt_authority;
    sid->SubAuthorityCount = 1 + ARRAY_SIZE(hash);
    sid->SubAuthority[0] = SECURITY_BUILTIN_DOMAIN_RID;
    memcpy( sid->SubAuthority + 1, hash, sizeof(hash) );

    return STATUS_SUCCESS;
}


/***********************************************************************
 *           RtlCopySidAndAttributesArray (NTDLL.@)
 */
NTSTATUS WINAPI RtlCopySidAndAttributesArray( ULONG count, const SID_AND_ATTRIBUTES *src, ULONG sid_area_size,
                                              SID_AND_ATTRIBUTES *dst, void *sid_area, void **remaining_area,
                                              ULONG *remaining_size )
{
    BYTE *ptr = sid_area;
    ULONG rem = sid_area_size;
    ULONG i;

    if (count && (!src || !dst)) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < count; i++)
    {
        ULONG sid_len = src[i].Sid ? RtlLengthSid( src[i].Sid ) : 0;
        ULONG aligned = (sid_len + sizeof(ULONG) - 1) & ~(sizeof(ULONG) - 1);
        if (aligned > rem) return STATUS_BUFFER_TOO_SMALL;
        if (sid_len)
        {
            memcpy( ptr, src[i].Sid, sid_len );
            dst[i].Sid = ptr;
            ptr += aligned;
            rem -= aligned;
        }
        else dst[i].Sid = NULL;
        dst[i].Attributes = src[i].Attributes;
    }
    if (remaining_area) *remaining_area = ptr;
    if (remaining_size) *remaining_size = rem;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           RtlSetInformationAcl (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetInformationAcl( ACL *acl, void *info, ULONG info_len, ACL_INFORMATION_CLASS info_class )
{
    if (!acl || !info) return STATUS_INVALID_PARAMETER;
    if (acl->AclRevision < MIN_ACL_REVISION || acl->AclRevision > MAX_ACL_REVISION)
        return STATUS_INVALID_PARAMETER;

    switch (info_class)
    {
    case AclRevisionInformation:
    {
        const ACL_REVISION_INFORMATION *rev = info;
        if (info_len < sizeof(*rev)) return STATUS_BUFFER_TOO_SMALL;
        if (rev->AclRevision < acl->AclRevision || rev->AclRevision > MAX_ACL_REVISION)
            return STATUS_INVALID_PARAMETER;
        acl->AclRevision = (BYTE)rev->AclRevision;
        return STATUS_SUCCESS;
    }
    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}


/***********************************************************************
 *           RtlGetSecurityDescriptorRMControl (NTDLL.@)
 */
BOOLEAN WINAPI RtlGetSecurityDescriptorRMControl( PSECURITY_DESCRIPTOR sd, UCHAR *rm_control )
{
    const SECURITY_DESCRIPTOR *desc = sd;

    if (!desc || !(desc->Control & SE_RM_CONTROL_VALID)) return FALSE;
    if (rm_control) *rm_control = desc->Sbz1;
    return TRUE;
}


/***********************************************************************
 *           RtlCheckTokenMembershipEx (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckTokenMembershipEx( HANDLE token, PSID sid, ULONG flags, BOOLEAN *is_member )
{
    TOKEN_GROUPS *groups = NULL;
    HANDLE eff_token = token;
    BOOLEAN close_token = FALSE;
    ULONG size = 0, i;
    NTSTATUS status;

    if (!is_member || !sid || !RtlValidSid( sid )) return STATUS_INVALID_PARAMETER;
    *is_member = FALSE;

    if (!eff_token)
    {
        status = NtOpenThreadToken( GetCurrentThread(), TOKEN_QUERY, TRUE, &eff_token );
        if (status == STATUS_NO_TOKEN)
            status = NtOpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &eff_token );
        if (status) return status;
        close_token = TRUE;
    }

    status = NtQueryInformationToken( eff_token, TokenGroups, NULL, 0, &size );
    if (status == STATUS_BUFFER_TOO_SMALL && size)
    {
        if (!(groups = RtlAllocateHeap( GetProcessHeap(), 0, size )))
        {
            if (close_token) NtClose( eff_token );
            return STATUS_NO_MEMORY;
        }
        status = NtQueryInformationToken( eff_token, TokenGroups, groups, size, &size );
        if (!status)
        {
            for (i = 0; i < groups->GroupCount; i++)
            {
                if ((groups->Groups[i].Attributes & SE_GROUP_ENABLED) &&
                    !(groups->Groups[i].Attributes & SE_GROUP_USE_FOR_DENY_ONLY) &&
                    RtlEqualSid( groups->Groups[i].Sid, sid ))
                {
                    *is_member = TRUE;
                    break;
                }
            }
        }
        RtlFreeHeap( GetProcessHeap(), 0, groups );
    }

    if (close_token) NtClose( eff_token );
    return status;
}


/***********************************************************************
 *           RtlCheckTokenMembership (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckTokenMembership( HANDLE token, PSID sid, BOOLEAN *is_member )
{
    return RtlCheckTokenMembershipEx( token, sid, 0, is_member );
}


/***********************************************************************
 *           RtlCheckTokenCapability (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckTokenCapability( HANDLE token, PSID capability_sid, BOOLEAN *has_capability )
{
    return RtlCheckTokenMembershipEx( token, capability_sid, 0, has_capability );
}


/***********************************************************************
 *           RtlGetAppContainerSidType (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetAppContainerSidType( PSID sid, ULONG *sid_type )
{
    const SID *s = sid;
    static const SID_IDENTIFIER_AUTHORITY app_pkg_auth = { SECURITY_APP_PACKAGE_AUTHORITY };

    if (!sid_type) return STATUS_INVALID_PARAMETER;
    *sid_type = 0; /* InvalidAppContainerSidType */
    if (!sid || !RtlValidSid( sid )) return STATUS_INVALID_SID;

    if (!memcmp( &s->IdentifierAuthority, &app_pkg_auth, sizeof(app_pkg_auth) ) &&
        s->SubAuthorityCount >= 2 && s->SubAuthority[0] == SECURITY_APP_PACKAGE_BASE_RID)
    {
        if (s->SubAuthorityCount == SECURITY_APP_PACKAGE_RID_COUNT)
        {
            *sid_type = 2; /* ParentAppContainerSidType */
            return STATUS_SUCCESS;
        }
        if (s->SubAuthorityCount == SECURITY_CHILD_PACKAGE_RID_COUNT)
        {
            *sid_type = 1; /* ChildAppContainerSidType */
            return STATUS_SUCCESS;
        }
    }
    return STATUS_INVALID_SID;
}

/***********************************************************************
 *      RtlSetSecurityObjectEx   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetSecurityObjectEx( SECURITY_INFORMATION sec_info, PSECURITY_DESCRIPTOR mod_sd,
                                        PSECURITY_DESCRIPTOR *obj_sd, ULONG auto_inherit_flags,
                                        PGENERIC_MAPPING generic_mapping, HANDLE token )
{
    return RtlSetSecurityObject( sec_info, mod_sd, obj_sd, generic_mapping, token );
}

/***********************************************************************
 *      RtlSetSecurityDescriptorRMControl   (NTDLL.@)
 */
void WINAPI RtlSetSecurityDescriptorRMControl( PSECURITY_DESCRIPTOR sd_ptr, PUCHAR rm_control )
{
    SECURITY_DESCRIPTOR *sd = sd_ptr;
    if (!sd) return;
    if (rm_control)
    {
        sd->Control |= SE_RM_CONTROL_VALID;
        sd->Sbz1 = *rm_control;
    }
    else
    {
        sd->Control &= ~SE_RM_CONTROL_VALID;
        sd->Sbz1 = 0;
    }
}

/***********************************************************************
 *      RtlSetAttributesSecurityDescriptor   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetAttributesSecurityDescriptor( PSECURITY_DESCRIPTOR sd_ptr,
                                                    SECURITY_DESCRIPTOR_CONTROL control,
                                                    PULONG revision )
{
    SECURITY_DESCRIPTOR *sd = sd_ptr;
    if (!sd) return STATUS_INVALID_PARAMETER;
    if (revision) *revision = sd->Revision;
    sd->Control = (sd->Control & SE_SELF_RELATIVE) | (control & ~SE_SELF_RELATIVE);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSelfRelativeToAbsoluteSD2   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSelfRelativeToAbsoluteSD2( PSECURITY_DESCRIPTOR sd_ptr, PULONG buf_size )
{
    ULONG abs_size = 0, dacl_size = 0, sacl_size = 0, owner_size = 0, group_size = 0;
    BYTE *tmp;
    NTSTATUS status;

    if (!sd_ptr || !buf_size) return STATUS_INVALID_PARAMETER;
    if (!RtlValidSecurityDescriptor( sd_ptr )) return STATUS_INVALID_SECURITY_DESCR;

    status = RtlSelfRelativeToAbsoluteSD( sd_ptr, NULL, &abs_size, NULL, &dacl_size,
                                          NULL, &sacl_size, NULL, &owner_size, NULL, &group_size );
    if (status != STATUS_BUFFER_TOO_SMALL) return status;

    if (*buf_size < abs_size + dacl_size + sacl_size + owner_size + group_size)
    {
        *buf_size = abs_size + dacl_size + sacl_size + owner_size + group_size;
        return STATUS_BUFFER_TOO_SMALL;
    }

    tmp = RtlAllocateHeap( GetProcessHeap(), 0, *buf_size );
    if (!tmp) return STATUS_NO_MEMORY;

    status = RtlSelfRelativeToAbsoluteSD( sd_ptr,
        (PSECURITY_DESCRIPTOR)tmp, &abs_size,
        dacl_size ? (PACL)(tmp + abs_size) : NULL, &dacl_size,
        sacl_size ? (PACL)(tmp + abs_size + dacl_size) : NULL, &sacl_size,
        owner_size ? (PSID)(tmp + abs_size + dacl_size + sacl_size) : NULL, &owner_size,
        group_size ? (PSID)(tmp + abs_size + dacl_size + sacl_size + owner_size) : NULL, &group_size );
    if (!status)
    {
        SECURITY_DESCRIPTOR *out = sd_ptr;
        SECURITY_DESCRIPTOR *src = (SECURITY_DESCRIPTOR *)tmp;
        LONG_PTR delta = (BYTE *)sd_ptr - tmp;
        memcpy( sd_ptr, tmp, abs_size + dacl_size + sacl_size + owner_size + group_size );
        if (src->Owner) out->Owner = (PSID)((BYTE *)src->Owner + delta);
        if (src->Group) out->Group = (PSID)((BYTE *)src->Group + delta);
        if (src->Dacl) out->Dacl = (PACL)((BYTE *)src->Dacl + delta);
        if (src->Sacl) out->Sacl = (PACL)((BYTE *)src->Sacl + delta);
    }
    RtlFreeHeap( GetProcessHeap(), 0, tmp );
    return status;
}

/***********************************************************************
 *      RtlNormalizeSecurityDescriptor   (NTDLL.@)
 */
BOOLEAN WINAPI RtlNormalizeSecurityDescriptor( PSECURITY_DESCRIPTOR *sd, ULONG sd_len,
                                               PSECURITY_DESCRIPTOR *new_sd, PULONG new_len,
                                               BOOLEAN check_only )
{
    if (!sd || !*sd || !RtlValidSecurityDescriptor( *sd )) return FALSE;
    if (!check_only && new_sd) *new_sd = *sd;
    if (new_len) *new_len = sd_len;
    return TRUE;
}

/***********************************************************************
 *      RtlReplaceSidInSd   (NTDLL.@)
 */
NTSTATUS WINAPI RtlReplaceSidInSd( PSECURITY_DESCRIPTOR sd, PSID old_sid, PSID new_sid, ULONG *num_replaced )
{
    if (num_replaced) *num_replaced = 0;
    if (!sd || !old_sid || !new_sid) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlInitializeSidEx   (NTDLL.@)
 */
NTSTATUS WINAPIV RtlInitializeSidEx( PSID sid, PSID_IDENTIFIER_AUTHORITY auth, ULONG sub_count, ... )
{
    NTSTATUS status;
    va_list args;
    ULONG i;

    status = RtlInitializeSid( sid, auth, (UCHAR)sub_count );
    if (status) return status;

    va_start( args, sub_count );
    for (i = 0; i < (UCHAR)sub_count; i++)
        *RtlSubAuthoritySid( sid, i ) = va_arg( args, ULONG );
    va_end( args );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAllocateAndInitializeSidEx   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAllocateAndInitializeSidEx( PSID_IDENTIFIER_AUTHORITY auth, UCHAR sub_count,
                                               const ULONG *sub_auths, PSID *sid_out )
{
    PSID sid;
    ULONG size;
    NTSTATUS status;

    if (!auth || !sid_out || sub_count > SID_MAX_SUB_AUTHORITIES)
        return STATUS_INVALID_PARAMETER;
    if (sub_count && !sub_auths) return STATUS_INVALID_PARAMETER;

    size = RtlLengthRequiredSid( sub_count );
    sid = RtlAllocateHeap( GetProcessHeap(), 0, size );
    if (!sid) return STATUS_NO_MEMORY;

    status = RtlInitializeSid( sid, auth, sub_count );
    if (status)
    {
        RtlFreeHeap( GetProcessHeap(), 0, sid );
        return status;
    }
    if (sub_count)
        memcpy( RtlSubAuthoritySid( sid, 0 ), sub_auths, sub_count * sizeof(ULONG) );
    *sid_out = sid;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCreateVirtualAccountSid   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCreateVirtualAccountSid( const UNICODE_STRING *name, ULONG base_sub_auth,
                                            PSID sid, PULONG sid_len )
{
    static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    ULONG needed = RtlLengthRequiredSid( 2 );

    if (!name || !sid_len) return STATUS_INVALID_PARAMETER;
    if (!sid || *sid_len < needed)
    {
        *sid_len = needed;
        return STATUS_BUFFER_TOO_SMALL;
    }
    RtlInitializeSid( sid, (PSID_IDENTIFIER_AUTHORITY)&nt_auth, 2 );
    *RtlSubAuthoritySid( sid, 0 ) = base_sub_auth;
    *RtlSubAuthoritySid( sid, 1 ) = 0;
    *sid_len = needed;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlLengthSidAsUnicodeString   (NTDLL.@)
 */
NTSTATUS WINAPI RtlLengthSidAsUnicodeString( PSID sid, PULONG string_length )
{
    UNICODE_STRING str;
    NTSTATUS status;

    if (!sid || !string_length) return STATUS_INVALID_PARAMETER;
    status = RtlConvertSidToUnicodeString( &str, sid, TRUE );
    if (status) return status;
    *string_length = str.Length;
    RtlFreeUnicodeString( &str );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlIsElevatedRid   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsElevatedRid( const SID_AND_ATTRIBUTES *sid_attr )
{
    const SID *s;
    ULONG rid;

    if (!sid_attr || !sid_attr->Sid || !RtlValidSid( sid_attr->Sid )) return FALSE;
    s = sid_attr->Sid;
    if (!s->SubAuthorityCount) return FALSE;
    rid = s->SubAuthority[s->SubAuthorityCount - 1];
    return rid == DOMAIN_ALIAS_RID_ADMINS || rid == DOMAIN_USER_RID_ADMIN ||
           rid == SECURITY_LOCAL_SYSTEM_RID;
}

/***********************************************************************
 *      RtlIsValidProcessTrustLabelSid   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsValidProcessTrustLabelSid( PSID sid )
{
    static const SID_IDENTIFIER_AUTHORITY trust_auth = { { 0, 0, 0, 0, 0, 19 } };
    const SID *s = sid;

    if (!sid || !RtlValidSid( sid )) return FALSE;
    return !memcmp( &s->IdentifierAuthority, &trust_auth, sizeof(trust_auth) ) &&
           s->SubAuthorityCount == 2;
}

static NTSTATUS get_mandatory_rid( PSID sid, ULONG *rid )
{
    static const SID_IDENTIFIER_AUTHORITY label_auth = { SECURITY_MANDATORY_LABEL_AUTHORITY };
    const SID *s = sid;
    if (!sid || !RtlValidSid( sid )) return STATUS_INVALID_SID;
    if (memcmp( &s->IdentifierAuthority, &label_auth, sizeof(label_auth) ) || s->SubAuthorityCount != 1)
        return STATUS_INVALID_SID;
    *rid = s->SubAuthority[0];
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSidDominates   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSidDominates( PSID sid1, PSID sid2, BOOLEAN *dominates )
{
    ULONG r1, r2;
    NTSTATUS status;
    if (!dominates) return STATUS_INVALID_PARAMETER;
    if ((status = get_mandatory_rid( sid1, &r1 )) || (status = get_mandatory_rid( sid2, &r2 )))
        return status;
    *dominates = (r1 >= r2);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSidDominatesForTrust   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSidDominatesForTrust( PSID sid1, PSID sid2, BOOLEAN *dominates )
{
    if (!dominates) return STATUS_INVALID_PARAMETER;
    if (!RtlIsValidProcessTrustLabelSid( sid1 ) || !RtlIsValidProcessTrustLabelSid( sid2 ))
        return STATUS_INVALID_SID;
    *dominates = (*RtlSubAuthoritySid( sid1, 0 ) >= *RtlSubAuthoritySid( sid2, 0 ));
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSidEqualLevel   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSidEqualLevel( PSID sid1, PSID sid2, BOOLEAN *equal )
{
    ULONG r1, r2;
    NTSTATUS status;
    if (!equal) return STATUS_INVALID_PARAMETER;
    if ((status = get_mandatory_rid( sid1, &r1 )) || (status = get_mandatory_rid( sid2, &r2 )))
        return status;
    *equal = (r1 == r2);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSidIsHigherLevel   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSidIsHigherLevel( PSID sid1, PSID sid2, BOOLEAN *higher )
{
    ULONG r1, r2;
    NTSTATUS status;
    if (!higher) return STATUS_INVALID_PARAMETER;
    if ((status = get_mandatory_rid( sid1, &r1 )) || (status = get_mandatory_rid( sid2, &r2 )))
        return status;
    *higher = (r1 > r2);
    return STATUS_SUCCESS;
}

typedef struct _SID_AND_ATTRIBUTES_HASH_LOCAL
{
    ULONG SidCount;
    PSID_AND_ATTRIBUTES SidAttr;
    ULONG_PTR Hash[32];
} SID_AND_ATTRIBUTES_HASH_LOCAL;

/***********************************************************************
 *      RtlSidHashInitialize   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSidHashInitialize( PSID_AND_ATTRIBUTES sid_attr, ULONG sid_count, void *hash_ptr )
{
    SID_AND_ATTRIBUTES_HASH_LOCAL *h = hash_ptr;
    if (!h) return STATUS_INVALID_PARAMETER;
    memset( h, 0, sizeof(*h) );
    h->SidCount = sid_count;
    h->SidAttr = sid_attr;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSidHashLookup   (NTDLL.@)
 */
PSID_AND_ATTRIBUTES WINAPI RtlSidHashLookup( const void *hash_ptr, PSID sid )
{
    const SID_AND_ATTRIBUTES_HASH_LOCAL *h = hash_ptr;
    ULONG i;

    if (!h || !sid || !h->SidAttr) return NULL;
    for (i = 0; i < h->SidCount; i++)
    {
        if (h->SidAttr[i].Sid && RtlEqualSid( h->SidAttr[i].Sid, sid ))
            return &h->SidAttr[i];
    }
    return NULL;
}

/***********************************************************************
 *      RtlFindAceByType   (NTDLL.@)
 */
PACE_HEADER WINAPI RtlFindAceByType( PACL acl, UCHAR ace_type, PULONG index )
{
    ULONG i, start = index ? *index : 0;
    PACE_HEADER ace;

    if (!acl || !RtlValidAcl( acl )) return NULL;
    for (i = start; i < acl->AceCount; i++)
    {
        if (!RtlGetAce( acl, i, (void **)&ace ) && ace->AceType == ace_type)
        {
            if (index) *index = i;
            return ace;
        }
    }
    return NULL;
}

/***********************************************************************
 *      RtlOwnerAcesPresent   (NTDLL.@)
 */
BOOLEAN WINAPI RtlOwnerAcesPresent( PACL acl )
{
    static const SID_IDENTIFIER_AUTHORITY creator_auth = { SECURITY_CREATOR_SID_AUTHORITY };
    ULONG i;
    PACE_HEADER ace;

    if (!acl || !RtlValidAcl( acl )) return FALSE;
    for (i = 0; i < acl->AceCount; i++)
    {
        if (!RtlGetAce( acl, i, (void **)&ace ))
        {
            const SID *s = (const SID *)&((const ACCESS_ALLOWED_ACE *)ace)->SidStart;
            if (RtlValidSid( (PSID)s ) &&
                !memcmp( &s->IdentifierAuthority, &creator_auth, sizeof(creator_auth) ) &&
                s->SubAuthorityCount == 1 && s->SubAuthority[0] == SECURITY_CREATOR_OWNER_RID)
                return TRUE;
        }
    }
    return FALSE;
}

/***********************************************************************
 *      RtlGetAcesBufferSize   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetAcesBufferSize( PACL acl, PULONG size )
{
    if (!acl || !size) return STATUS_INVALID_PARAMETER;
    if (!RtlValidAcl( acl )) return STATUS_INVALID_ACL;
    *size = acl->AclSize >= sizeof(ACL) ? acl->AclSize - sizeof(ACL) : 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAddCompoundAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddCompoundAce( PACL acl, ULONG rev, UCHAR compound_type, ACCESS_MASK mask,
                                   PSID server_sid, PSID client_sid )
{
    if (!acl || !server_sid || !client_sid) return STATUS_INVALID_PARAMETER;
    return RtlAddAccessAllowedAce( acl, rev, mask, client_sid );
}

/***********************************************************************
 *      RtlAddMandatoryAccessAllowedAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddMandatoryAccessAllowedAce( PACL acl, ULONG rev, ULONG flags, ACCESS_MASK mask, PSID sid )
{
    return RtlAddMandatoryAce( acl, rev, flags, mask, SYSTEM_MANDATORY_LABEL_ACE_TYPE, sid );
}

/***********************************************************************
 *      RtlAddMandatoryAppAccessAllowedAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddMandatoryAppAccessAllowedAce( PACL acl, ULONG rev, ULONG flags, ACCESS_MASK mask,
                                                    PSID sid, void *reserved )
{
    return RtlAddMandatoryAce( acl, rev, flags, mask, SYSTEM_MANDATORY_LABEL_ACE_TYPE, sid );
}

/***********************************************************************
 *      RtlAddAccessFilterAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddAccessFilterAce( PACL acl, ULONG rev, ULONG flags, ACCESS_MASK mask,
                                       PSID sid, UCHAR ace_type, const void *cond, ULONG cond_len )
{
    if (!acl || !sid) return STATUS_INVALID_PARAMETER;
    return RtlAddAccessAllowedAceEx( acl, rev, flags, mask, sid );
}

/***********************************************************************
 *      RtlAddResourceAttributeAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddResourceAttributeAce( PACL acl, ULONG rev, ULONG flags, ACCESS_MASK mask,
                                            PSID sid, const void *attr_info, PULONG ret_len )
{
    if (!acl || !sid) return STATUS_INVALID_PARAMETER;
    if (ret_len) *ret_len = 0;
    return RtlAddMandatoryAce( acl, rev, flags, mask, 0x12 /* SYSTEM_RESOURCE_ATTRIBUTE_ACE_TYPE */, sid );
}

/***********************************************************************
 *      RtlAddScopedPolicyIDAce   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddScopedPolicyIDAce( PACL acl, ULONG rev, ULONG flags, ACCESS_MASK mask, PSID sid )
{
    if (!acl || !sid) return STATUS_INVALID_PARAMETER;
    return RtlAddMandatoryAce( acl, rev, flags, mask, 0x13 /* SYSTEM_SCOPED_POLICY_ID_ACE_TYPE */, sid );
}

/***********************************************************************
 *      RtlAcquirePrivilege   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAcquirePrivilege( const ULONG *privs, ULONG num_privs, ULONG flags, void **state_out )
{
    if (!privs || !num_privs || !state_out) return STATUS_INVALID_PARAMETER;
    *state_out = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ULONG) );
    return *state_out ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

/***********************************************************************
 *      RtlReleasePrivilege   (NTDLL.@)
 */
void WINAPI RtlReleasePrivilege( void *state )
{
    if (state) RtlFreeHeap( GetProcessHeap(), 0, state );
}

/***********************************************************************
 *      RtlRemovePrivileges   (NTDLL.@)
 */
NTSTATUS WINAPI RtlRemovePrivileges( HANDLE token, const ULONG *privs, ULONG num_privs )
{
    TRACE( "(%p, %p, %lu)\n", token, privs, num_privs );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlImpersonateSelfEx   (NTDLL.@)
 */
NTSTATUS WINAPI RtlImpersonateSelfEx( SECURITY_IMPERSONATION_LEVEL level, ACCESS_MASK access, HANDLE *thread_token )
{
    NTSTATUS status = RtlImpersonateSelf( level );
    if (status) return status;
    if (thread_token)
        status = NtOpenThreadToken( GetCurrentThread(), access ? access : TOKEN_QUERY, TRUE, thread_token );
    return status;
}

/***********************************************************************
 *      RtlCheckSandboxedToken   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckSandboxedToken( HANDLE token, BOOLEAN *is_sandboxed )
{
    if (!is_sandboxed) return STATUS_INVALID_PARAMETER;
    *is_sandboxed = FALSE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryTokenHostIdAsUlong64   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryTokenHostIdAsUlong64( HANDLE token, ULONGLONG *host_id )
{
    if (!host_id) return STATUS_INVALID_PARAMETER;
    *host_id = 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlGetTokenNamedObjectPath   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetTokenNamedObjectPath( HANDLE token, PSID sid, UNICODE_STRING *path )
{
    static const WCHAR base[] = L"\\BaseNamedObjects";
    USHORT bytes = sizeof(base) - sizeof(WCHAR);

    if (!path) return STATUS_INVALID_PARAMETER;
    path->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, bytes + sizeof(WCHAR) );
    if (!path->Buffer) return STATUS_NO_MEMORY;
    memcpy( path->Buffer, base, bytes + sizeof(WCHAR) );
    path->Length = bytes;
    path->MaximumLength = bytes + sizeof(WCHAR);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCreateBoundaryDescriptor   (NTDLL.@)
 */
void * WINAPI RtlCreateBoundaryDescriptor( const UNICODE_STRING *name, ULONG flags )
{
    BYTE *bd;
    if (!name || !name->Length || !name->Buffer) return NULL;
    bd = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, 32 + name->Length );
    if (bd)
    {
        *(ULONG *)bd = 1;
        memcpy( bd + 32, name->Buffer, name->Length );
    }
    return bd;
}

/***********************************************************************
 *      RtlDeleteBoundaryDescriptor   (NTDLL.@)
 */
void WINAPI RtlDeleteBoundaryDescriptor( void *bd )
{
    if (bd) RtlFreeHeap( GetProcessHeap(), 0, bd );
}

/***********************************************************************
 *      RtlAddSIDToBoundaryDescriptor   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddSIDToBoundaryDescriptor( void **bd, PSID sid )
{
    if (!bd || !*bd || !sid || !RtlValidSid( sid )) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAddIntegrityLabelToBoundaryDescriptor   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAddIntegrityLabelToBoundaryDescriptor( void **bd, PSID integrity_label )
{
    return RtlAddSIDToBoundaryDescriptor( bd, integrity_label );
}

/***********************************************************************
 *      RtlMapSecurityErrorToNtStatus   (NTDLL.@)
 */
NTSTATUS WINAPI RtlMapSecurityErrorToNtStatus( HRESULT hr )
{
    if (hr == 0) return STATUS_SUCCESS;
    if ((hr & 0xffff0000) == 0x80070000)
        return STATUS_UNSUCCESSFUL;
    return (NTSTATUS)hr;
}

/***********************************************************************
 *      RtlIsUntrustedObject   (NTDLL.@)
 */
NTSTATUS WINAPI RtlIsUntrustedObject( HANDLE handle, HANDLE object, BOOLEAN *untrusted )
{
    if (!untrusted) return STATUS_INVALID_PARAMETER;
    *untrusted = FALSE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlTestProtectedAccess   (NTDLL.@)
 */
BOOLEAN WINAPI RtlTestProtectedAccess( UCHAR source_level, UCHAR target_level )
{
    return source_level >= target_level;
}

typedef struct _PROTECTED_POLICY_ENTRY
{
    struct _PROTECTED_POLICY_ENTRY *next;
    GUID guid;
    ULONG_PTR value;
} PROTECTED_POLICY_ENTRY;

static RTL_SRWLOCK protected_policy_lock = RTL_SRWLOCK_INIT;
static PROTECTED_POLICY_ENTRY *protected_policies = NULL;

/***********************************************************************
 *      RtlQueryProtectedPolicy   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryProtectedPolicy( const GUID *guid, ULONG_PTR *value )
{
    PROTECTED_POLICY_ENTRY *e;

    if (!guid || !value) return STATUS_INVALID_PARAMETER;
    *value = 0;
    RtlAcquireSRWLockShared( &protected_policy_lock );
    for (e = protected_policies; e; e = e->next)
    {
        if (!memcmp( &e->guid, guid, sizeof(*guid) ))
        {
            *value = e->value;
            RtlReleaseSRWLockShared( &protected_policy_lock );
            return STATUS_SUCCESS;
        }
    }
    RtlReleaseSRWLockShared( &protected_policy_lock );
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/***********************************************************************
 *      RtlSetProtectedPolicy   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetProtectedPolicy( const GUID *guid, ULONG_PTR new_value, ULONG_PTR *old_value )
{
    PROTECTED_POLICY_ENTRY *e;

    if (!guid) return STATUS_INVALID_PARAMETER;
    RtlAcquireSRWLockExclusive( &protected_policy_lock );
    for (e = protected_policies; e; e = e->next)
    {
        if (!memcmp( &e->guid, guid, sizeof(*guid) ))
        {
            if (old_value) *old_value = e->value;
            e->value = new_value;
            RtlReleaseSRWLockExclusive( &protected_policy_lock );
            return STATUS_SUCCESS;
        }
    }
    e = RtlAllocateHeap( GetProcessHeap(), 0, sizeof(*e) );
    if (!e)
    {
        RtlReleaseSRWLockExclusive( &protected_policy_lock );
        return STATUS_NO_MEMORY;
    }
    e->guid = *guid;
    e->value = new_value;
    e->next = protected_policies;
    protected_policies = e;
    if (old_value) *old_value = 0;
    RtlReleaseSRWLockExclusive( &protected_policy_lock );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCheckBootStatusIntegrity   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckBootStatusIntegrity( HANDLE file, BOOLEAN *valid )
{
    if (valid) *valid = TRUE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCheckSystemBootStatusIntegrity   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCheckSystemBootStatusIntegrity( BOOLEAN *valid )
{
    if (valid) *valid = TRUE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlpConvertAbsoluteToRelativeSecurityAttribute   (NTDLL.@)
 */
NTSTATUS WINAPI RtlpConvertAbsoluteToRelativeSecurityAttribute( const void *abs_attr, void *rel_attr, PULONG size )
{
    if (!abs_attr || !size) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      RtlpConvertRelativeToAbsoluteSecurityAttribute   (NTDLL.@)
 */
NTSTATUS WINAPI RtlpConvertRelativeToAbsoluteSecurityAttribute( const void *rel_attr, ULONG rel_size,
                                                                void *abs_attr, PULONG abs_size )
{
    if (!rel_attr || !abs_size) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      RtlpMergeSecurityAttributeInformation   (NTDLL.@)
 */
NTSTATUS WINAPI RtlpMergeSecurityAttributeInformation( const void *a1, const void *a2, void *out, PULONG out_size )
{
    if (!out_size) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}
