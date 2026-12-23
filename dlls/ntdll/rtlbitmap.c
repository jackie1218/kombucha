/*
 * NTDLL bitmap functions
 *
 * Copyright 2002 Jon Griffiths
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
 *
 * NOTES
 *  Bitmaps are an efficient type for manipulating large arrays of bits. They
 *  are commonly used by device drivers (e.g. For holding dirty/free blocks),
 *  but are also available to applications that need this functionality.
 *
 *  Bits are set LSB to MSB in each consecutive byte, making this implementation
 *  binary compatible with Win32.
 *
 *  Note that to avoid unexpected behaviour, the size of a bitmap should be set
 *  to a multiple of 32.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/* First set bit in a nibble; used for determining least significant bit */
static const BYTE NTDLL_leastSignificant[16] = {
  0, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0
};

#if !defined(__GNUC__) && !defined(__clang__)
/* Last set bit in a nibble; used for determining most significant bit */
static const signed char NTDLL_mostSignificant[16] = {
  -1, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3
};
#endif

static inline unsigned int ctz32( ULONG v )
{
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned int)__builtin_ctz( v );
#else
    unsigned int n = 0;
    if (!(v & 0xffff)) { v >>= 16; n += 16; }
    if (!(v & 0xff)) { v >>= 8; n += 8; }
    if (!(v & 0x0f)) { v >>= 4; n += 4; }
    return n + NTDLL_leastSignificant[v & 0x0f];
#endif
}

static inline ULONG maskbits( ULONG idx )
{
    return ~0u << (idx & 31);
}

/*************************************************************************
 * RtlInitializeBitMap	[NTDLL.@]
 *
 * Initialise a new bitmap.
 *
 * PARAMS
 *  lpBits [I] Bitmap pointer
 *  lpBuff [I] Memory for the bitmap
 *  ulSize [I] Size of lpBuff in bits
 *
 * RETURNS
 *  Nothing.
 *
 * NOTES
 *  lpBuff must be aligned on a ULONG suitable boundary, to a multiple of 32 bytes
 *  in size (irrespective of ulSize given).
 */
VOID WINAPI RtlInitializeBitMap(PRTL_BITMAP lpBits, PULONG lpBuff, ULONG ulSize)
{
  TRACE("(%p,%p,%lu)\n", lpBits,lpBuff,ulSize);
  lpBits->SizeOfBitMap = ulSize;
  lpBits->Buffer = lpBuff;
}

/*************************************************************************
 * RtlSetAllBits	[NTDLL.@]
 *
 * Set all bits in a bitmap.
 *
 * PARAMS
 *  lpBits [I] Bitmap pointer
 *
 * RETURNS
 *  Nothing.
 */
VOID WINAPI RtlSetAllBits(PRTL_BITMAP lpBits)
{
  TRACE("(%p)\n", lpBits);
  memset(lpBits->Buffer, 0xff, ((lpBits->SizeOfBitMap + 31) & ~31) >> 3);
}

/*************************************************************************
 * RtlClearAllBits	[NTDLL.@]
 *
 * Clear all bits in a bitmap.
 *
 * PARAMS
 *  lpBit [I] Bitmap pointer
 *
 * RETURNS
 *  Nothing.
 */
VOID WINAPI RtlClearAllBits(PRTL_BITMAP lpBits)
{
  TRACE("(%p)\n", lpBits);
  memset(lpBits->Buffer, 0, ((lpBits->SizeOfBitMap + 31) & ~31) >> 3);
}

/*************************************************************************
 * RtlSetBits	[NTDLL.@]
 */
void WINAPI RtlSetBits( RTL_BITMAP *bitmap, ULONG start, ULONG count )
{
    ULONG end = start + count;
    ULONG pos = start / 32;
    ULONG end_pos = end / 32;

    TRACE( "(%p,%lu,%lu)\n", bitmap, start, count );

    if (!count || start >= bitmap->SizeOfBitMap || count > bitmap->SizeOfBitMap - start) return;

    if (end_pos > pos)
    {
        bitmap->Buffer[pos++] |= maskbits( start );
        while (pos < end_pos) bitmap->Buffer[pos++] = ~0u;
        if (end & 31) bitmap->Buffer[pos] |= ~maskbits( end );
    }
    else bitmap->Buffer[pos] |= maskbits( start ) & ~maskbits( end );
}

/*************************************************************************
 * RtlClearBits	[NTDLL.@]
 */
void WINAPI RtlClearBits( RTL_BITMAP *bitmap, ULONG start, ULONG count)
{
    ULONG end = start + count;
    ULONG pos = start / 32;
    ULONG end_pos = end / 32;

    TRACE( "(%p,%lu,%lu)\n", bitmap, start, count );

    if (!count || start >= bitmap->SizeOfBitMap || count > bitmap->SizeOfBitMap - start) return;

    if (end_pos > pos)
    {
        bitmap->Buffer[pos++] &= ~maskbits( start );
        while (pos < end_pos) bitmap->Buffer[pos++] = 0;
        if (end & 31) bitmap->Buffer[pos] &= maskbits( end );
    }
    else bitmap->Buffer[pos] &= ~maskbits( start ) | maskbits( end );
}

/*************************************************************************
 * RtlAreBitsSet	[NTDLL.@]
 */
