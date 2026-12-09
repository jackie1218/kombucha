/*
 * Kernel Transaction Manager (KTM) types and constants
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

#ifndef _KTMTYPES_
#define _KTMTYPES_

#ifdef __cplusplus
extern "C" {
#endif

typedef GUID UOW, *PUOW;
typedef GUID CRM_PROTOCOL_ID, *PCRM_PROTOCOL_ID;
typedef ULONG NOTIFICATION_MASK;
typedef ULONG SAVEPOINT_ID, *PSAVEPOINT_ID;

#define MAX_TRANSACTION_DESCRIPTION_LENGTH      64
#define MAX_RESOURCEMANAGER_DESCRIPTION_LENGTH  64

/* TransactionManager creation/open options */
#define TRANSACTION_MANAGER_VOLATILE              0x00000001
#define TRANSACTION_MANAGER_COMMIT_DEFAULT        0x00000000
#define TRANSACTION_MANAGER_COMMIT_SYSTEM_VOLUME  0x00000002
#define TRANSACTION_MANAGER_COMMIT_SYSTEM_HIVES   0x00000004
#define TRANSACTION_MANAGER_COMMIT_LOWEST         0x00000008
#define TRANSACTION_MANAGER_CORRUPT_FOR_RECOVERY  0x00000010
#define TRANSACTION_MANAGER_CORRUPT_FOR_PROGRESS  0x00000020
#define TRANSACTION_MANAGER_MAXIMUM_OPTION        0x0000003F

/* Transaction creation options */
#define TRANSACTION_DO_NOT_PROMOTE                0x00000001
#define TRANSACTION_MAXIMUM_OPTION                0x00000001

/* ResourceManager creation options */
#define RESOURCE_MANAGER_VOLATILE                 0x00000001
#define RESOURCE_MANAGER_COMMUNICATION            0x00000002
#define RESOURCE_MANAGER_MAXIMUM_OPTION           0x00000003

/* CRM Protocol registration options */
#define CRM_PROTOCOL_EXPLICIT_MARSHAL_ONLY        0x00000001
#define CRM_PROTOCOL_DYNAMIC_MARSHAL_INFO         0x00000002
#define CRM_PROTOCOL_MAXIMUM_OPTION               0x00000003

/* Enlistment creation options */
#define ENLISTMENT_SUPERIOR                       0x00000001
#define ENLISTMENT_MAXIMUM_OPTION                 0x00000001

/* TransactionManager access masks */
#define TRANSACTIONMANAGER_QUERY_INFORMATION      0x0001
#define TRANSACTIONMANAGER_SET_INFORMATION        0x0002
#define TRANSACTIONMANAGER_RECOVER                0x0004
#define TRANSACTIONMANAGER_RENAME                 0x0008
#define TRANSACTIONMANAGER_CREATE_RM              0x0010
#define TRANSACTIONMANAGER_BIND_TRANSACTION       0x0020
#define TRANSACTIONMANAGER_GENERIC_READ           (STANDARD_RIGHTS_READ | TRANSACTIONMANAGER_QUERY_INFORMATION)
#define TRANSACTIONMANAGER_GENERIC_WRITE          (STANDARD_RIGHTS_WRITE | TRANSACTIONMANAGER_SET_INFORMATION | \
                                                   TRANSACTIONMANAGER_RECOVER | TRANSACTIONMANAGER_RENAME | \
                                                   TRANSACTIONMANAGER_CREATE_RM)
#define TRANSACTIONMANAGER_GENERIC_EXECUTE        (STANDARD_RIGHTS_EXECUTE)
#define TRANSACTIONMANAGER_ALL_ACCESS             (STANDARD_RIGHTS_REQUIRED | \
                                                   TRANSACTIONMANAGER_QUERY_INFORMATION | \
                                                   TRANSACTIONMANAGER_SET_INFORMATION | \
                                                   TRANSACTIONMANAGER_RECOVER | \
                                                   TRANSACTIONMANAGER_RENAME | \
                                                   TRANSACTIONMANAGER_CREATE_RM | \
                                                   TRANSACTIONMANAGER_BIND_TRANSACTION)

