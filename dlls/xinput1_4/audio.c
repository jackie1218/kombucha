/*
 * XInput audio device ID helpers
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "xinput.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(xinput);

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetAudioDeviceIds(DWORD index, LPWSTR render_id,
        UINT *render_count, LPWSTR capture_id, UINT *capture_count)
{
    XINPUT_STATE state;
    DWORD ret;

    TRACE("index %lu, render_id %p, render_count %p, capture_id %p, capture_count %p.\n",
            index, render_id, render_count, capture_id, capture_count);

    if (index >= XUSER_MAX_COUNT)
        return ERROR_DEVICE_NOT_CONNECTED;

    if ((render_id && !render_count) || (capture_id && !capture_count))
        return ERROR_BAD_ARGUMENTS;

    ret = XInputGetState(index, &state);
    if (ret != ERROR_SUCCESS)
        return ERROR_DEVICE_NOT_CONNECTED;

    if (render_count)
    {
        if (render_id && *render_count > 0)
            render_id[0] = 0;
        *render_count = 0;
    }
    if (capture_count)
    {
        if (capture_id && *capture_count > 0)
            capture_id[0] = 0;
        *capture_count = 0;
    }
    return ERROR_SUCCESS;
}