BOOLEAN WINAPI RtlAreBitsSet( const RTL_BITMAP *bitmap, ULONG start, ULONG count )
{
    ULONG end = start + count;
    ULONG pos = start / 32;
    ULONG end_pos = end / 32;

    TRACE( "(%p,%lu,%lu)\n", bitmap, start, count );

    if (!count || start >= bitmap->SizeOfBitMap || count > bitmap->SizeOfBitMap - start)
        return FALSE;

    if (end_pos == pos) return (bitmap->Buffer[pos] | ~maskbits( start ) | maskbits( end )) == ~0u;

    if ((bitmap->Buffer[pos++] | ~maskbits( start )) != ~0u) return FALSE;
    while (pos < end_pos) if (bitmap->Buffer[pos++] != ~0u) return FALSE;
    if (!(end & 31)) return TRUE;
    return (bitmap->Buffer[pos] | maskbits( end )) == ~0u;
}

/*************************************************************************
 * RtlAreBitsClear	[NTDLL.@]
 */
BOOLEAN WINAPI RtlAreBitsClear( const RTL_BITMAP *bitmap, ULONG start, ULONG count )
{
    ULONG end = start + count;
    ULONG pos = start / 32;
    ULONG end_pos = end / 32;

    TRACE( "(%p,%lu,%lu)\n", bitmap, start, count );

    if (!count || start >= bitmap->SizeOfBitMap || count > bitmap->SizeOfBitMap - start)
        return FALSE;

    if (end_pos == pos) return !(bitmap->Buffer[pos] & maskbits( start ) & ~maskbits( end ));

    if (bitmap->Buffer[pos++] & maskbits( start )) return FALSE;
    while (pos < end_pos) if (bitmap->Buffer[pos++]) return FALSE;
    if (!(end & 31)) return TRUE;
    return !(bitmap->Buffer[pos] & ~maskbits( end ));
}

/*************************************************************************
 * RtlFindSetBits	[NTDLL.@]
 *
 * Find a block of set bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulCount [I] Number of consecutive set bits to find
 *  ulHint  [I] Suggested starting position for set bits
 *
 * RETURNS
 *  The bit at which the match was found, or -1 if no match was found.
 */
static ULONG find_bit_run( PCRTL_BITMAP lpBits, ULONG ulCount, ULONG start, ULONG limit, BOOL find_set )
{
    const ULONG *buf = lpBits->Buffer;
    ULONG pos = start;

    if (ulCount == 1)
    {
        ULONG word_idx = pos >> 5;
        ULONG end_word = (limit - 1) >> 5;
        ULONG w = (find_set ? buf[word_idx] : ~buf[word_idx]) & (~0u << (pos & 31));

        if (w)
        {
            ULONG res = (word_idx << 5) + ctz32( w );
            return res < limit ? res : ~0U;
        }
        for (word_idx++; word_idx <= end_word; word_idx++)
        {
            w = find_set ? buf[word_idx] : ~buf[word_idx];
            if (w)
            {
                ULONG res = (word_idx << 5) + ctz32( w );
                return res < limit ? res : ~0U;
            }
        }
        return ~0U;
    }

    while (pos < limit)
    {
        ULONG word_idx = pos >> 5;
        unsigned int bit = pos & 31;
        ULONG w = (find_set ? buf[word_idx] : ~buf[word_idx]) >> bit;
        ULONG run, cur;
        unsigned int avail, ones;
        ULONG inv;

        if (!w)
        {
            if (word_idx >= ((limit - 1) >> 5)) return ~0U;
            pos = (word_idx + 1) << 5;
            continue;
        }
        pos += ctz32( w );
        if (pos >= limit) return ~0U;

        /* Count consecutive matching bits starting at pos */
        cur = pos;
        bit = cur & 31;
        avail = 32 - bit;
        inv = (find_set ? ~buf[cur >> 5] : buf[cur >> 5]) >> bit;
        ones = inv ? ctz32( inv ) : avail;
        run = ones;
        if (run >= ulCount) return pos;
        if (ones < avail)
        {
            cur += ones;
            if (cur >= limit - 1) return ~0U;
            pos = cur + 1;
            continue;
        }
        if (avail >= lpBits->SizeOfBitMap - cur) return ~0U;
        cur += avail;

        while (cur < lpBits->SizeOfBitMap)
        {
            inv = find_set ? ~buf[cur >> 5] : buf[cur >> 5];
            if (!inv)
            {
                if (ulCount - run <= 32) return pos;
                if (lpBits->SizeOfBitMap - cur <= 32) return ~0U;
                run += 32;
                cur += 32;
            }
            else
            {
                ones = ctz32( inv );
                if (ulCount - run <= ones) return pos;
                run += ones;
                cur += ones;
                if (cur >= limit - 1) return ~0U;
                pos = cur + 1;
                break;
            }
        }
        if (cur >= lpBits->SizeOfBitMap) return ~0U;
    }
    return ~0U;
}

ULONG WINAPI RtlFindSetBits(PCRTL_BITMAP lpBits, ULONG ulCount, ULONG ulHint)
{
  ULONG ulPos, ulMaxStart;

  TRACE("(%p,%lu,%lu)\n", lpBits, ulCount, ulHint);

  if (!lpBits || !ulCount || ulCount > lpBits->SizeOfBitMap)
    return ~0U;

  ulMaxStart = lpBits->SizeOfBitMap - ulCount + 1;
  if (ulHint >= ulMaxStart)
    ulHint = 0;

  ulPos = find_bit_run( lpBits, ulCount, ulHint, ulMaxStart, TRUE );
  if (ulPos == ~0U && ulHint)
    ulPos = find_bit_run( lpBits, ulCount, 0, ulHint, TRUE );
  return ulPos;
}