/* Transaction access masks */
#define TRANSACTION_QUERY_INFORMATION             0x0001
#define TRANSACTION_SET_INFORMATION               0x0002
#define TRANSACTION_ENLIST                        0x0004
#define TRANSACTION_COMMIT                        0x0008
#define TRANSACTION_ROLLBACK                      0x0010
#define TRANSACTION_PROPAGATE                     0x0020
#define TRANSACTION_RIGHT_RESERVED1               0x0040
#define TRANSACTION_GENERIC_READ                  (STANDARD_RIGHTS_READ | TRANSACTION_QUERY_INFORMATION | SYNCHRONIZE)
#define TRANSACTION_GENERIC_WRITE                 (STANDARD_RIGHTS_WRITE | TRANSACTION_SET_INFORMATION | \
                                                   TRANSACTION_COMMIT | TRANSACTION_ENLIST | \
                                                   TRANSACTION_ROLLBACK | TRANSACTION_PROPAGATE | SYNCHRONIZE)
#define TRANSACTION_GENERIC_EXECUTE               (STANDARD_RIGHTS_EXECUTE | TRANSACTION_COMMIT | \
                                                   TRANSACTION_ROLLBACK | SYNCHRONIZE)
#define TRANSACTION_ALL_ACCESS                    (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | \
                                                   TRANSACTION_QUERY_INFORMATION | \
                                                   TRANSACTION_SET_INFORMATION | \
                                                   TRANSACTION_ENLIST | \
                                                   TRANSACTION_COMMIT | \
                                                   TRANSACTION_ROLLBACK | \
                                                   TRANSACTION_PROPAGATE)
#define TRANSACTION_RESOURCE_MANAGER_RIGHTS       (TRANSACTION_GENERIC_READ | \
                                                   STANDARD_RIGHTS_WRITE | \
                                                   TRANSACTION_SET_INFORMATION | \
                                                   TRANSACTION_ENLIST | \
                                                   TRANSACTION_ROLLBACK | \
                                                   TRANSACTION_PROPAGATE | \
                                                   SYNCHRONIZE)

/* ResourceManager access masks */
#define RESOURCEMANAGER_QUERY_INFORMATION         0x0001
#define RESOURCEMANAGER_SET_INFORMATION           0x0002
#define RESOURCEMANAGER_RECOVER                   0x0004
#define RESOURCEMANAGER_ENLIST                    0x0008
#define RESOURCEMANAGER_GET_NOTIFICATION          0x0010
#define RESOURCEMANAGER_REGISTER_PROTOCOL         0x0020
#define RESOURCEMANAGER_COMPLETE_PROPAGATION      0x0040
#define RESOURCEMANAGER_GENERIC_READ              (STANDARD_RIGHTS_READ | RESOURCEMANAGER_QUERY_INFORMATION | SYNCHRONIZE)
#define RESOURCEMANAGER_GENERIC_WRITE             (STANDARD_RIGHTS_WRITE | RESOURCEMANAGER_SET_INFORMATION | \
                                                   RESOURCEMANAGER_RECOVER | RESOURCEMANAGER_ENLIST | \
                                                   RESOURCEMANAGER_GET_NOTIFICATION | RESOURCEMANAGER_REGISTER_PROTOCOL | \
                                                   RESOURCEMANAGER_COMPLETE_PROPAGATION | SYNCHRONIZE)
#define RESOURCEMANAGER_GENERIC_EXECUTE           (STANDARD_RIGHTS_EXECUTE | RESOURCEMANAGER_RECOVER | \
                                                   RESOURCEMANAGER_ENLIST | RESOURCEMANAGER_GET_NOTIFICATION | \
                                                   RESOURCEMANAGER_COMPLETE_PROPAGATION | SYNCHRONIZE)
