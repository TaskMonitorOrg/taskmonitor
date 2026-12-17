# Developer Manual
This manual will provide some hacking information into TaskMonitor.

## Introduction
The system is devided in 3 major components:
1. On device data collector (taskmonitor service)
2. Data collector (tkmreader or tkmviewer on host)
3. Data visualization (Grafana, SQLiteBrowser, TkmViewer, etc)

### Dataflow
* The taskmonitor service is running on target device and collects data from procfs or netlink interfaces. 
* This data is serialized over a TCP socket using *protobuf* for a data collector.
* The data collector is storing the data using common data storage formats like SQL database or JSON files.
* To facilitate IPC between taskmonitor service and data collector *libtaskmonitor* is provided: [libtaskmonitor](https://github.com/TaskMonitorOrg/libtaskmonitor)

### LibTaskMonitor
This library provides data types and the interfaces for IPC between the service and collector.
* The interfaces are defined using Google protobuf: [Data Types](https://github.com/TaskMonitorOrg/libtaskmonitor/tree/main/proto)
* Read/Write classes are provided by the library for raw sockets: [IPC Helpers](https://github.com/TaskMonitorOrg/libtaskmonitor/tree/main/include)

### Collector session
The collector doesn't request each data type. After the session is started TaskMonitor sends the new data when it is updated.

1. The collector connects to the TCP or UDS server and sends the `Descriptor`
2. The collector sends the `CreateSession` request and receives `SetSession` with the lanes intervals and the data sources available on each lane
3. The collector sends the `StartCollecting` request. From now it receives the data sources of a lane after each update of the lane
4. The collector sends the `StopCollecting` request to stop receiving data. The session can be started again with `StartCollecting`

The collector has to send the `KeepAlive` request to keep the connection open. The connection is closed if no `KeepAlive` is received in `CollectorInactiveTimeout`, which is provided as `keep_alive_interval` in session info. This can be disabled for UDS collectors by setting `MonitorCollectorInactivity` to false. The `GetStartupData` request is available only for TCP collectors.

TaskMonitor doesn't wait for a slow collector. If the collector socket buffer is full (see `TxBufferSize`) the new data is skipped for this collector and a warning is logged.

### Application logs
If TaskMonitor is built with `WITH_LOGGER` it receives log messages from applications on the `logger.sock` Unix datagram socket created in `RuntimeDirectory`. Each datagram contains one serialized `LogEntry`. An application can use the `tkm::Logger` class from *libtaskmonitor*:

```cpp
#include <taskmonitor/taskmonitor.h>

tkm::Logger::connectLogger("MyApplication");
tkm::Logger::sendLogInfo() << "Application started";
```

The messages are buffered and sent as one `LogPackage` on each fast lane interval to the collectors with a started session. The messages received while no session is started are dropped. The buffer is limited to the maximum size of one message (512KB), a warning is logged if messages are dropped because the buffer is full. The `pid` and `cid` fields are set by TaskMonitor to match the `ProcInfo` data.