/*************************************************************************
 * RtlFindClearBits	[NTDLL.@]
 *
 * Find a block of clear bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulCount [I] Number of consecutive clear bits to find
 *  ulHint  [I] Suggested starting position for clear bits
 *
 * RETURNS
 *  The bit at which the match was found, or -1 if no match was found.
 */
ULONG WINAPI RtlFindClearBits(PCRTL_BITMAP lpBits, ULONG ulCount, ULONG ulHint)
{
  ULONG ulPos, ulMaxStart;

  TRACE("(%p,%lu,%lu)\n", lpBits, ulCount, ulHint);

  if (!lpBits || !ulCount || ulCount > lpBits->SizeOfBitMap)
    return ~0U;

  ulMaxStart = lpBits->SizeOfBitMap - ulCount + 1;
  if (ulHint >= ulMaxStart)
    ulHint = 0;

  ulPos = find_bit_run( lpBits, ulCount, ulHint, ulMaxStart, FALSE );
  if (ulPos == ~0U && ulHint)
    ulPos = find_bit_run( lpBits, ulCount, 0, ulHint, FALSE );
  return ulPos;
}

/*************************************************************************
 * RtlFindSetBitsAndClear	[NTDLL.@]
 *
 * Find a block of set bits in a bitmap, and clear them if found.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulCount [I] Number of consecutive set bits to find
 *  ulHint  [I] Suggested starting position for set bits
 *
 * RETURNS
 *  The bit at which the match was found, or -1 if no match was found.
 */
ULONG WINAPI RtlFindSetBitsAndClear(PRTL_BITMAP lpBits, ULONG ulCount, ULONG ulHint)
{
  ULONG ulPos;

  TRACE("(%p,%lu,%lu)\n", lpBits, ulCount, ulHint);

  ulPos = RtlFindSetBits(lpBits, ulCount, ulHint);
  if (ulPos != ~0U)
    RtlClearBits(lpBits, ulPos, ulCount);
  return ulPos;
}

/*************************************************************************
 * RtlFindClearBitsAndSet	[NTDLL.@]
 *
 * Find a block of clear bits in a bitmap, and set them if found.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulCount [I] Number of consecutive clear bits to find
 *  ulHint  [I] Suggested starting position for clear bits
 *
 * RETURNS
 *  The bit at which the match was found, or -1 if no match was found.
 */
ULONG WINAPI RtlFindClearBitsAndSet(PRTL_BITMAP lpBits, ULONG ulCount, ULONG ulHint)
{
  ULONG ulPos;

  TRACE("(%p,%lu,%lu)\n", lpBits, ulCount, ulHint);

  ulPos = RtlFindClearBits(lpBits, ulCount, ulHint);
  if (ulPos != ~0U)
    RtlSetBits(lpBits, ulPos, ulCount);
  return ulPos;
}

/*************************************************************************
 * RtlNumberOfSetBits	[NTDLL.@]
 */
ULONG WINAPI RtlNumberOfSetBits( const RTL_BITMAP *bitmap )
{
    ULONG i, ret = 0;

    for (i = 0; i < bitmap->SizeOfBitMap / 32; i++) ret += __popcnt( bitmap->Buffer[i] );
    if (bitmap->SizeOfBitMap & 31) ret += __popcnt( bitmap->Buffer[i] & ~maskbits( bitmap->SizeOfBitMap ));

    TRACE( "%p -> %lu\n", bitmap, ret );
    return ret;
}

/*************************************************************************
 * RtlNumberOfClearBits	[NTDLL.@]
 *
 * Find the number of clear bits in a bitmap.
 *
 * PARAMS
 *  lpBits [I] Bitmap pointer
 *
 * RETURNS
 *  The number of clear bits.
 */
ULONG WINAPI RtlNumberOfClearBits(PCRTL_BITMAP lpBits)
{
  TRACE("(%p)\n", lpBits);

  if (lpBits)
    return lpBits->SizeOfBitMap - RtlNumberOfSetBits(lpBits);
  return 0;
}

/*************************************************************************
 * RtlFindMostSignificantBit	[NTDLL.@]
 *
 * Find the most significant bit in a 64 bit integer.
 *
 * RETURNS
 *  The position of the most significant bit.
 */
CCHAR WINAPI RtlFindMostSignificantBit(ULONGLONG ulLong)
{
#if defined(__GNUC__) || defined(__clang__)
    if (!ulLong) return -1;
    return 63 - __builtin_clzll( ulLong );
#else
    signed char ret = 32;
    DWORD dw;

    if (!(dw = (ulLong >> 32)))
    {
        ret = 0;
        dw = (DWORD)ulLong;
    }
    if (dw & 0xffff0000)
    {
        dw >>= 16;
        ret += 16;
    }
    if (dw & 0xff00)
    {
        dw >>= 8;
        ret += 8;
    }
    if (dw & 0xf0)
    {
        dw >>= 4;
        ret += 4;
    }
    return ret + NTDLL_mostSignificant[dw];
#endif
}

