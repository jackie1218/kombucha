/*
 * Active Directory Topology Generator Library (w32topl.dll)
 * Replication Schedule and Schedule Cache implementation
 *
 * Copyright 2026 Kombucha Contributors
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

#include "w32topl_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(w32topl);

#define SCHEDULE_MAGIC       0x53434844u
#define SCHEDULE_CACHE_MAGIC 0x53434143u

static PTOPL_SCHEDULE_STRUCT schedule_cache_find_or_add(PTOPL_SCHEDULE_CACHE_STRUCT cache,
                                                        const BYTE data[SCHEDULE_DATA_ENTRIES])
{
    PTOPL_SCHEDULE_STRUCT cur, sched;
    BYTE normalized[SCHEDULE_DATA_ENTRIES];
    DWORD i;

    for (i = 0; i < SCHEDULE_DATA_ENTRIES; i++)
        normalized[i] = data[i] & 0x0f;

    for (cur = cache->head; cur; cur = cur->next)
    {
        if (!memcmp(cur->data, normalized, SCHEDULE_DATA_ENTRIES))
        {
            cur->ref_count++;
            return cur;
        }
    }

    sched = topl_calloc(sizeof(*sched));
    if (!sched) return NULL;
    sched->magic = SCHEDULE_MAGIC;
    sched->ref_count = 1;
    memcpy(sched->data, normalized, SCHEDULE_DATA_ENTRIES);
    sched->next = cache->head;
    cache->head = sched;
    cache->num_entries++;
    return sched;
}

TOPL_SCHEDULE_CACHE WINAPI ToplScheduleCacheCreate(void)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache;
    BYTE all_on[SCHEDULE_DATA_ENTRIES];

    cache = topl_calloc(sizeof(*cache));
    TRACE("() -> %p\n", cache);
    if (!cache) return NULL;

    cache->magic = SCHEDULE_CACHE_MAGIC;
    memset(all_on, 0x0f, sizeof(all_on));
    cache->always_sched = schedule_cache_find_or_add(cache, all_on);
    if (!cache->always_sched)
    {
        topl_free(cache);
        return NULL;
    }
    return cache;
}

void WINAPI ToplScheduleCacheDestroy(TOPL_SCHEDULE_CACHE cache_arg)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    PTOPL_SCHEDULE_STRUCT cur, next;

    TRACE("(%p)\n", cache);
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return;

    cur = cache->head;
    while (cur)
    {
        next = cur->next;
        topl_free(cur->export_buf);
        topl_free(cur);
        cur = next;
    }
    cache->magic = 0;
    topl_free(cache);
}

TOPL_SCHEDULE WINAPI ToplGetAlwaysSchedule(TOPL_SCHEDULE_CACHE cache_arg)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return NULL;
    return cache->always_sched;
}

BOOLEAN WINAPI ToplPScheduleValid(PSCHEDULE psched)
{
    DWORD i;
    BOOL found_interval = FALSE;

    TRACE("(%p)\n", psched);
    if (!psched) return FALSE;
    if (psched->NumberOfSchedules == 0) return FALSE;
    if (psched->Size < sizeof(SCHEDULE) + (psched->NumberOfSchedules - 1) * sizeof(SCHEDULE_HEADER))
        return FALSE;

    for (i = 0; i < psched->NumberOfSchedules; i++)
    {
        if (psched->Schedules[i].Type == SCHEDULE_INTERVAL)
        {
            ULONG off = psched->Schedules[i].Offset;
            if (off < sizeof(SCHEDULE) + (psched->NumberOfSchedules - 1) * sizeof(SCHEDULE_HEADER))
                return FALSE;
            if (off + SCHEDULE_DATA_ENTRIES > psched->Size)
                return FALSE;
            found_interval = TRUE;
        }
    }
    return found_interval ? TRUE : FALSE;
}

BOOLEAN WINAPI ToplScheduleValid(TOPL_SCHEDULE sched_arg)
{
    PTOPL_SCHEDULE_STRUCT sched = sched_arg;
    if (!sched || sched->magic != SCHEDULE_MAGIC) return FALSE;
    return TRUE;
}

TOPL_SCHEDULE WINAPI ToplScheduleImport(TOPL_SCHEDULE_CACHE cache_arg, PSCHEDULE ext_sched)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    DWORD i;

    TRACE("(%p, %p)\n", cache, ext_sched);
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return NULL;
    if (!ext_sched) return cache->always_sched;
    if (!ToplPScheduleValid(ext_sched)) return NULL;

    for (i = 0; i < ext_sched->NumberOfSchedules; i++)
    {
        if (ext_sched->Schedules[i].Type == SCHEDULE_INTERVAL)
        {
            const BYTE *raw = (const BYTE *)ext_sched + ext_sched->Schedules[i].Offset;
            return schedule_cache_find_or_add(cache, raw);
        }
    }
    return cache->always_sched;
}

PSCHEDULE WINAPI ToplScheduleExportReadonly(TOPL_SCHEDULE_CACHE cache_arg, TOPL_SCHEDULE sched_arg)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    PTOPL_SCHEDULE_STRUCT sched = sched_arg;
    DWORD total_size = sizeof(SCHEDULE) + SCHEDULE_DATA_ENTRIES;

    TRACE("(%p, %p)\n", cache, sched);
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return NULL;
    if (!sched) sched = cache->always_sched;
    if (!ToplScheduleValid(sched)) return NULL;

    if (!sched->export_buf)
    {
        PSCHEDULE buf = topl_calloc(total_size);
        if (!buf) return NULL;
        buf->Size = total_size;
        buf->Bandwidth = 0;
        buf->NumberOfSchedules = 1;
        buf->Schedules[0].Type = SCHEDULE_INTERVAL;
        buf->Schedules[0].Offset = sizeof(SCHEDULE);
        memcpy((BYTE *)buf + sizeof(SCHEDULE), sched->data, SCHEDULE_DATA_ENTRIES);
        sched->export_buf = buf;
    }
    return sched->export_buf;
}

TOPL_SCHEDULE WINAPI ToplScheduleCreate(TOPL_SCHEDULE_CACHE cache_arg, DWORD interval_minutes,
                                        TOPL_SCHEDULE template_arg, DWORD staggering_num)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    PTOPL_SCHEDULE_STRUCT tmpl = template_arg;
    BYTE out_data[SCHEDULE_DATA_ENTRIES];
    DWORD interval_slots, start_slot, slot;

    TRACE("(%p, %lu, %p, %lu)\n", cache, interval_minutes, tmpl, staggering_num);
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return NULL;

    if (!tmpl) tmpl = cache->always_sched;
    if (!ToplScheduleValid(tmpl)) return NULL;

    if (interval_minutes == 0 || interval_minutes <= SCHEDULE_MINUTES_PER_SLOT)
        return schedule_cache_find_or_add(cache, tmpl->data);

    interval_slots = (interval_minutes + SCHEDULE_MINUTES_PER_SLOT - 1) / SCHEDULE_MINUTES_PER_SLOT;
    if (interval_slots > SCHEDULE_TOTAL_SLOTS)
        interval_slots = SCHEDULE_TOTAL_SLOTS;

    memset(out_data, 0, sizeof(out_data));
    start_slot = staggering_num % interval_slots;

    for (slot = start_slot; slot < SCHEDULE_TOTAL_SLOTS; slot += interval_slots)
    {
        DWORD byte_idx = slot / SCHEDULE_SLOTS_PER_HOUR;
        DWORD bit_idx = slot % SCHEDULE_SLOTS_PER_HOUR;
        if (tmpl->data[byte_idx] & (1u << bit_idx))
            out_data[byte_idx] |= (BYTE)(1u << bit_idx);
    }

    return schedule_cache_find_or_add(cache, out_data);
}

TOPL_SCHEDULE WINAPI ToplScheduleMerge(TOPL_SCHEDULE_CACHE cache_arg, TOPL_SCHEDULE s1_arg,
                                       TOPL_SCHEDULE s2_arg, BOOLEAN *is_never)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    PTOPL_SCHEDULE_STRUCT s1 = s1_arg;
    PTOPL_SCHEDULE_STRUCT s2 = s2_arg;
    BYTE merged[SCHEDULE_DATA_ENTRIES];
    DWORD i;
    BOOLEAN any_set = FALSE;

    TRACE("(%p, %p, %p, %p)\n", cache, s1, s2, is_never);
    if (is_never) *is_never = FALSE;
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return NULL;

    if (!s1) s1 = cache->always_sched;
    if (!s2) s2 = cache->always_sched;
    if (!ToplScheduleValid(s1) || !ToplScheduleValid(s2)) return NULL;

    for (i = 0; i < SCHEDULE_DATA_ENTRIES; i++)
    {
        merged[i] = (s1->data[i] & s2->data[i]) & 0x0f;
        if (merged[i]) any_set = TRUE;
    }

    if (is_never) *is_never = any_set ? FALSE : TRUE;
    return schedule_cache_find_or_add(cache, merged);
}

DWORD WINAPI ToplScheduleNumEntries(TOPL_SCHEDULE_CACHE cache_arg)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return 0;
    return cache->num_entries;
}

BOOLEAN WINAPI ToplScheduleIsEqual(TOPL_SCHEDULE_CACHE cache_arg, TOPL_SCHEDULE s1_arg,
                                   TOPL_SCHEDULE s2_arg)
{
    PTOPL_SCHEDULE_CACHE_STRUCT cache = cache_arg;
    PTOPL_SCHEDULE_STRUCT s1 = s1_arg;
    PTOPL_SCHEDULE_STRUCT s2 = s2_arg;

    if (!cache || cache->magic != SCHEDULE_CACHE_MAGIC) return FALSE;
    if (!s1) s1 = cache->always_sched;
    if (!s2) s2 = cache->always_sched;
    if (!ToplScheduleValid(s1) || !ToplScheduleValid(s2)) return FALSE;
    if (s1 == s2) return TRUE;
    return memcmp(s1->data, s2->data, SCHEDULE_DATA_ENTRIES) == 0 ? TRUE : FALSE;
}

DWORD WINAPI ToplScheduleDuration(TOPL_SCHEDULE sched_arg)
{
    PTOPL_SCHEDULE_STRUCT sched = sched_arg;
    DWORD i, b, slots = 0;

    if (!sched)
        return SCHEDULE_TOTAL_SLOTS * SCHEDULE_MINUTES_PER_SLOT;
    if (!ToplScheduleValid(sched)) return 0;

    for (i = 0; i < SCHEDULE_DATA_ENTRIES; i++)
    {
        BYTE v = sched->data[i] & 0x0f;
        for (b = 0; b < SCHEDULE_SLOTS_PER_HOUR; b++)
        {
            if (v & (1u << b)) slots++;
        }
    }
    return slots * SCHEDULE_MINUTES_PER_SLOT;
}

DWORD WINAPI ToplScheduleMaxUnavailable(TOPL_SCHEDULE sched_arg)
{
    PTOPL_SCHEDULE_STRUCT sched = sched_arg;
    DWORD slot, cur_run = 0, max_run = 0;

    if (!sched) return 0;
    if (!ToplScheduleValid(sched)) return 0;

    /* Scan twice around the weekly ring to handle wrap-around runs */
    for (slot = 0; slot < SCHEDULE_TOTAL_SLOTS * 2; slot++)
    {
        DWORD s = slot % SCHEDULE_TOTAL_SLOTS;
        BYTE v = sched->data[s / SCHEDULE_SLOTS_PER_HOUR];
        if (v & (1u << (s % SCHEDULE_SLOTS_PER_HOUR)))
        {
            cur_run = 0;
        }
        else
        {
            cur_run++;
            if (cur_run > max_run) max_run = cur_run;
            if (max_run >= SCHEDULE_TOTAL_SLOTS)
            {
                max_run = SCHEDULE_TOTAL_SLOTS;
                break;
            }
        }
    }
    return max_run * SCHEDULE_MINUTES_PER_SLOT;
}
