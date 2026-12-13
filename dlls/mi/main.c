/*
 * Management Infrastructure (MI) client library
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

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mi);

#define MI_CALL WINAPI
#define MI_MAIN_CALL __cdecl

typedef unsigned char MI_Boolean;
typedef unsigned short MI_Uint16;
typedef unsigned int MI_Uint32;
typedef int MI_Sint32;
typedef uint64_t MI_Uint64;
typedef WCHAR MI_Char;
typedef unsigned int MI_Type;

#define MI_FALSE 0
#define MI_TRUE  1

typedef enum _MI_Result
{
    MI_RESULT_OK = 0,
    MI_RESULT_FAILED = 1,
    MI_RESULT_ACCESS_DENIED = 2,
    MI_RESULT_INVALID_NAMESPACE = 3,
    MI_RESULT_INVALID_PARAMETER = 4,
    MI_RESULT_INVALID_CLASS = 5,
    MI_RESULT_NOT_FOUND = 6,
    MI_RESULT_NOT_SUPPORTED = 7,
    MI_RESULT_CLASS_HAS_CHILDREN = 8,
    MI_RESULT_CLASS_HAS_INSTANCES = 9,
    MI_RESULT_INVALID_SUPERCLASS = 10,
    MI_RESULT_ALREADY_EXISTS = 11,
    MI_RESULT_NO_SUCH_PROPERTY = 12,
    MI_RESULT_TYPE_MISMATCH = 13,
    MI_RESULT_QUERY_LANGUAGE_NOT_SUPPORTED = 14,
    MI_RESULT_INVALID_QUERY = 15,
    MI_RESULT_METHOD_NOT_AVAILABLE = 16,
    MI_RESULT_METHOD_NOT_FOUND = 17,
    MI_RESULT_NAMESPACE_NOT_EMPTY = 20,
    MI_RESULT_INVALID_ENUMERATION_CONTEXT = 21,
    MI_RESULT_INVALID_OPERATION_TIMEOUT = 22,
    MI_RESULT_PULL_HAS_BEEN_ABANDONED = 23,
    MI_RESULT_PULL_CANNOT_BE_ABANDONED = 24,
    MI_RESULT_FILTERED_ENUMERATION_NOT_SUPPORTED = 25,
    MI_RESULT_CONTINUATION_ON_ERROR_NOT_SUPPORTED = 26,
    MI_RESULT_SERVER_LIMITS_EXCEEDED = 27,
    MI_RESULT_SERVER_IS_SHUTTING_DOWN = 28,
} MI_Result;

typedef enum _MI_ErrorCategory
{
    MI_ERRORCATEGORY_NOT_SPECIFIED = 0,
    MI_ERRORCATEGORY_OPEN_ERROR = 1,
    MI_ERRORCATEGORY_CLOSE_ERROR = 2,
    MI_ERRORCATEGORY_DEVICE_ERROR = 3,
    MI_ERRORCATEGORY_DEADLOCK_DETECTED = 4,
    MI_ERRORCATEGORY_INVALID_ARGUMENT = 5,
    MI_ERRORCATEGORY_INVALID_DATA = 6,
    MI_ERRORCATEGORY_INVALID_OPERATION = 7,
    MI_ERRORCATEGORY_INVALID_RESULT = 8,
    MI_ERRORCATEGORY_INVALID_TYPE = 9,
    MI_ERRORCATEGORY_METADATA_ERROR = 10,
    MI_ERRORCATEGORY_NOT_IMPLEMENTED = 11,
    MI_ERRORCATEGORY_NOT_INSTALLED = 12,
    MI_ERRORCATEGORY_OBJECT_NOT_FOUND = 13,
    MI_ERRORCATEGORY_OPERATION_STOPPED = 14,
    MI_ERRORCATEGORY_OPERATION_TIMEOUT = 15,
    MI_ERRORCATEGORY_SYNTAX_ERROR = 16,
    MI_ERRORCATEGORY_PARSER_ERROR = 17,
    MI_ERRORCATEGORY_PERMISSION_DENIED = 18,
    MI_ERRORCATEGORY_RESOURCE_BUSY = 19,
    MI_ERRORCATEGORY_RESOURCE_EXISTS = 20,
    MI_ERRORCATEGORY_RESOURCE_UNAVAILABLE = 21,
    MI_ERRORCATEGORY_READ_ERROR = 22,
    MI_ERRORCATEGORY_WRITE_ERROR = 23,
    MI_ERRORCATEGORY_FROM_STDERR = 24,
    MI_ERRORCATEGORY_SECURITY_ERROR = 25,
    MI_ERRORCATEGORY_PROTOCOL_ERROR = 26,
    MI_ERRORCATEGORY_CONNECTION_ERROR = 27,
    MI_ERRORCATEGORY_AUTHENTICATION_ERROR = 28,
    MI_ERRORCATEGORY_LIMITS_EXCEEDED = 29,
    MI_ERRORCATEGORY_QUOTA_EXCEEDED = 30,
    MI_ERRORCATEGORY_NOT_ENABLED = 31,
} MI_ErrorCategory;

typedef enum _MI_CancellationReason
{
    MI_REASON_NONE = 0,
    MI_REASON_TIMEOUT = 1,
    MI_REASON_SHUTDOWN = 2,
    MI_REASON_SERVICESTOP = 3,
    MI_REASON_DISCONNECT = 4,
} MI_CancellationReason;

typedef struct _MI_Application MI_Application;
typedef struct _MI_Session MI_Session;
typedef struct _MI_Operation MI_Operation;
typedef struct _MI_HostedProvider MI_HostedProvider;
typedef struct _MI_Serializer MI_Serializer;
typedef struct _MI_Deserializer MI_Deserializer;
typedef struct _MI_DestinationOptions MI_DestinationOptions;
typedef struct _MI_OperationOptions MI_OperationOptions;
typedef struct _MI_SubscriptionDeliveryOptions MI_SubscriptionDeliveryOptions;
typedef struct _MI_Instance MI_Instance;
typedef struct _MI_Class MI_Class;
typedef struct _MI_ClassDecl MI_ClassDecl;
typedef struct _MI_Module MI_Module;
typedef struct _MI_SessionCallbacks MI_SessionCallbacks;
typedef struct _MI_OperationCallbacks MI_OperationCallbacks;
typedef struct _MI_UserCredentials MI_UserCredentials;
typedef struct _MI_Interval MI_Interval;
typedef struct _MI_Datetime MI_Datetime;
typedef struct _MI_Value MI_Value;

typedef struct _MI_ApplicationFT MI_ApplicationFT;
typedef struct _MI_SessionFT MI_SessionFT;
typedef struct _MI_OperationFT MI_OperationFT;
typedef struct _MI_HostedProviderFT MI_HostedProviderFT;
typedef struct _MI_SerializerFT MI_SerializerFT;
typedef struct _MI_DeserializerFT MI_DeserializerFT;
typedef struct _MI_DestinationOptionsFT MI_DestinationOptionsFT;
typedef struct _MI_OperationOptionsFT MI_OperationOptionsFT;
typedef struct _MI_SubscriptionDeliveryOptionsFT MI_SubscriptionDeliveryOptionsFT;
typedef struct _MI_UtilitiesFT MI_UtilitiesFT;

struct _MI_Application
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_ApplicationFT *ft;
};

struct _MI_Session
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_SessionFT *ft;
};

struct _MI_Operation
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_OperationFT *ft;
};

struct _MI_HostedProvider
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_HostedProviderFT *ft;
};

struct _MI_Serializer
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
};

struct _MI_Deserializer
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
};

struct _MI_DestinationOptions
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_DestinationOptionsFT *ft;
};

struct _MI_OperationOptions
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_OperationOptionsFT *ft;
};

struct _MI_SubscriptionDeliveryOptions
{
    MI_Uint64 reserved1;
    ptrdiff_t reserved2;
    const MI_SubscriptionDeliveryOptionsFT *ft;
};

typedef MI_Result (MI_CALL *MI_Deserializer_ClassObjectNeeded)(void *context, const MI_Char *serverName,
        const MI_Char *namespaceName, const MI_Char *className, MI_Class **requestedClassObject);

struct _MI_ApplicationFT
{
    MI_Result (MI_CALL *Close)(MI_Application *application);
    MI_Result (MI_CALL *NewSession)(MI_Application *application, const MI_Char *protocol, const MI_Char *destination,
            MI_DestinationOptions *options, MI_SessionCallbacks *callbacks, MI_Instance **extendedError,
            MI_Session *session);
    MI_Result (MI_CALL *NewHostedProvider)(MI_Application *application, const MI_Char *namespaceName,
            const MI_Char *providerName, void *mi_Main, MI_Instance **extendedError, MI_HostedProvider *hostedProvider);
    MI_Result (MI_CALL *NewInstance)(MI_Application *application, const MI_Char *className,
            const MI_ClassDecl *classRTTI, MI_Instance **instance);
    MI_Result (MI_CALL *NewDestinationOptions)(MI_Application *application, MI_DestinationOptions *options);
    MI_Result (MI_CALL *NewOperationOptions)(MI_Application *application, MI_Boolean customOptionsMustUnderstand,
            MI_OperationOptions *options);
    MI_Result (MI_CALL *NewSubscriptionDeliveryOptions)(MI_Application *application, MI_Uint32 deliveryType,
            MI_SubscriptionDeliveryOptions *deliveryOptions);
    MI_Result (MI_CALL *NewSerializer)(MI_Application *application, MI_Uint32 flags, MI_Char *format,
            MI_Serializer *serializer);
    MI_Result (MI_CALL *NewDeserializer)(MI_Application *application, MI_Uint32 flags, MI_Char *format,
            MI_Deserializer *deserializer);
    MI_Result (MI_CALL *NewInstanceFromClass)(MI_Application *application, const MI_Char *className,
            const MI_Class *classObject, MI_Instance **instance);
    MI_Result (MI_CALL *NewClass)(MI_Application *application, const MI_ClassDecl *classDecl,
            const MI_Char *namespaceName, const MI_Char *serverName, MI_Class **classObject);
};

struct _MI_SessionFT
{
    MI_Result (MI_CALL *Close)(MI_Session *session, void *completionContext,
            void (MI_CALL *completionCallback)(void *completionContext));
    MI_Result (MI_CALL *GetApplication)(MI_Session *session, MI_Application *application);
    void (MI_CALL *GetInstance)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *ModifyInstance)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *CreateInstance)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *DeleteInstance)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *Invoke)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *className, const MI_Char *methodName,
            const MI_Instance *inboundInstance, const MI_Instance *inboundProperties, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *EnumerateInstances)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *className, MI_Boolean keysOnly,
            MI_OperationCallbacks *callbacks, MI_Operation *operation);
    void (MI_CALL *QueryInstances)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *queryDialect, const MI_Char *queryExpression,
            MI_OperationCallbacks *callbacks, MI_Operation *operation);
    void (MI_CALL *AssociatorInstances)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *instanceKey, const MI_Char *assocClass,
            const MI_Char *resultClass, const MI_Char *role, const MI_Char *resultRole, MI_Boolean keysOnly,
            MI_OperationCallbacks *callbacks, MI_Operation *operation);
    void (MI_CALL *ReferenceInstances)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Instance *instanceKey, const MI_Char *resultClass,
            const MI_Char *role, MI_Boolean keysOnly, MI_OperationCallbacks *callbacks, MI_Operation *operation);
    void (MI_CALL *Subscribe)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *queryDialect, const MI_Char *queryExpression,
            const MI_SubscriptionDeliveryOptions *deliverOptions, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *GetClass)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *className, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
    void (MI_CALL *EnumerateClasses)(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
            const MI_Char *namespaceName, const MI_Char *className, MI_Boolean classNamesOnly,
            MI_OperationCallbacks *callbacks, MI_Operation *operation);
    void (MI_CALL *TestConnection)(MI_Session *session, MI_Uint32 flags, MI_OperationCallbacks *callbacks,
            MI_Operation *operation);
};

struct _MI_OperationFT
{
    MI_Result (MI_CALL *Close)(MI_Operation *operation);
    MI_Result (MI_CALL *Cancel)(MI_Operation *operation, MI_CancellationReason reason);
    MI_Result (MI_CALL *GetSession)(MI_Operation *operation, MI_Session *session);
    MI_Result (MI_CALL *GetInstance)(MI_Operation *operation, const MI_Instance **instance, MI_Boolean *moreResults,
            MI_Result *result, const MI_Char **errorMessage, const MI_Instance **completionDetails);
    MI_Result (MI_CALL *GetIndication)(MI_Operation *operation, const MI_Instance **instance,
            const MI_Char **bookmark, const MI_Char **machineID, MI_Boolean *moreResults, MI_Result *result,
            const MI_Char **errorMessage, const MI_Instance **completionDetails);
    MI_Result (MI_CALL *GetClass)(MI_Operation *operation, const MI_Class **classResult, MI_Boolean *moreResults,
            MI_Result *result, const MI_Char **errorMessage, const MI_Instance **completionDetails);
};

struct _MI_HostedProviderFT
{
    MI_Result (MI_CALL *Close)(MI_HostedProvider *hostedProvider);
    MI_Result (MI_CALL *GetApplication)(MI_HostedProvider *hostedProvider, MI_Application *application);
};

struct _MI_SerializerFT
{
    MI_Result (MI_CALL *Close)(MI_Serializer *serializer);
    MI_Result (MI_CALL *SerializeClass)(MI_Serializer *serializer, MI_Uint32 flags, const MI_Class *classObject,
            BYTE *clientBuffer, MI_Uint32 clientBufferLength, MI_Uint32 *clientBufferNeeded);
    MI_Result (MI_CALL *SerializeInstance)(MI_Serializer *serializer, MI_Uint32 flags,
            const MI_Instance *instanceObject, BYTE *clientBuffer, MI_Uint32 clientBufferLength,
            MI_Uint32 *clientBufferNeeded);
};

struct _MI_DeserializerFT
{
    MI_Result (MI_CALL *Close)(MI_Deserializer *deserializer);
    MI_Result (MI_CALL *DeserializeClass)(MI_Deserializer *deserializer, MI_Uint32 flags, BYTE *serializedBuffer,
            MI_Uint32 serializedBufferLength, MI_Class *parentClass, const MI_Char *serverName,
            const MI_Char *namespaceName, MI_Deserializer_ClassObjectNeeded classObjectNeeded,
            void *classObjectNeededContext, MI_Uint32 *serializedBufferRead, MI_Class **classObject,
            MI_Instance **cimErrorDetails);
    MI_Result (MI_CALL *Class_GetClassName)(MI_Deserializer *deserializer, BYTE *serializedBuffer,
            MI_Uint32 serializedBufferLength, MI_Char *className, MI_Uint32 *classNameLength,
            MI_Instance **cimErrorDetails);
    MI_Result (MI_CALL *Class_GetParentClassName)(MI_Deserializer *deserializer, BYTE *serializedBuffer,
            MI_Uint32 serializedBufferLength, MI_Char *parentClassName, MI_Uint32 *parentClassNameLength,
            MI_Instance **cimErrorDetails);
    MI_Result (MI_CALL *DeserializeInstance)(MI_Deserializer *deserializer, MI_Uint32 flags, BYTE *serializedBuffer,
            MI_Uint32 serializedBufferLength, MI_Class **classObjects, MI_Uint32 numberOfClassObjects,
            MI_Deserializer_ClassObjectNeeded classObjectNeeded, void *classObjectNeededContext,
            MI_Uint32 *serializedBufferRead, MI_Instance **instanceObject, MI_Instance **cimErrorDetails);
    MI_Result (MI_CALL *Instance_GetClassName)(MI_Deserializer *deserializer, BYTE *serializedBuffer,
            MI_Uint32 serializedBufferLength, MI_Char *className, MI_Uint32 *classNameLength,
            MI_Instance **cimErrorDetails);
};

struct _MI_SubscriptionDeliveryOptionsFT
{
    MI_Result (MI_CALL *SetString)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            const MI_Char *value, MI_Uint32 flags);
    MI_Result (MI_CALL *SetNumber)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            MI_Uint32 value, MI_Uint32 flags);
    MI_Result (MI_CALL *SetDateTime)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            const MI_Datetime *value, MI_Uint32 flags);
    MI_Result (MI_CALL *SetInterval)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            const MI_Interval *value, MI_Uint32 flags);
    MI_Result (MI_CALL *AddCredentials)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            const MI_UserCredentials *credentials, MI_Uint32 flags);
    MI_Result (MI_CALL *Delete)(MI_SubscriptionDeliveryOptions *self);
    MI_Result (MI_CALL *GetString)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            const MI_Char **value, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetNumber)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            MI_Uint32 *value, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetDateTime)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            MI_Datetime *value, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetInterval)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName,
            MI_Interval *value, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOptionCount)(MI_SubscriptionDeliveryOptions *self, MI_Uint32 *count);
    MI_Result (MI_CALL *GetOptionAt)(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index, const MI_Char **optionName,
            MI_Value *value, MI_Type *type, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOption)(MI_SubscriptionDeliveryOptions *self, const MI_Char *optionName, MI_Value *value,
            MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetCredentialsCount)(MI_SubscriptionDeliveryOptions *self, MI_Uint32 *count);
    MI_Result (MI_CALL *GetCredentialsAt)(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index,
            const MI_Char **optionName, MI_UserCredentials *credentials, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetCredentialsPasswordAt)(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index,
            const MI_Char **optionName, MI_Char *password, MI_Uint32 bufferLength, MI_Uint32 *passwordLength,
            MI_Uint32 *flags);
    MI_Result (MI_CALL *Clone)(const MI_SubscriptionDeliveryOptions *self,
            MI_SubscriptionDeliveryOptions *newSubscriptionDeliveryOptions);
};

struct _MI_DestinationOptionsFT
{
    void (MI_CALL *Delete)(MI_DestinationOptions *options);
    MI_Result (MI_CALL *SetString)(MI_DestinationOptions *options, const MI_Char *optionName, const MI_Char *value,
            MI_Uint32 flags);
    MI_Result (MI_CALL *SetNumber)(MI_DestinationOptions *options, const MI_Char *optionName, MI_Uint32 value,
            MI_Uint32 flags);
    MI_Result (MI_CALL *AddCredentials)(MI_DestinationOptions *options, const MI_Char *optionName,
            const MI_UserCredentials *credentials, MI_Uint32 flags);
    MI_Result (MI_CALL *GetString)(MI_DestinationOptions *options, const MI_Char *optionName, const MI_Char **value,
            MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetNumber)(MI_DestinationOptions *options, const MI_Char *optionName, MI_Uint32 *value,
            MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOptionCount)(MI_DestinationOptions *options, MI_Uint32 *count);
    MI_Result (MI_CALL *GetOptionAt)(MI_DestinationOptions *options, MI_Uint32 index, const MI_Char **optionName,
            MI_Value *value, MI_Type *type, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOption)(MI_DestinationOptions *options, const MI_Char *optionName, MI_Value *value,
            MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetCredentialsCount)(MI_DestinationOptions *options, MI_Uint32 *count);
    MI_Result (MI_CALL *GetCredentialsAt)(MI_DestinationOptions *options, MI_Uint32 index, const MI_Char **optionName,
            MI_UserCredentials *credentials, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetCredentialsPasswordAt)(MI_DestinationOptions *options, MI_Uint32 index,
            const MI_Char **optionName, MI_Char *password, MI_Uint32 bufferLength, MI_Uint32 *passwordLength,
            MI_Uint32 *flags);
    MI_Result (MI_CALL *Clone)(const MI_DestinationOptions *self, MI_DestinationOptions *newDestinationOptions);
    MI_Result (MI_CALL *SetInterval)(MI_DestinationOptions *options, const MI_Char *optionName,
            const MI_Interval *value, MI_Uint32 flags);
    MI_Result (MI_CALL *GetInterval)(MI_DestinationOptions *options, const MI_Char *optionName, MI_Interval *value,
            MI_Uint32 *index, MI_Uint32 *flags);
};

struct _MI_OperationOptionsFT
{
    void (MI_CALL *Delete)(MI_OperationOptions *options);
    MI_Result (MI_CALL *SetString)(MI_OperationOptions *options, const MI_Char *optionName, const MI_Char *value,
            MI_Uint32 flags);
    MI_Result (MI_CALL *SetNumber)(MI_OperationOptions *options, const MI_Char *optionName, MI_Uint32 value,
            MI_Uint32 flags);
    MI_Result (MI_CALL *SetCustomOption)(MI_OperationOptions *options, const MI_Char *optionName, MI_Type valueType,
            const MI_Value *value, MI_Boolean mustComply, MI_Uint32 flags);
    MI_Result (MI_CALL *GetString)(MI_OperationOptions *options, const MI_Char *optionName, const MI_Char **value,
            MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetNumber)(MI_OperationOptions *options, const MI_Char *optionName, MI_Uint32 *value,
            MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOptionCount)(MI_OperationOptions *options, MI_Uint32 *count);
    MI_Result (MI_CALL *GetOptionAt)(MI_OperationOptions *options, MI_Uint32 index, const MI_Char **optionName,
            MI_Value *value, MI_Type *type, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetOption)(MI_OperationOptions *options, const MI_Char *optionName, MI_Value *value,
            MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags);
    MI_Result (MI_CALL *GetEnabledChannels)(MI_OperationOptions *options, const MI_Char *optionName,
            MI_Uint32 *channels, MI_Uint32 bufferLength, MI_Uint32 *channelCount, MI_Uint32 *flags);
    MI_Result (MI_CALL *Clone)(const MI_OperationOptions *self, MI_OperationOptions *newOperationOptions);
    MI_Result (MI_CALL *SetInterval)(MI_OperationOptions *options, const MI_Char *optionName, const MI_Interval *value,
            MI_Uint32 flags);
    MI_Result (MI_CALL *GetInterval)(MI_OperationOptions *options, const MI_Char *optionName, MI_Interval *value,
            MI_Uint32 *index, MI_Uint32 *flags);
};

struct _MI_UtilitiesFT
{
    MI_ErrorCategory (MI_CALL *MapErrorToMiErrorCategory)(const MI_Char *errorType, MI_Uint32 error);
    MI_Result (MI_CALL *CimErrorFromErrorCode)(MI_Uint32 error, const MI_Char *errorType,
            const MI_Char *errorMessage, MI_Instance **cimError);
};

typedef struct _MI_ClientFT_V1
{
    const MI_ApplicationFT *applicationFT;
    const MI_SessionFT *sessionFT;
    const MI_OperationFT *operationFT;
    const MI_HostedProviderFT *hostedProviderFT;
    const MI_SerializerFT *serializerFT;
    const MI_DeserializerFT *deserializerFT;
    const MI_SubscriptionDeliveryOptionsFT *subscriptionDeliveryOptionsFT;
    const MI_DestinationOptionsFT *destinationOptionsFT;
    const MI_OperationOptionsFT *operationOptionsFT;
    const MI_UtilitiesFT *utilitiesFT;
} MI_ClientFT_V1;

struct mi_app_state
{
    DWORD magic;
    WCHAR *app_id;
};

struct mi_session_state
{
    DWORD magic;
    MI_Application app;
    WCHAR *protocol;
    WCHAR *destination;
};

struct mi_operation_state
{
    DWORD magic;
    MI_Session session;
    MI_Boolean cancelled;
    MI_Boolean completed;
    MI_Result result;
};

#define MI_APP_MAGIC     0x4d494150
#define MI_SESSION_MAGIC 0x4d495345
#define MI_OPER_MAGIC    0x4d494f50

static const MI_ApplicationFT mi_application_ft;
static const MI_SessionFT mi_session_ft;
static const MI_OperationFT mi_operation_ft;
static const MI_HostedProviderFT mi_hosted_provider_ft;
static const MI_SerializerFT mi_serializer_ft;
static const MI_DeserializerFT mi_deserializer_ft;
static const MI_SubscriptionDeliveryOptionsFT mi_sub_delivery_options_ft;
static const MI_DestinationOptionsFT mi_dest_options_ft;
static const MI_OperationOptionsFT mi_oper_options_ft;
static const MI_UtilitiesFT mi_utilities_ft;

static WCHAR *dup_wstr(const WCHAR *s)
{
    size_t len;
    WCHAR *copy;

    if (!s) return NULL;
    len = lstrlenW(s) + 1;
    copy = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (copy) memcpy(copy, s, len * sizeof(WCHAR));
    return copy;
}

static void init_stub_operation(MI_Session *session, MI_Operation *operation, MI_Result result)
{
    struct mi_operation_state *op;

    if (!operation) return;
    memset(operation, 0, sizeof(*operation));
    op = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*op));
    if (!op) return;
    op->magic = MI_OPER_MAGIC;
    if (session) op->session = *session;
    op->result = result;
    operation->reserved1 = (MI_Uint64)(ULONG_PTR)op;
    operation->ft = &mi_operation_ft;
}

/* MI_ApplicationFT */
static MI_Result MI_CALL app_close(MI_Application *application)
{
    struct mi_app_state *state;

    TRACE("(%p)\n", application);
    if (!application) return MI_RESULT_INVALID_PARAMETER;
    state = (struct mi_app_state *)(ULONG_PTR)application->reserved1;
    if (state && state->magic == MI_APP_MAGIC)
    {
        state->magic = 0;
        HeapFree(GetProcessHeap(), 0, state->app_id);
        HeapFree(GetProcessHeap(), 0, state);
    }
    memset(application, 0, sizeof(*application));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL app_new_session(MI_Application *application, const MI_Char *protocol,
        const MI_Char *destination, MI_DestinationOptions *options, MI_SessionCallbacks *callbacks,
        MI_Instance **extendedError, MI_Session *session)
{
    struct mi_session_state *st;

    TRACE("(%p, %s, %s, %p, %p, %p, %p)\n", application, debugstr_w(protocol), debugstr_w(destination),
            options, callbacks, extendedError, session);
    if (extendedError) *extendedError = NULL;
    if (!application || !session) return MI_RESULT_INVALID_PARAMETER;
    memset(session, 0, sizeof(*session));
    st = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*st));
    if (!st) return MI_RESULT_FAILED;
    st->magic = MI_SESSION_MAGIC;
    st->app = *application;
    st->protocol = dup_wstr(protocol);
    st->destination = dup_wstr(destination);
    session->reserved1 = (MI_Uint64)(ULONG_PTR)st;
    session->ft = &mi_session_ft;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL app_new_hosted_provider(MI_Application *application, const MI_Char *namespaceName,
        const MI_Char *providerName, void *mi_Main, MI_Instance **extendedError, MI_HostedProvider *hostedProvider)
{
    FIXME("(%p, %s, %s, %p, %p, %p)\n", application, debugstr_w(namespaceName), debugstr_w(providerName),
            mi_Main, extendedError, hostedProvider);
    if (extendedError) *extendedError = NULL;
    if (!application || !hostedProvider) return MI_RESULT_INVALID_PARAMETER;
    memset(hostedProvider, 0, sizeof(*hostedProvider));
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL app_new_instance(MI_Application *application, const MI_Char *className,
        const MI_ClassDecl *classRTTI, MI_Instance **instance)
{
    FIXME("(%p, %s, %p, %p)\n", application, debugstr_w(className), classRTTI, instance);
    if (instance) *instance = NULL;
    if (!application || !instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL app_new_dest_options(MI_Application *application, MI_DestinationOptions *options)
{
    TRACE("(%p, %p)\n", application, options);
    if (!application || !options) return MI_RESULT_INVALID_PARAMETER;
    memset(options, 0, sizeof(*options));
    options->ft = &mi_dest_options_ft;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL app_new_oper_options(MI_Application *application, MI_Boolean customOptionsMustUnderstand,
        MI_OperationOptions *options)
{
    TRACE("(%p, %u, %p)\n", application, customOptionsMustUnderstand, options);
    if (!application || !options) return MI_RESULT_INVALID_PARAMETER;
    memset(options, 0, sizeof(*options));
    options->ft = &mi_oper_options_ft;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL app_new_sub_delivery_options(MI_Application *application, MI_Uint32 deliveryType,
        MI_SubscriptionDeliveryOptions *deliveryOptions)
{
    TRACE("(%p, %u, %p)\n", application, deliveryType, deliveryOptions);
    if (!application || !deliveryOptions) return MI_RESULT_INVALID_PARAMETER;
    memset(deliveryOptions, 0, sizeof(*deliveryOptions));
    deliveryOptions->ft = &mi_sub_delivery_options_ft;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL app_new_serializer(MI_Application *application, MI_Uint32 flags, MI_Char *format,
        MI_Serializer *serializer)
{
    FIXME("(%p, %#x, %s, %p)\n", application, flags, debugstr_w(format), serializer);
    if (!application || !serializer) return MI_RESULT_INVALID_PARAMETER;
    memset(serializer, 0, sizeof(*serializer));
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL app_new_deserializer(MI_Application *application, MI_Uint32 flags, MI_Char *format,
        MI_Deserializer *deserializer)
{
    FIXME("(%p, %#x, %s, %p)\n", application, flags, debugstr_w(format), deserializer);
    if (!application || !deserializer) return MI_RESULT_INVALID_PARAMETER;
    memset(deserializer, 0, sizeof(*deserializer));
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL app_new_instance_from_class(MI_Application *application, const MI_Char *className,
        const MI_Class *classObject, MI_Instance **instance)
{
    FIXME("(%p, %s, %p, %p)\n", application, debugstr_w(className), classObject, instance);
    if (instance) *instance = NULL;
    if (!application || !instance) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL app_new_class(MI_Application *application, const MI_ClassDecl *classDecl,
        const MI_Char *namespaceName, const MI_Char *serverName, MI_Class **classObject)
{
    FIXME("(%p, %p, %s, %s, %p)\n", application, classDecl, debugstr_w(namespaceName),
            debugstr_w(serverName), classObject);
    if (classObject) *classObject = NULL;
    if (!application || !classObject) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static const MI_ApplicationFT mi_application_ft =
{
    app_close,
    app_new_session,
    app_new_hosted_provider,
    app_new_instance,
    app_new_dest_options,
    app_new_oper_options,
    app_new_sub_delivery_options,
    app_new_serializer,
    app_new_deserializer,
    app_new_instance_from_class,
    app_new_class,
};

/* MI_SessionFT */
static MI_Result MI_CALL sess_close(MI_Session *session, void *completionContext,
        void (MI_CALL *completionCallback)(void *completionContext))
{
    struct mi_session_state *st;

    TRACE("(%p, %p, %p)\n", session, completionContext, completionCallback);
    if (!session) return MI_RESULT_INVALID_PARAMETER;
    st = (struct mi_session_state *)(ULONG_PTR)session->reserved1;
    if (st && st->magic == MI_SESSION_MAGIC)
    {
        st->magic = 0;
        HeapFree(GetProcessHeap(), 0, st->protocol);
        HeapFree(GetProcessHeap(), 0, st->destination);
        HeapFree(GetProcessHeap(), 0, st);
    }
    memset(session, 0, sizeof(*session));
    if (completionCallback) completionCallback(completionContext);
    return MI_RESULT_OK;
}

static MI_Result MI_CALL sess_get_application(MI_Session *session, MI_Application *application)
{
    struct mi_session_state *st;

    TRACE("(%p, %p)\n", session, application);
    if (!session || !application) return MI_RESULT_INVALID_PARAMETER;
    st = (struct mi_session_state *)(ULONG_PTR)session->reserved1;
    if (!st || st->magic != MI_SESSION_MAGIC) return MI_RESULT_INVALID_PARAMETER;
    *application = st->app;
    return MI_RESULT_OK;
}

static void MI_CALL sess_get_instance(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            inboundInstance, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_modify_instance(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            inboundInstance, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_create_instance(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            inboundInstance, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_delete_instance(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *inboundInstance, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            inboundInstance, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_invoke(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *className, const MI_Char *methodName,
        const MI_Instance *inboundInstance, const MI_Instance *inboundProperties, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %s, %p, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(className), debugstr_w(methodName), inboundInstance, inboundProperties, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_enumerate_instances(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *className, MI_Boolean keysOnly,
        MI_OperationCallbacks *callbacks, MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %u, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(className), keysOnly, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_query_instances(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *queryDialect, const MI_Char *queryExpression,
        MI_OperationCallbacks *callbacks, MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %s, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(queryDialect), debugstr_w(queryExpression), callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_associator_instances(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *instanceKey, const MI_Char *assocClass,
        const MI_Char *resultClass, const MI_Char *role, const MI_Char *resultRole, MI_Boolean keysOnly,
        MI_OperationCallbacks *callbacks, MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %s, %s, %s, %s, %u, %p, %p)\n", session, flags, options,
            debugstr_w(namespaceName), instanceKey, debugstr_w(assocClass), debugstr_w(resultClass),
            debugstr_w(role), debugstr_w(resultRole), keysOnly, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_reference_instances(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Instance *instanceKey, const MI_Char *resultClass,
        const MI_Char *role, MI_Boolean keysOnly, MI_OperationCallbacks *callbacks, MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %p, %s, %s, %u, %p, %p)\n", session, flags, options,
            debugstr_w(namespaceName), instanceKey, debugstr_w(resultClass), debugstr_w(role),
            keysOnly, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_subscribe(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *queryDialect, const MI_Char *queryExpression,
        const MI_SubscriptionDeliveryOptions *deliverOptions, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %s, %p, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(queryDialect), debugstr_w(queryExpression), deliverOptions, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_get_class(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *className, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(className), callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_enumerate_classes(MI_Session *session, MI_Uint32 flags, MI_OperationOptions *options,
        const MI_Char *namespaceName, const MI_Char *className, MI_Boolean classNamesOnly,
        MI_OperationCallbacks *callbacks, MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %s, %s, %u, %p, %p)\n", session, flags, options, debugstr_w(namespaceName),
            debugstr_w(className), classNamesOnly, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_NOT_SUPPORTED);
}

static void MI_CALL sess_test_connection(MI_Session *session, MI_Uint32 flags, MI_OperationCallbacks *callbacks,
        MI_Operation *operation)
{
    FIXME("(%p, %#x, %p, %p)\n", session, flags, callbacks, operation);
    init_stub_operation(session, operation, MI_RESULT_OK);
}

static const MI_SessionFT mi_session_ft =
{
    sess_close,
    sess_get_application,
    sess_get_instance,
    sess_modify_instance,
    sess_create_instance,
    sess_delete_instance,
    sess_invoke,
    sess_enumerate_instances,
    sess_query_instances,
    sess_associator_instances,
    sess_reference_instances,
    sess_subscribe,
    sess_get_class,
    sess_enumerate_classes,
    sess_test_connection,
};

/* MI_OperationFT */
static MI_Result MI_CALL op_close(MI_Operation *operation)
{
    struct mi_operation_state *op;

    TRACE("(%p)\n", operation);
    if (!operation) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (op && op->magic == MI_OPER_MAGIC)
    {
        op->magic = 0;
        HeapFree(GetProcessHeap(), 0, op);
    }
    memset(operation, 0, sizeof(*operation));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL op_cancel(MI_Operation *operation, MI_CancellationReason reason)
{
    struct mi_operation_state *op;

    TRACE("(%p, %u)\n", operation, reason);
    if (!operation) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (op && op->magic == MI_OPER_MAGIC) op->cancelled = MI_TRUE;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL op_get_session(MI_Operation *operation, MI_Session *session)
{
    struct mi_operation_state *op;

    TRACE("(%p, %p)\n", operation, session);
    if (!operation || !session) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (!op || op->magic != MI_OPER_MAGIC) return MI_RESULT_INVALID_PARAMETER;
    *session = op->session;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL op_get_instance(MI_Operation *operation, const MI_Instance **instance,
        MI_Boolean *moreResults, MI_Result *result, const MI_Char **errorMessage,
        const MI_Instance **completionDetails)
{
    struct mi_operation_state *op;

    TRACE("(%p, %p, %p, %p, %p, %p)\n", operation, instance, moreResults, result, errorMessage, completionDetails);
    if (instance) *instance = NULL;
    if (moreResults) *moreResults = MI_FALSE;
    if (errorMessage) *errorMessage = NULL;
    if (completionDetails) *completionDetails = NULL;
    if (!operation) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (result) *result = (op && op->magic == MI_OPER_MAGIC) ? op->result : MI_RESULT_NOT_SUPPORTED;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL op_get_indication(MI_Operation *operation, const MI_Instance **instance,
        const MI_Char **bookmark, const MI_Char **machineID, MI_Boolean *moreResults, MI_Result *result,
        const MI_Char **errorMessage, const MI_Instance **completionDetails)
{
    struct mi_operation_state *op;

    TRACE("(%p, %p, %p, %p, %p, %p, %p, %p)\n", operation, instance, bookmark, machineID,
            moreResults, result, errorMessage, completionDetails);
    if (instance) *instance = NULL;
    if (bookmark) *bookmark = NULL;
    if (machineID) *machineID = NULL;
    if (moreResults) *moreResults = MI_FALSE;
    if (errorMessage) *errorMessage = NULL;
    if (completionDetails) *completionDetails = NULL;
    if (!operation) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (result) *result = (op && op->magic == MI_OPER_MAGIC) ? op->result : MI_RESULT_NOT_SUPPORTED;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL op_get_class(MI_Operation *operation, const MI_Class **classResult,
        MI_Boolean *moreResults, MI_Result *result, const MI_Char **errorMessage,
        const MI_Instance **completionDetails)
{
    struct mi_operation_state *op;

    TRACE("(%p, %p, %p, %p, %p, %p)\n", operation, classResult, moreResults, result, errorMessage, completionDetails);
    if (classResult) *classResult = NULL;
    if (moreResults) *moreResults = MI_FALSE;
    if (errorMessage) *errorMessage = NULL;
    if (completionDetails) *completionDetails = NULL;
    if (!operation) return MI_RESULT_INVALID_PARAMETER;
    op = (struct mi_operation_state *)(ULONG_PTR)operation->reserved1;
    if (result) *result = (op && op->magic == MI_OPER_MAGIC) ? op->result : MI_RESULT_NOT_SUPPORTED;
    return MI_RESULT_OK;
}

static const MI_OperationFT mi_operation_ft =
{
    op_close,
    op_cancel,
    op_get_session,
    op_get_instance,
    op_get_indication,
    op_get_class,
};

/* MI_HostedProviderFT */
static MI_Result MI_CALL hp_close(MI_HostedProvider *hostedProvider)
{
    if (!hostedProvider) return MI_RESULT_INVALID_PARAMETER;
    memset(hostedProvider, 0, sizeof(*hostedProvider));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL hp_get_application(MI_HostedProvider *hostedProvider, MI_Application *application)
{
    if (!hostedProvider || !application) return MI_RESULT_INVALID_PARAMETER;
    memset(application, 0, sizeof(*application));
    return MI_RESULT_NOT_SUPPORTED;
}

static const MI_HostedProviderFT mi_hosted_provider_ft =
{
    hp_close,
    hp_get_application,
};

/* MI_SerializerFT */
static MI_Result MI_CALL ser_close(MI_Serializer *serializer)
{
    if (!serializer) return MI_RESULT_INVALID_PARAMETER;
    memset(serializer, 0, sizeof(*serializer));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL ser_serialize_class(MI_Serializer *serializer, MI_Uint32 flags, const MI_Class *classObject,
        BYTE *clientBuffer, MI_Uint32 clientBufferLength, MI_Uint32 *clientBufferNeeded)
{
    if (!serializer || !classObject) return MI_RESULT_INVALID_PARAMETER;
    if (clientBufferNeeded) *clientBufferNeeded = 0;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL ser_serialize_instance(MI_Serializer *serializer, MI_Uint32 flags,
        const MI_Instance *instanceObject, BYTE *clientBuffer, MI_Uint32 clientBufferLength,
        MI_Uint32 *clientBufferNeeded)
{
    if (!serializer || !instanceObject) return MI_RESULT_INVALID_PARAMETER;
    if (clientBufferNeeded) *clientBufferNeeded = 0;
    return MI_RESULT_NOT_SUPPORTED;
}

static const MI_SerializerFT mi_serializer_ft =
{
    ser_close,
    ser_serialize_class,
    ser_serialize_instance,
};

/* MI_DeserializerFT */
static MI_Result MI_CALL deser_close(MI_Deserializer *deserializer)
{
    if (!deserializer) return MI_RESULT_INVALID_PARAMETER;
    memset(deserializer, 0, sizeof(*deserializer));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL deser_class(MI_Deserializer *deserializer, MI_Uint32 flags, BYTE *serializedBuffer,
        MI_Uint32 serializedBufferLength, MI_Class *parentClass, const MI_Char *serverName,
        const MI_Char *namespaceName, MI_Deserializer_ClassObjectNeeded classObjectNeeded,
        void *classObjectNeededContext, MI_Uint32 *serializedBufferRead, MI_Class **classObject,
        MI_Instance **cimErrorDetails)
{
    if (classObject) *classObject = NULL;
    if (cimErrorDetails) *cimErrorDetails = NULL;
    if (serializedBufferRead) *serializedBufferRead = 0;
    if (!deserializer || !serializedBuffer) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL deser_class_get_name(MI_Deserializer *deserializer, BYTE *serializedBuffer,
        MI_Uint32 serializedBufferLength, MI_Char *className, MI_Uint32 *classNameLength,
        MI_Instance **cimErrorDetails)
{
    if (cimErrorDetails) *cimErrorDetails = NULL;
    if (classNameLength) *classNameLength = 0;
    if (!deserializer || !serializedBuffer) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL deser_class_get_parent(MI_Deserializer *deserializer, BYTE *serializedBuffer,
        MI_Uint32 serializedBufferLength, MI_Char *parentClassName, MI_Uint32 *parentClassNameLength,
        MI_Instance **cimErrorDetails)
{
    if (cimErrorDetails) *cimErrorDetails = NULL;
    if (parentClassNameLength) *parentClassNameLength = 0;
    if (!deserializer || !serializedBuffer) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL deser_instance(MI_Deserializer *deserializer, MI_Uint32 flags, BYTE *serializedBuffer,
        MI_Uint32 serializedBufferLength, MI_Class **classObjects, MI_Uint32 numberOfClassObjects,
        MI_Deserializer_ClassObjectNeeded classObjectNeeded, void *classObjectNeededContext,
        MI_Uint32 *serializedBufferRead, MI_Instance **instanceObject, MI_Instance **cimErrorDetails)
{
    if (instanceObject) *instanceObject = NULL;
    if (cimErrorDetails) *cimErrorDetails = NULL;
    if (serializedBufferRead) *serializedBufferRead = 0;
    if (!deserializer || !serializedBuffer) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static MI_Result MI_CALL deser_instance_get_name(MI_Deserializer *deserializer, BYTE *serializedBuffer,
        MI_Uint32 serializedBufferLength, MI_Char *className, MI_Uint32 *classNameLength,
        MI_Instance **cimErrorDetails)
{
    if (cimErrorDetails) *cimErrorDetails = NULL;
    if (classNameLength) *classNameLength = 0;
    if (!deserializer || !serializedBuffer) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static const MI_DeserializerFT mi_deserializer_ft =
{
    deser_close,
    deser_class,
    deser_class_get_name,
    deser_class_get_parent,
    deser_instance,
    deser_instance_get_name,
};

/* MI_SubscriptionDeliveryOptionsFT */
static MI_Result MI_CALL subopt_set_string(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        const MI_Char *value, MI_Uint32 flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_set_number(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        MI_Uint32 value, MI_Uint32 flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_set_datetime(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        const MI_Datetime *value, MI_Uint32 flags)
{
    if (!self || !name || !value) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_set_interval(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        const MI_Interval *value, MI_Uint32 flags)
{
    if (!self || !name || !value) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_add_creds(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        const MI_UserCredentials *creds, MI_Uint32 flags)
{
    if (!self || !name || !creds) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_delete(MI_SubscriptionDeliveryOptions *self)
{
    if (!self) return MI_RESULT_INVALID_PARAMETER;
    memset(self, 0, sizeof(*self));
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_get_string(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        const MI_Char **value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_number(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        MI_Uint32 *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_datetime(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        MI_Datetime *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_interval(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        MI_Interval *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_count(MI_SubscriptionDeliveryOptions *self, MI_Uint32 *count)
{
    if (!self || !count) return MI_RESULT_INVALID_PARAMETER;
    *count = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_get_at(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index,
        const MI_Char **name, MI_Value *value, MI_Type *type, MI_Uint32 *flags)
{
    if (!self) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_option(MI_SubscriptionDeliveryOptions *self, const MI_Char *name,
        MI_Value *value, MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!self || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_creds_count(MI_SubscriptionDeliveryOptions *self, MI_Uint32 *count)
{
    if (!self || !count) return MI_RESULT_INVALID_PARAMETER;
    *count = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL subopt_get_creds_at(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index,
        const MI_Char **name, MI_UserCredentials *creds, MI_Uint32 *flags)
{
    if (!self) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_get_creds_pwd_at(MI_SubscriptionDeliveryOptions *self, MI_Uint32 index,
        const MI_Char **name, MI_Char *password, MI_Uint32 bufferLength, MI_Uint32 *passwordLength,
        MI_Uint32 *flags)
{
    if (!self) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL subopt_clone(const MI_SubscriptionDeliveryOptions *self,
        MI_SubscriptionDeliveryOptions *dst)
{
    if (!self || !dst) return MI_RESULT_INVALID_PARAMETER;
    *dst = *self;
    return MI_RESULT_OK;
}

static const MI_SubscriptionDeliveryOptionsFT mi_sub_delivery_options_ft =
{
    subopt_set_string,
    subopt_set_number,
    subopt_set_datetime,
    subopt_set_interval,
    subopt_add_creds,
    subopt_delete,
    subopt_get_string,
    subopt_get_number,
    subopt_get_datetime,
    subopt_get_interval,
    subopt_get_count,
    subopt_get_at,
    subopt_get_option,
    subopt_get_creds_count,
    subopt_get_creds_at,
    subopt_get_creds_pwd_at,
    subopt_clone,
};

/* MI_DestinationOptionsFT */
static void MI_CALL destopt_delete(MI_DestinationOptions *options)
{
    if (options) memset(options, 0, sizeof(*options));
}

static MI_Result MI_CALL destopt_set_string(MI_DestinationOptions *options, const MI_Char *name,
        const MI_Char *value, MI_Uint32 flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_set_number(MI_DestinationOptions *options, const MI_Char *name,
        MI_Uint32 value, MI_Uint32 flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_add_creds(MI_DestinationOptions *options, const MI_Char *name,
        const MI_UserCredentials *creds, MI_Uint32 flags)
{
    if (!options || !name || !creds) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_get_string(MI_DestinationOptions *options, const MI_Char *name,
        const MI_Char **value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_get_number(MI_DestinationOptions *options, const MI_Char *name,
        MI_Uint32 *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_get_count(MI_DestinationOptions *options, MI_Uint32 *count)
{
    if (!options || !count) return MI_RESULT_INVALID_PARAMETER;
    *count = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_get_at(MI_DestinationOptions *options, MI_Uint32 index,
        const MI_Char **name, MI_Value *value, MI_Type *type, MI_Uint32 *flags)
{
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_get_option(MI_DestinationOptions *options, const MI_Char *name,
        MI_Value *value, MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_get_creds_count(MI_DestinationOptions *options, MI_Uint32 *count)
{
    if (!options || !count) return MI_RESULT_INVALID_PARAMETER;
    *count = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_get_creds_at(MI_DestinationOptions *options, MI_Uint32 index,
        const MI_Char **name, MI_UserCredentials *creds, MI_Uint32 *flags)
{
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_get_creds_pwd_at(MI_DestinationOptions *options, MI_Uint32 index,
        const MI_Char **name, MI_Char *password, MI_Uint32 bufferLength, MI_Uint32 *passwordLength,
        MI_Uint32 *flags)
{
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL destopt_clone(const MI_DestinationOptions *self, MI_DestinationOptions *dst)
{
    if (!self || !dst) return MI_RESULT_INVALID_PARAMETER;
    *dst = *self;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_set_interval(MI_DestinationOptions *options, const MI_Char *name,
        const MI_Interval *value, MI_Uint32 flags)
{
    if (!options || !name || !value) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL destopt_get_interval(MI_DestinationOptions *options, const MI_Char *name,
        MI_Interval *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static const MI_DestinationOptionsFT mi_dest_options_ft =
{
    destopt_delete,
    destopt_set_string,
    destopt_set_number,
    destopt_add_creds,
    destopt_get_string,
    destopt_get_number,
    destopt_get_count,
    destopt_get_at,
    destopt_get_option,
    destopt_get_creds_count,
    destopt_get_creds_at,
    destopt_get_creds_pwd_at,
    destopt_clone,
    destopt_set_interval,
    destopt_get_interval,
};

/* MI_OperationOptionsFT */
static void MI_CALL operopt_delete(MI_OperationOptions *options)
{
    if (options) memset(options, 0, sizeof(*options));
}

static MI_Result MI_CALL operopt_set_string(MI_OperationOptions *options, const MI_Char *name,
        const MI_Char *value, MI_Uint32 flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_set_number(MI_OperationOptions *options, const MI_Char *name,
        MI_Uint32 value, MI_Uint32 flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_set_custom(MI_OperationOptions *options, const MI_Char *name,
        MI_Type valueType, const MI_Value *value, MI_Boolean mustComply, MI_Uint32 flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_get_string(MI_OperationOptions *options, const MI_Char *name,
        const MI_Char **value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL operopt_get_number(MI_OperationOptions *options, const MI_Char *name,
        MI_Uint32 *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL operopt_get_count(MI_OperationOptions *options, MI_Uint32 *count)
{
    if (!options || !count) return MI_RESULT_INVALID_PARAMETER;
    *count = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_get_at(MI_OperationOptions *options, MI_Uint32 index,
        const MI_Char **name, MI_Value *value, MI_Type *type, MI_Uint32 *flags)
{
    if (!options) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL operopt_get_option(MI_OperationOptions *options, const MI_Char *name,
        MI_Value *value, MI_Type *type, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static MI_Result MI_CALL operopt_get_channels(MI_OperationOptions *options, const MI_Char *name,
        MI_Uint32 *channels, MI_Uint32 bufferLength, MI_Uint32 *channelCount, MI_Uint32 *flags)
{
    if (!options || !channelCount) return MI_RESULT_INVALID_PARAMETER;
    *channelCount = 0;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_clone(const MI_OperationOptions *self, MI_OperationOptions *dst)
{
    if (!self || !dst) return MI_RESULT_INVALID_PARAMETER;
    *dst = *self;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_set_interval(MI_OperationOptions *options, const MI_Char *name,
        const MI_Interval *value, MI_Uint32 flags)
{
    if (!options || !name || !value) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_OK;
}

static MI_Result MI_CALL operopt_get_interval(MI_OperationOptions *options, const MI_Char *name,
        MI_Interval *value, MI_Uint32 *index, MI_Uint32 *flags)
{
    if (!options || !name) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_FOUND;
}

static const MI_OperationOptionsFT mi_oper_options_ft =
{
    operopt_delete,
    operopt_set_string,
    operopt_set_number,
    operopt_set_custom,
    operopt_get_string,
    operopt_get_number,
    operopt_get_count,
    operopt_get_at,
    operopt_get_option,
    operopt_get_channels,
    operopt_clone,
    operopt_set_interval,
    operopt_get_interval,
};

/* MI_UtilitiesFT */
static MI_ErrorCategory MI_CALL util_map_error_category(const MI_Char *errorType, MI_Uint32 error)
{
    TRACE("(%s, %#x)\n", debugstr_w(errorType), error);
    switch (error)
    {
    case ERROR_ACCESS_DENIED:
        return MI_ERRORCATEGORY_PERMISSION_DENIED;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_NOT_FOUND:
        return MI_ERRORCATEGORY_OBJECT_NOT_FOUND;
    case ERROR_INVALID_PARAMETER:
        return MI_ERRORCATEGORY_INVALID_ARGUMENT;
    case ERROR_NOT_SUPPORTED:
    case ERROR_CALL_NOT_IMPLEMENTED:
        return MI_ERRORCATEGORY_NOT_IMPLEMENTED;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:
        return MI_ERRORCATEGORY_RESOURCE_EXISTS;
    case WAIT_TIMEOUT:
    case ERROR_TIMEOUT:
        return MI_ERRORCATEGORY_OPERATION_TIMEOUT;
    default:
        return MI_ERRORCATEGORY_NOT_SPECIFIED;
    }
}

static MI_Result MI_CALL util_cim_error_from_code(MI_Uint32 error, const MI_Char *errorType,
        const MI_Char *errorMessage, MI_Instance **cimError)
{
    FIXME("(%#x, %s, %s, %p)\n", error, debugstr_w(errorType), debugstr_w(errorMessage), cimError);
    if (cimError) *cimError = NULL;
    if (!cimError) return MI_RESULT_INVALID_PARAMETER;
    return MI_RESULT_NOT_SUPPORTED;
}

static const MI_UtilitiesFT mi_utilities_ft =
{
    util_map_error_category,
    util_cim_error_from_code,
};

static const MI_ClientFT_V1 mi_client_ft_v1 =
{
    &mi_application_ft,
    &mi_session_ft,
    &mi_operation_ft,
    &mi_hosted_provider_ft,
    &mi_serializer_ft,
    &mi_deserializer_ft,
    &mi_sub_delivery_options_ft,
    &mi_dest_options_ft,
    &mi_oper_options_ft,
    &mi_utilities_ft,
};

const MI_ClientFT_V1 *mi_clientFT_V1 = &mi_client_ft_v1;

MI_Result MI_MAIN_CALL MI_Application_InitializeV1(MI_Uint32 flags, const MI_Char *applicationID,
        MI_Instance **extendedError, MI_Application *application)
{
    struct mi_app_state *state;

    TRACE("(%#x, %s, %p, %p)\n", flags, debugstr_w(applicationID), extendedError, application);

    if (extendedError) *extendedError = NULL;
    if (!application) return MI_RESULT_INVALID_PARAMETER;
    memset(application, 0, sizeof(*application));
    if (flags != 0) return MI_RESULT_INVALID_PARAMETER;

    state = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*state));
    if (!state) return MI_RESULT_FAILED;
    state->magic = MI_APP_MAGIC;
    state->app_id = dup_wstr(applicationID);

    application->reserved1 = (MI_Uint64)(ULONG_PTR)state;
    application->reserved2 = 0;
    application->ft = &mi_application_ft;
    return MI_RESULT_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