/*************************************************************************
 * RtlFindLeastSignificantBit	[NTDLL.@]
 *
 * Find the least significant bit in a 64 bit integer.
 *
 * RETURNS
 *  The position of the least significant bit.
 */
CCHAR WINAPI RtlFindLeastSignificantBit(ULONGLONG ulLong)
{
#if defined(__GNUC__) || defined(__clang__)
    if (!ulLong) return -1;
    return __builtin_ctzll( ulLong );
#else
    signed char ret = 0;
    DWORD dw;

    if (!(dw = (DWORD)ulLong))
    {
        ret = 32;
        if (!(dw = ulLong >> 32)) return -1;
    }
    if (!(dw & 0xffff))
    {
        dw >>= 16;
        ret += 16;
    }
    if (!(dw & 0xff))
    {
        dw >>= 8;
        ret += 8;
    }
    if (!(dw & 0x0f))
    {
        dw >>= 4;
        ret += 4;
    }
    return ret + NTDLL_leastSignificant[dw & 0x0f];
#endif
}

/*************************************************************************
 * NTDLL_RunSortFn
 *
 * Internal helper: qsort comparison function for RTL_BITMAP_RUN arrays
 */
static int __cdecl NTDLL_RunSortFn(const void *lhs, const void *rhs)
{
  if (((const RTL_BITMAP_RUN*)lhs)->NumberOfBits > ((const RTL_BITMAP_RUN*)rhs)->NumberOfBits)
    return -1;
  return 1;
}

/*************************************************************************
 * NTDLL_FindSetRun
 *
 * Internal helper: Find the next run of set bits in a bitmap.
 */
static ULONG NTDLL_FindSetRun(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpSize)
{
  LPBYTE lpOut;
  ULONG ulFoundAt = 0, ulCount = 0;

  /* FIXME: It might be more efficient/cleaner to manipulate four bytes
   * at a time. But beware of the pointer arithmetics...
   */
  lpOut = ((BYTE*)lpBits->Buffer) + (ulStart >> 3u);

  while (1)
  {
    /* Check bits in first byte */
    const BYTE bMask = (0xff << (ulStart & 7)) & 0xff;
    const BYTE bFirst = *lpOut & bMask;

    if (bFirst)
    {
      /* Have a set bit in first byte */
      if (bFirst != bMask)
      {
        /* Not every bit is set */
        ULONG ulOffset;

        if (bFirst & 0x0f)
          ulOffset = NTDLL_leastSignificant[bFirst & 0x0f];
        else
          ulOffset = 4 + NTDLL_leastSignificant[bFirst >> 4];
        ulStart += ulOffset;
        ulFoundAt = ulStart;
        for (;ulOffset < 8; ulOffset++)
        {
          if (!(bFirst & (1 << ulOffset)))
          {
            *lpSize = ulCount;
            return ulFoundAt; /* Set from start, but not until the end */
          }
          ulCount++;
          ulStart++;
        }
        /* Set to the end - go on to count further bits */
        lpOut++;
        break;
      }
      /* every bit from start until the end of the byte is set */
      ulFoundAt = ulStart;
      ulCount = 8 - (ulStart & 7);
      ulStart = (ulStart & ~7u) + 8;
      lpOut++;
      break;
    }
    ulStart = (ulStart & ~7u) + 8;
    lpOut++;
    if (ulStart >= lpBits->SizeOfBitMap)
      return ~0U;
  }

  /* Check if reached the end of bitmap */
  if (ulStart >= lpBits->SizeOfBitMap) {
    *lpSize = ulCount - (ulStart - lpBits->SizeOfBitMap);
    return ulFoundAt;
  }

  /* Count blocks of 8 set bits */
  while (*lpOut == 0xff)
  {
    ulCount += 8;
    ulStart += 8;
    if (ulStart >= lpBits->SizeOfBitMap)
    {
      *lpSize = ulCount - (ulStart - lpBits->SizeOfBitMap);
      return ulFoundAt;
    }
    lpOut++;
  }

  /* Count remaining contiguous bits, if any */
  if (*lpOut & 1)
  {
    ULONG ulOffset = 0;

    for (;ulOffset < 7u; ulOffset++)
    {
      if (!(*lpOut & (1 << ulOffset)))
        break;
      ulCount++;
    }
  }
  *lpSize = ulCount;
  return ulFoundAt;
}

/*************************************************************************
 * NTDLL_FindClearRun
 *
 * Internal helper: Find the next run of set bits in a bitmap.
 */
