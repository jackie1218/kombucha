/*
 * XPS Print API (xpsprint.dll)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(xpsprint);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI StartXpsPrintJob(LPCWSTR printer_name, LPCWSTR job_name,
        LPCWSTR output_file_name, HANDLE progress_event, HANDLE completion_event,
        UINT8 *printable_pages_on, UINT32 printable_pages_on_count,
        void **xps_print_job, void **document_stream, void **print_ticket_stream)
{
    FIXME("(%s, %s, %s, %p, %p, %p, %u, %p, %p, %p) stub\n",
            debugstr_w(printer_name), debugstr_w(job_name), debugstr_w(output_file_name),
            progress_event, completion_event, printable_pages_on, printable_pages_on_count,
            xps_print_job, document_stream, print_ticket_stream);

    if (xps_print_job) *xps_print_job = NULL;
    if (document_stream) *document_stream = NULL;
    if (print_ticket_stream) *print_ticket_stream = NULL;

    if (!printer_name || !xps_print_job || !document_stream)
        return E_POINTER;

    return E_NOTIMPL;
}

HRESULT WINAPI StartXpsPrintJob1(LPCWSTR printer_name, LPCWSTR job_name,
        LPCWSTR output_file_name, HANDLE progress_event, HANDLE completion_event,
        void **xps_print_job, void **print_content_receiver)
{
    FIXME("(%s, %s, %s, %p, %p, %p, %p) stub\n",
            debugstr_w(printer_name), debugstr_w(job_name), debugstr_w(output_file_name),
            progress_event, completion_event, xps_print_job, print_content_receiver);

    if (xps_print_job) *xps_print_job = NULL;
    if (print_content_receiver) *print_content_receiver = NULL;

    if (!printer_name || !xps_print_job || !print_content_receiver)
        return E_POINTER;

    return E_NOTIMPL;
}