#define RESOURCEMANAGER_ALL_ACCESS                (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | \
                                                   RESOURCEMANAGER_QUERY_INFORMATION | \
                                                   RESOURCEMANAGER_SET_INFORMATION | \
                                                   RESOURCEMANAGER_RECOVER | \
                                                   RESOURCEMANAGER_ENLIST | \
                                                   RESOURCEMANAGER_GET_NOTIFICATION | \
                                                   RESOURCEMANAGER_REGISTER_PROTOCOL | \
                                                   RESOURCEMANAGER_COMPLETE_PROPAGATION)

/* Enlistment access masks */
#define ENLISTMENT_QUERY_INFORMATION              0x0001
#define ENLISTMENT_SET_INFORMATION                0x0002
#define ENLISTMENT_RECOVER                        0x0004
#define ENLISTMENT_SUBORDINATE_RIGHTS             0x0008
#define ENLISTMENT_SUPERIOR_RIGHTS                0x0010
#define ENLISTMENT_GENERIC_READ                   (STANDARD_RIGHTS_READ | ENLISTMENT_QUERY_INFORMATION)
#define ENLISTMENT_GENERIC_WRITE                  (STANDARD_RIGHTS_WRITE | ENLISTMENT_SET_INFORMATION | \
                                                   ENLISTMENT_RECOVER | ENLISTMENT_SUBORDINATE_RIGHTS | \
                                                   ENLISTMENT_SUPERIOR_RIGHTS)
#define ENLISTMENT_GENERIC_EXECUTE                (STANDARD_RIGHTS_EXECUTE | ENLISTMENT_RECOVER | \
                                                   ENLISTMENT_SUBORDINATE_RIGHTS | ENLISTMENT_SUPERIOR_RIGHTS)
#define ENLISTMENT_ALL_ACCESS                     (STANDARD_RIGHTS_REQUIRED | \
                                                   ENLISTMENT_QUERY_INFORMATION | \
                                                   ENLISTMENT_SET_INFORMATION | \
                                                   ENLISTMENT_RECOVER | \
                                                   ENLISTMENT_SUBORDINATE_RIGHTS | \
                                                   ENLISTMENT_SUPERIOR_RIGHTS)

/* Notification masks */
#define TRANSACTION_NOTIFY_MASK                   0x3FFFFFFF
#define TRANSACTION_NOTIFY_PREPREPARE             0x00000001
#define TRANSACTION_NOTIFY_PREPARE                0x00000002
#define TRANSACTION_NOTIFY_COMMIT                 0x00000004
#define TRANSACTION_NOTIFY_ROLLBACK               0x00000008
#define TRANSACTION_NOTIFY_PREPREPARE_COMPLETE    0x00000010
#define TRANSACTION_NOTIFY_PREPARE_COMPLETE       0x00000020
#define TRANSACTION_NOTIFY_COMMIT_COMPLETE        0x00000040
#define TRANSACTION_NOTIFY_ROLLBACK_COMPLETE      0x00000080
#define TRANSACTION_NOTIFY_RECOVER                0x00000100
#define TRANSACTION_NOTIFY_SINGLE_PHASE_COMMIT    0x00000200
#define TRANSACTION_NOTIFY_DELEGATE_COMMIT        0x00000400
#define TRANSACTION_NOTIFY_RECOVER_QUERY          0x00000800
#define TRANSACTION_NOTIFY_ENLIST_PREPREPARE      0x00001000
#define TRANSACTION_NOTIFY_LAST_RECOVER           0x00002000
#define TRANSACTION_NOTIFY_INDOUBT                0x00004000
#define TRANSACTION_NOTIFY_PROPAGATE_PULL         0x00008000
#define TRANSACTION_NOTIFY_PROPAGATE_PUSH         0x00010000
#define TRANSACTION_NOTIFY_MARSHAL                0x00020000
#define TRANSACTION_NOTIFY_ENLIST_MASK            0x00040000
#define TRANSACTION_NOTIFY_RM_DISCONNECTED        0x01000000
#define TRANSACTION_NOTIFY_TM_ONLINE              0x02000000
#define TRANSACTION_NOTIFY_COMMIT_REQUEST         0x04000000
#define TRANSACTION_NOTIFY_PROMOTE                0x08000000
#define TRANSACTION_NOTIFY_PROMOTE_NEW            0x10000000
#define TRANSACTION_NOTIFY_REQUEST_OUTCOME        0x20000000
#define TRANSACTION_NOTIFY_COMMIT_FINALIZE        0x40000000