static ULONG NTDLL_FindClearRun(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpSize)
{
  LPBYTE lpOut;
  ULONG ulFoundAt = 0, ulCount = 0;

  /* FIXME: It might be more efficient/cleaner to manipulate four bytes
   * at a time. But beware of the pointer arithmetics...
   */
  lpOut = ((BYTE*)lpBits->Buffer) + (ulStart >> 3u);

  while (1)
  {
    /* Check bits in first byte */
    const BYTE bMask = (0xff << (ulStart & 7)) & 0xff;
    const BYTE bFirst = (~*lpOut) & bMask;

    if (bFirst)
    {
      /* Have a clear bit in first byte */
      if (bFirst != bMask)
      {
        /* Not every bit is clear */
        ULONG ulOffset;

        if (bFirst & 0x0f)
          ulOffset = NTDLL_leastSignificant[bFirst & 0x0f];
        else
          ulOffset = 4 + NTDLL_leastSignificant[bFirst >> 4];
        ulStart += ulOffset;
        ulFoundAt = ulStart;
        for (;ulOffset < 8; ulOffset++)
        {
          if (!(bFirst & (1 << ulOffset)))
          {
            *lpSize = ulCount;
            return ulFoundAt; /* Clear from start, but not until the end */
          }
          ulCount++;
          ulStart++;
        }
        /* Clear to the end - go on to count further bits */
        lpOut++;
        break;
      }
      /* Every bit from start until the end of the byte is clear */
      ulFoundAt = ulStart;
      ulCount = 8 - (ulStart & 7);
      ulStart = (ulStart & ~7u) + 8;
      lpOut++;
      break;
    }
    ulStart = (ulStart & ~7u) + 8;
    lpOut++;
    if (ulStart >= lpBits->SizeOfBitMap)
      return ~0U;
  }

  /* Check if reached the end of bitmap */
  if (ulStart >= lpBits->SizeOfBitMap) {
    *lpSize = ulCount - (ulStart - lpBits->SizeOfBitMap);
    return ulFoundAt;
  }

  /* Count blocks of 8 clear bits */
  while (!*lpOut)
  {
    ulCount += 8;
    ulStart += 8;
    if (ulStart >= lpBits->SizeOfBitMap)
    {
      *lpSize = ulCount - (ulStart - lpBits->SizeOfBitMap);
      return ulFoundAt;
    }
    lpOut++;
  }

  /* Count remaining contiguous bits, if any */
  if (!(*lpOut & 1))
  {
    ULONG ulOffset = 0;

    for (;ulOffset < 7u; ulOffset++)
    {
      if (*lpOut & (1 << ulOffset))
        break;
      ulCount++;
    }
  }
  *lpSize = ulCount;
  return ulFoundAt;
}

/*************************************************************************
 * RtlFindNextForwardRunSet	[NTDLL.@]
 *
 * Find the next run of set bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulStart [I] Bit position to start searching from
 *  lpPos   [O] Start of run
 *
 * RETURNS
 *  Success: The length of the next set run in the bitmap. lpPos is set to
 *           the start of the run.
 *  Failure: 0, if no run is found or any parameters are invalid.
 */
ULONG WINAPI RtlFindNextForwardRunSet(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpPos)
{
  ULONG ulSize = 0;

  TRACE("(%p,%lu,%p)\n", lpBits, ulStart, lpPos);

  if (lpBits && ulStart < lpBits->SizeOfBitMap && lpPos)
    *lpPos = NTDLL_FindSetRun(lpBits, ulStart, &ulSize);

  return ulSize;
}

/*************************************************************************
 * RtlFindNextForwardRunClear	[NTDLL.@]
 *
 * Find the next run of clear bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulStart [I] Bit position to start searching from
 *  lpPos   [O] Start of run
 *
 * RETURNS
 *  Success: The length of the next clear run in the bitmap. lpPos is set to
 *           the start of the run.
 *  Failure: 0, if no run is found or any parameters are invalid.
 */
ULONG WINAPI RtlFindNextForwardRunClear(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpPos)
{
  ULONG ulSize = 0;

  TRACE("(%p,%lu,%p)\n", lpBits, ulStart, lpPos);

  if (lpBits && ulStart < lpBits->SizeOfBitMap && lpPos)
    *lpPos = NTDLL_FindClearRun(lpBits, ulStart, &ulSize);

  return ulSize;
}

/*************************************************************************
 * RtlFindLastBackwardRunSet	[NTDLL.@]
 *
 * Find a previous run of set bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulStart [I] Bit position to start searching from
 *  lpPos   [O] Start of run
 *
 * RETURNS
 *  Success: The length of the previous set run in the bitmap. lpPos is set to
 *           the start of the run.
 *  Failure: 0, if no run is found or any parameters are invalid.
 */
ULONG WINAPI RtlFindLastBackwardRunSet(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpPos)
{
  FIXME("(%p,%lu,%p)-stub!\n", lpBits, ulStart, lpPos);
  return 0;
}

/*************************************************************************
 * RtlFindLastBackwardRunClear	[NTDLL.@]
 *
 * Find a previous run of clear bits in a bitmap.
 *
 * PARAMS
 *  lpBits  [I] Bitmap pointer
 *  ulStart [I] Bit position to start searching from
 *  lpPos   [O] Start of run
 *
 * RETURNS
 *  Success: The length of the previous clear run in the bitmap. lpPos is set
 *           to the start of the run.
 *  Failure: 0, if no run is found or any parameters are invalid.
 */
ULONG WINAPI RtlFindLastBackwardRunClear(PCRTL_BITMAP lpBits, ULONG ulStart, PULONG lpPos)
{
  FIXME("(%p,%lu,%p)-stub!\n", lpBits, ulStart, lpPos);
  return 0;
}

/*************************************************************************
 * NTDLL_FindRuns
 *
 * Internal implementation of RtlFindSetRuns/RtlFindClearRuns.
 */
