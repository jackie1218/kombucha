@ stdcall PcwAddQueryItem(ptr ptr ptr ptr ptr ptr ptr ptr ptr) kernelbase.PcwAddQueryItem
@ stdcall PcwClearCounterSetSecurity(ptr) kernelbase.PcwClearCounterSetSecurity
@ stdcall PcwCollectData(ptr ptr long ptr) kernelbase.PcwCollectData
@ stdcall PcwCompleteNotification(ptr ptr ptr ptr ptr) kernelbase.PcwCompleteNotification
@ stdcall PcwCreateNotifier(ptr ptr) kernelbase.PcwCreateNotifier
@ stdcall PcwCreateQuery(ptr ptr) kernelbase.PcwCreateQuery
@ stdcall PcwDisconnectCounterSet(ptr ptr) kernelbase.PcwDisconnectCounterSet
@ stdcall PcwEnumerateInstances(ptr ptr ptr ptr long ptr) kernelbase.PcwEnumerateInstances
@ stdcall PcwIsNotifierAlive(ptr ptr ptr) kernelbase.PcwIsNotifierAlive
@ stdcall PcwQueryCounterSetSecurity(ptr long ptr long ptr) kernelbase.PcwQueryCounterSetSecurity
@ stdcall PcwReadNotificationData(ptr ptr long ptr) kernelbase.PcwReadNotificationData
@ stdcall PcwRegisterCounterSet(ptr ptr long) kernelbase.PcwRegisterCounterSet
@ stdcall PcwRemoveQueryItem(ptr long) kernelbase.PcwRemoveQueryItem
@ stdcall PcwSendNotification(ptr ptr ptr ptr ptr ptr ptr ptr) kernelbase.PcwSendNotification
@ stdcall PcwSendStatelessNotification(ptr ptr ptr ptr ptr ptr ptr ptr) kernelbase.PcwSendStatelessNotification
@ stdcall PcwSetCounterSetSecurity(ptr long ptr) kernelbase.PcwSetCounterSetSecurity
@ stdcall PcwSetQueryItemUserData(ptr long ptr) kernelbase.PcwSetQueryItemUserData
@ stdcall PerfCreateInstance(long ptr wstr long) kernelbase.PerfCreateInstance
@ stdcall PerfDecrementULongCounterValue(ptr ptr long long) kernelbase.PerfDecrementULongCounterValue
@ stdcall PerfDecrementULongLongCounterValue(ptr ptr long int64) kernelbase.PerfDecrementULongLongCounterValue
@ stdcall PerfDeleteInstance(long ptr) kernelbase.PerfDeleteInstance
@ stdcall PerfIncrementULongCounterValue(ptr ptr long long) kernelbase.PerfIncrementULongCounterValue
@ stdcall PerfIncrementULongLongCounterValue(ptr ptr long int64) kernelbase.PerfIncrementULongLongCounterValue
@ stdcall PerfQueryInstance(ptr ptr ptr long) kernelbase.PerfQueryInstance
@ stdcall PerfSetCounterRefValue(long ptr long ptr) kernelbase.PerfSetCounterRefValue
@ stdcall PerfSetCounterSetInfo(long ptr long) kernelbase.PerfSetCounterSetInfo
@ stdcall PerfSetULongCounterValue(ptr ptr long long) kernelbase.PerfSetULongCounterValue
@ stdcall PerfSetULongLongCounterValue(ptr ptr long int64) kernelbase.PerfSetULongLongCounterValue
@ stdcall PerfStartProvider(ptr ptr ptr) kernelbase.PerfStartProvider
@ stdcall PerfStartProviderEx(ptr ptr ptr) kernelbase.PerfStartProviderEx
@ stdcall PerfStopProvider(long) kernelbase.PerfStopProvider
