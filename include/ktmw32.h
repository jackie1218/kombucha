/*
 * Kernel Transaction Manager (KTM) Win32 API
 *
 * Copyright 2026 Wine contributors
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

#ifndef _KTMW32_
#define _KTMW32_

#include <ktmtypes.h>

#ifdef __cplusplus
extern "C" {
#endif

HANDLE WINAPI CreateTransaction(LPSECURITY_ATTRIBUTES lpTransactionAttributes, LPGUID UOW,
                                DWORD CreateOptions, DWORD IsolationLevel, DWORD IsolationFlags,
                                DWORD Timeout, LPWSTR Description);
HANDLE WINAPI OpenTransaction(DWORD dwDesiredAccess, LPGUID TransactionId);
BOOL   WINAPI CommitTransaction(HANDLE TransactionHandle);
BOOL   WINAPI CommitTransactionAsync(HANDLE TransactionHandle);
BOOL   WINAPI RollbackTransaction(HANDLE TransactionHandle);
BOOL   WINAPI RollbackTransactionAsync(HANDLE TransactionHandle);
BOOL   WINAPI GetTransactionId(HANDLE TransactionHandle, LPGUID TransactionId);
BOOL   WINAPI GetTransactionInformation(HANDLE TransactionHandle, PDWORD Outcome,
                                        PDWORD IsolationLevel, PDWORD IsolationFlags,
                                        PDWORD Timeout, DWORD BufferLength, LPWSTR Description);
BOOL   WINAPI SetTransactionInformation(HANDLE TransactionHandle, DWORD IsolationLevel,
                                        DWORD IsolationFlags, DWORD Timeout, LPWSTR Description);

HANDLE WINAPI CreateTransactionManager(LPSECURITY_ATTRIBUTES lpTransactionAttributes,
                                       LPWSTR LogFileName, ULONG CreateOptions, ULONG CommitStrength);
HANDLE WINAPI OpenTransactionManager(LPWSTR LogFileName, ACCESS_MASK DesiredAccess, ULONG OpenOptions);
HANDLE WINAPI OpenTransactionManagerById(LPGUID TransactionManagerId, ACCESS_MASK DesiredAccess,
                                         ULONG OpenOptions);
BOOL   WINAPI RenameTransactionManager(LPWSTR LogFileName, LPGUID ExistingTransactionManagerGuid);
BOOL   WINAPI RollforwardTransactionManager(HANDLE TransactionManagerHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI RecoverTransactionManager(HANDLE TransactionManagerHandle);
BOOL   WINAPI GetCurrentClockTransactionManager(HANDLE TransactionManagerHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI GetTransactionManagerId(HANDLE TransactionManagerHandle, LPGUID TransactionManagerId);

HANDLE WINAPI CreateResourceManager(LPSECURITY_ATTRIBUTES lpResourceManagerAttributes,
                                    LPGUID ResourceManagerId, DWORD CreateOptions,
                                    HANDLE TmHandle, LPWSTR Description);
HANDLE WINAPI OpenResourceManager(DWORD dwDesiredAccess, HANDLE TmHandle, LPGUID ResourceManagerId);
BOOL   WINAPI RecoverResourceManager(HANDLE ResourceManagerHandle);
BOOL   WINAPI GetNotificationResourceManager(HANDLE ResourceManagerHandle,
                                             PTRANSACTION_NOTIFICATION TransactionNotification,
                                             ULONG NotificationLength, DWORD dwMilliseconds,
                                             PULONG ReturnLength);
BOOL   WINAPI GetNotificationResourceManagerAsync(HANDLE ResourceManagerHandle,
                                                  PTRANSACTION_NOTIFICATION TransactionNotification,
                                                  ULONG TransactionNotificationLength,
                                                  PULONG ReturnLength, LPOVERLAPPED lpOverlapped);
BOOL   WINAPI SetResourceManagerCompletionPort(HANDLE ResourceManagerHandle,
                                               HANDLE IoCompletionPortHandle, ULONG_PTR CompletionKey);

HANDLE WINAPI CreateEnlistment(LPSECURITY_ATTRIBUTES lpEnlistmentAttributes,
                               HANDLE ResourceManagerHandle, HANDLE TransactionHandle,
                               NOTIFICATION_MASK NotificationMask, DWORD CreateOptions,
                               PVOID EnlistmentKey);
HANDLE WINAPI OpenEnlistment(DWORD dwDesiredAccess, HANDLE ResourceManagerHandle, LPGUID EnlistmentId);
BOOL   WINAPI RecoverEnlistment(HANDLE EnlistmentHandle, PVOID EnlistmentKey);
BOOL   WINAPI GetEnlistmentRecoveryInformation(HANDLE EnlistmentHandle, ULONG BufferSize,
                                               PVOID Buffer, PULONG BufferUsed);
BOOL   WINAPI GetEnlistmentId(HANDLE EnlistmentHandle, LPGUID EnlistmentId);
BOOL   WINAPI SetEnlistmentRecoveryInformation(HANDLE EnlistmentHandle, ULONG BufferSize, PVOID Buffer);
BOOL   WINAPI PrePrepareEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI PrepareEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI CommitEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI RollbackEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI PrePrepareComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI PrepareComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI CommitComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI ReadOnlyEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI RollbackComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);
BOOL   WINAPI SinglePhaseReject(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock);

#ifdef __cplusplus
}
#endif

#endif /* _KTMW32_ */