static ULONG NTDLL_FindRuns(PCRTL_BITMAP lpBits, PRTL_BITMAP_RUN lpSeries,
                            ULONG ulCount, BOOLEAN bLongest,
                            ULONG (*fn)(PCRTL_BITMAP,ULONG,PULONG))
{
  BOOL bNeedSort = ulCount > 1;
  ULONG ulPos = 0, ulRuns = 0;

  TRACE("(%p,%p,%ld,%d)\n", lpBits, lpSeries, ulCount, bLongest);

  if (!ulCount)
    return ~0U;

  while (ulPos < lpBits->SizeOfBitMap)
  {
    /* Find next set/clear run */
    ULONG ulSize, ulNextPos = fn(lpBits, ulPos, &ulSize);

    if (ulNextPos == ~0U)
      break;

    if (bLongest && ulRuns == ulCount)
    {
      /* Sort runs with shortest at end, if they are out of order */
      if (bNeedSort)
        qsort(lpSeries, ulRuns, sizeof(RTL_BITMAP_RUN), NTDLL_RunSortFn);

      /* Replace last run if this one is bigger */
      if (ulSize > lpSeries[ulRuns - 1].NumberOfBits)
      {
        lpSeries[ulRuns - 1].StartingIndex = ulNextPos;
        lpSeries[ulRuns - 1].NumberOfBits = ulSize;

        /* We need to re-sort the array, _if_ we didn't leave it sorted */
        if (ulRuns > 1 && ulSize > lpSeries[ulRuns - 2].NumberOfBits)
          bNeedSort = TRUE;
      }
    }
    else
    {
      /* Append to found runs */
      lpSeries[ulRuns].StartingIndex = ulNextPos;
      lpSeries[ulRuns].NumberOfBits = ulSize;
      ulRuns++;

      if (!bLongest && ulRuns == ulCount)
        break;
    }
    ulPos = ulNextPos + ulSize;
  }
  return ulRuns;
}

/*************************************************************************
 * RtlFindSetRuns	[NTDLL.@]
 *
 * Find a series of set runs in a bitmap.
 *
 * PARAMS
 *  lpBits   [I] Bitmap pointer
 *  lpSeries [O] Array for each run found
 *  ulCount  [I] Number of runs to find
 *  bLongest [I] Whether to find the very longest runs or not
 *
 * RETURNS
 *  The number of set runs found.
 */
ULONG WINAPI RtlFindSetRuns(PCRTL_BITMAP lpBits, PRTL_BITMAP_RUN lpSeries,
                            ULONG ulCount, BOOLEAN bLongest)
{
  TRACE("(%p,%p,%lu,%d)\n", lpBits, lpSeries, ulCount, bLongest);

  return NTDLL_FindRuns(lpBits, lpSeries, ulCount, bLongest, NTDLL_FindSetRun);
}

/*************************************************************************
 * RtlFindClearRuns	[NTDLL.@]
 *
 * Find a series of clear runs in a bitmap.
 *
 * PARAMS
 *  lpBits   [I] Bitmap pointer
 *  ulSeries [O] Array for each run found
 *  ulCount  [I] Number of runs to find
 *  bLongest [I] Whether to find the very longest runs or not
 *
 * RETURNS
 *  The number of clear runs found.
 */
ULONG WINAPI RtlFindClearRuns(PCRTL_BITMAP lpBits, PRTL_BITMAP_RUN lpSeries,
                              ULONG ulCount, BOOLEAN bLongest)
{
  TRACE("(%p,%p,%lu,%d)\n", lpBits, lpSeries, ulCount, bLongest);

  return NTDLL_FindRuns(lpBits, lpSeries, ulCount, bLongest, NTDLL_FindClearRun);
}

/*************************************************************************
 * RtlFindLongestRunSet	[NTDLL.@]
 *
 * Find the longest set run in a bitmap.
 *
 * PARAMS
 *  lpBits   [I] Bitmap pointer
 *  pulStart [O] Destination for start of run
 *
 * RETURNS
 *  The length of the run found, or 0 if no run is found.
 */
ULONG WINAPI RtlFindLongestRunSet(PCRTL_BITMAP lpBits, PULONG pulStart)
{
  RTL_BITMAP_RUN br;

  TRACE("(%p,%p)\n", lpBits, pulStart);

  if (RtlFindSetRuns(lpBits, &br, 1, TRUE) == 1)
  {
    if (pulStart)
      *pulStart = br.StartingIndex;
    return br.NumberOfBits;
  }
  return 0;
}

/*************************************************************************
 * RtlFindLongestRunClear	[NTDLL.@]
 *
 * Find the longest clear run in a bitmap.
 *
 * PARAMS
 *  lpBits   [I] Bitmap pointer
 *  pulStart [O] Destination for start of run
 *
 * RETURNS
 *  The length of the run found, or 0 if no run is found.
 */
ULONG WINAPI RtlFindLongestRunClear(PCRTL_BITMAP lpBits, PULONG pulStart)
{
  RTL_BITMAP_RUN br;

  TRACE("(%p,%p)\n", lpBits, pulStart);

  if (RtlFindClearRuns(lpBits, &br, 1, TRUE) == 1)
  {
    if (pulStart)
      *pulStart = br.StartingIndex;
    return br.NumberOfBits;
  }
  return 0;
}

void WINAPI RtlSetBit( PRTL_BITMAP lpBits, ULONG ulBit )
{
    if (lpBits && lpBits->Buffer && ulBit < lpBits->SizeOfBitMap)
        lpBits->Buffer[ulBit >> 5] |= 1u << (ulBit & 31);
}