#define TRANSACTION_NOTIFICATION_TM_ONLINE_FLAG_IS_CLUSTERED 0x1

typedef enum _TRANSACTION_OUTCOME {
    TransactionOutcomeUndetermined = 1,
    TransactionOutcomeCommitted,
    TransactionOutcomeAborted
} TRANSACTION_OUTCOME;

typedef enum _TRANSACTION_STATE {
    TransactionStateNormal = 1,
    TransactionStateIndoubt,
    TransactionStateCommittedNotify
} TRANSACTION_STATE;

typedef struct _TRANSACTION_NOTIFICATION {
    PVOID TransactionKey;
    ULONG TransactionNotification;
    LARGE_INTEGER TmVirtualClock;
    ULONG ArgumentLength;
} TRANSACTION_NOTIFICATION, *PTRANSACTION_NOTIFICATION;

typedef struct _TRANSACTION_NOTIFICATION_RECOVERY_ARGUMENT {
    GUID EnlistmentId;
    UOW Uow;
} TRANSACTION_NOTIFICATION_RECOVERY_ARGUMENT, *PTRANSACTION_NOTIFICATION_RECOVERY_ARGUMENT;

typedef struct _TRANSACTION_NOTIFICATION_TM_ONLINE_ARGUMENT {
    GUID TmIdentity;
    ULONG Flags;
} TRANSACTION_NOTIFICATION_TM_ONLINE_ARGUMENT, *PTRANSACTION_NOTIFICATION_TM_ONLINE_ARGUMENT;

typedef struct _TRANSACTION_NOTIFICATION_SAVEPOINT_ARGUMENT {
    SAVEPOINT_ID SavepointId;
} TRANSACTION_NOTIFICATION_SAVEPOINT_ARGUMENT, *PTRANSACTION_NOTIFICATION_SAVEPOINT_ARGUMENT;

typedef struct _TRANSACTION_NOTIFICATION_PROPAGATE_ARGUMENT {
    ULONG PropagationCookie;
    GUID Uow;
    GUID TmIdentity;
    ULONG BufferLength;
} TRANSACTION_NOTIFICATION_PROPAGATE_ARGUMENT, *PTRANSACTION_NOTIFICATION_PROPAGATE_ARGUMENT;

typedef struct _TRANSACTION_NOTIFICATION_MARSHAL_ARGUMENT {
    ULONG MarshalCookie;
    GUID Uow;
} TRANSACTION_NOTIFICATION_MARSHAL_ARGUMENT, *PTRANSACTION_NOTIFICATION_MARSHAL_ARGUMENT;

typedef enum _KTMOBJECT_TYPE {
    KTMOBJECT_TRANSACTION = 0,
    KTMOBJECT_TRANSACTION_MANAGER,
    KTMOBJECT_RESOURCE_MANAGER,
    KTMOBJECT_ENLISTMENT,
    KTMOBJECT_INVALID
} KTMOBJECT_TYPE, *PKTMOBJECT_TYPE;

typedef struct _KTMOBJECT_CURSOR {
    GUID LastQuery;
    ULONG ObjectIdCount;
    GUID ObjectIds[1];
} KTMOBJECT_CURSOR, *PKTMOBJECT_CURSOR;

#ifdef __cplusplus
}
#endif

#endif /* _KTMTYPES_ */