void WINAPI RtlClearBit( PRTL_BITMAP lpBits, ULONG ulBit )
{
    if (lpBits && lpBits->Buffer && ulBit < lpBits->SizeOfBitMap)
        lpBits->Buffer[ulBit >> 5] &= ~(1u << (ulBit & 31));
}

BOOLEAN WINAPI RtlTestBit( PCRTL_BITMAP lpBits, ULONG ulBit )
{
    if (!lpBits || !lpBits->Buffer || ulBit >= lpBits->SizeOfBitMap) return FALSE;
    return (lpBits->Buffer[ulBit >> 5] & (1u << (ulBit & 31))) != 0;
}

void WINAPI RtlCopyBitMap( PCRTL_BITMAP src, PRTL_BITMAP dst, ULONG target_offset )
{
    ULONG i, count;

    if (!src || !dst || target_offset >= dst->SizeOfBitMap) return;
    count = min( src->SizeOfBitMap, dst->SizeOfBitMap - target_offset );
    for (i = 0; i < count; i++)
    {
        if (RtlTestBit( src, i )) RtlSetBit( dst, target_offset + i );
        else RtlClearBit( dst, target_offset + i );
    }
}

void WINAPI RtlExtractBitMap( PCRTL_BITMAP src, PRTL_BITMAP dst, ULONG target_offset, ULONG count )
{
    ULONG i;

    if (!src || !dst || target_offset >= src->SizeOfBitMap) return;
    if (count > src->SizeOfBitMap - target_offset) count = src->SizeOfBitMap - target_offset;
    if (count > dst->SizeOfBitMap) count = dst->SizeOfBitMap;
    for (i = 0; i < count; i++)
    {
        if (RtlTestBit( src, target_offset + i )) RtlSetBit( dst, i );
        else RtlClearBit( dst, i );
    }
}

void WINAPI RtlInterlockedSetBitRun( PRTL_BITMAP lpBits, ULONG start, ULONG count )
{
    ULONG i;
    if (!lpBits || !lpBits->Buffer) return;
    for (i = 0; i < count && start + i < lpBits->SizeOfBitMap; i++)
        InterlockedOr( (LONG *)&lpBits->Buffer[(start + i) >> 5], 1u << ((start + i) & 31) );
}

void WINAPI RtlInterlockedClearBitRun( PRTL_BITMAP lpBits, ULONG start, ULONG count )
{
    ULONG i;
    if (!lpBits || !lpBits->Buffer) return;
    for (i = 0; i < count && start + i < lpBits->SizeOfBitMap; i++)
        InterlockedAnd( (LONG *)&lpBits->Buffer[(start + i) >> 5], ~(1u << ((start + i) & 31)) );
}

ULONG WINAPI RtlNumberOfSetBitsInRange( PCRTL_BITMAP lpBits, ULONG start, ULONG count )
{
    ULONG i, total = 0;
    if (!lpBits || !lpBits->Buffer || start >= lpBits->SizeOfBitMap) return 0;
    if (count > lpBits->SizeOfBitMap - start) count = lpBits->SizeOfBitMap - start;
    for (i = 0; i < count; i++)
        if (RtlTestBit( lpBits, start + i )) total++;
    return total;
}

ULONG WINAPI RtlNumberOfClearBitsInRange( PCRTL_BITMAP lpBits, ULONG start, ULONG count )
{
    ULONG eff_count;
    if (!lpBits || !lpBits->Buffer || start >= lpBits->SizeOfBitMap) return 0;
    eff_count = min( count, lpBits->SizeOfBitMap - start );
    return eff_count - RtlNumberOfSetBitsInRange( lpBits, start, eff_count );
}

SIZE_T WINAPI RtlNumberOfSetBitsUlongPtr( ULONG_PTR target )
{
    SIZE_T count = 0;
    while (target)
    {
        target &= target - 1;
        count++;
    }
    return count;
}

#ifdef _WIN64
typedef struct _RTL_BITMAP_EX_LOCAL
{
    ULONG64 SizeOfBitMap;
    PULONG64 Buffer;
} RTL_BITMAP_EX_LOCAL;

void WINAPI RtlInitializeBitMapEx( void *bmp_ptr, PULONG64 buffer, ULONG64 size )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    if (!bmp) return;
    bmp->SizeOfBitMap = size;
    bmp->Buffer = buffer;
}

BOOLEAN WINAPI RtlTestBitEx( const void *bmp_ptr, ULONG64 idx )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    if (!bmp || !bmp->Buffer || idx >= bmp->SizeOfBitMap) return FALSE;
    return (bmp->Buffer[idx >> 6] & (1ULL << (idx & 63))) != 0;
}

void WINAPI RtlSetBitEx( void *bmp_ptr, ULONG64 idx )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    if (bmp && bmp->Buffer && idx < bmp->SizeOfBitMap)
        bmp->Buffer[idx >> 6] |= 1ULL << (idx & 63);
}

void WINAPI RtlClearBitEx( void *bmp_ptr, ULONG64 idx )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    if (bmp && bmp->Buffer && idx < bmp->SizeOfBitMap)
        bmp->Buffer[idx >> 6] &= ~(1ULL << (idx & 63));
}

void WINAPI RtlSetAllBitsEx( void *bmp_ptr )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 qwords;
    if (!bmp || !bmp->Buffer) return;
    qwords = (bmp->SizeOfBitMap + 63) >> 6;
    memset( bmp->Buffer, 0xff, (SIZE_T)(qwords * sizeof(ULONG64)) );
}

void WINAPI RtlClearAllBitsEx( void *bmp_ptr )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 qwords;
    if (!bmp || !bmp->Buffer) return;
    qwords = (bmp->SizeOfBitMap + 63) >> 6;
    memset( bmp->Buffer, 0, (SIZE_T)(qwords * sizeof(ULONG64)) );
}

void WINAPI RtlSetBitsEx( void *bmp_ptr, ULONG64 start, ULONG64 count )
{
    ULONG64 i;
    for (i = 0; i < count; i++) RtlSetBitEx( bmp_ptr, start + i );
}

void WINAPI RtlClearBitsEx( void *bmp_ptr, ULONG64 start, ULONG64 count )
{
    ULONG64 i;
    for (i = 0; i < count; i++) RtlClearBitEx( bmp_ptr, start + i );
}

BOOLEAN WINAPI RtlAreBitsClearEx( const void *bmp_ptr, ULONG64 start, ULONG64 count )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 i;
    if (!bmp || !bmp->Buffer || !count || start >= bmp->SizeOfBitMap || count > bmp->SizeOfBitMap - start)
        return FALSE;
    for (i = 0; i < count; i++)
        if (RtlTestBitEx( bmp, start + i )) return FALSE;
    return TRUE;
}

void WINAPI RtlInterlockedClearBitRunEx( void *bmp_ptr, ULONG64 start, ULONG64 count )
{
    RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 i;
    if (!bmp || !bmp->Buffer) return;
    for (i = 0; i < count && start + i < bmp->SizeOfBitMap; i++)
        InterlockedAnd64( (LONG64 *)&bmp->Buffer[(start + i) >> 6], ~(1ULL << ((start + i) & 63)) );
}

ULONG64 WINAPI RtlNumberOfSetBitsEx( const void *bmp_ptr )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 i, total = 0;
    if (!bmp || !bmp->Buffer) return 0;
    for (i = 0; i < bmp->SizeOfBitMap; i++)
        if (RtlTestBitEx( bmp, i )) total++;
    return total;
}

ULONG64 WINAPI RtlNumberOfClearBitsEx( const void *bmp_ptr )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    if (!bmp || !bmp->Buffer) return 0;
    return bmp->SizeOfBitMap - RtlNumberOfSetBitsEx( bmp );
}

ULONG64 WINAPI RtlFindClearBitsEx( const void *bmp_ptr, ULONG64 count, ULONG64 hint )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 i, run = 0;
    if (!bmp || !bmp->Buffer || !count || count > bmp->SizeOfBitMap) return ~0ULL;
    if (hint >= bmp->SizeOfBitMap) hint = 0;
    for (i = hint; i < bmp->SizeOfBitMap; i++)
    {
        if (!RtlTestBitEx( bmp, i )) { if (++run == count) return i + 1 - count; }
        else run = 0;
    }
    run = 0;
    for (i = 0; i < hint && i < bmp->SizeOfBitMap; i++)
    {
        if (!RtlTestBitEx( bmp, i )) { if (++run == count) return i + 1 - count; }
        else run = 0;
    }
    return ~0ULL;
}

ULONG64 WINAPI RtlFindClearBitsAndSetEx( void *bmp_ptr, ULONG64 count, ULONG64 hint )
{
    ULONG64 idx = RtlFindClearBitsEx( bmp_ptr, count, hint );
    if (idx != ~0ULL) RtlSetBitsEx( bmp_ptr, idx, count );
    return idx;
}

ULONG64 WINAPI RtlFindSetBitsEx( const void *bmp_ptr, ULONG64 count, ULONG64 hint )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 i, run = 0;
    if (!bmp || !bmp->Buffer || !count || count > bmp->SizeOfBitMap) return ~0ULL;
    if (hint >= bmp->SizeOfBitMap) hint = 0;
    for (i = hint; i < bmp->SizeOfBitMap; i++)
    {
        if (RtlTestBitEx( bmp, i )) { if (++run == count) return i + 1 - count; }
        else run = 0;
    }
    return ~0ULL;
}

ULONG64 WINAPI RtlFindSetBitsAndClearEx( void *bmp_ptr, ULONG64 count, ULONG64 hint )
{
    ULONG64 idx = RtlFindSetBitsEx( bmp_ptr, count, hint );
    if (idx != ~0ULL) RtlClearBitsEx( bmp_ptr, idx, count );
    return idx;
}

ULONG64 WINAPI RtlLengthCurrentClearRunForwardEx( const void *bmp_ptr, ULONG64 start, ULONG64 *end_out )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 len = 0;
    if (!bmp || !bmp->Buffer) return 0;
    while (start + len < bmp->SizeOfBitMap && !RtlTestBitEx( bmp, start + len )) len++;
    if (end_out) *end_out = start + len;
    return len;
}

ULONG64 WINAPI RtlLengthCurrentClearRunBackwardEx( const void *bmp_ptr, ULONG64 start, ULONG64 *start_out )
{
    const RTL_BITMAP_EX_LOCAL *bmp = bmp_ptr;
    ULONG64 len = 0;
    if (!bmp || !bmp->Buffer || start >= bmp->SizeOfBitMap) return 0;
    while (!RtlTestBitEx( bmp, start - len ))
    {
        len++;
        if (len > start) break;
    }
    if (start_out) *start_out = start + 1 - len;
    return len;
}
#endif
