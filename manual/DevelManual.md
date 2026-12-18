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
This library provides data types and the interfaces for IPC between the service and collector. TaskMonitor requires *libtaskmonitor* 1.5.0 or newer.
* The interfaces are defined using Google protobuf: [Data Types](https://github.com/TaskMonitorOrg/libtaskmonitor/tree/main/proto)
* Read/Write classes are provided by the library for raw sockets: [IPC Helpers](https://github.com/TaskMonitorOrg/libtaskmonitor/tree/main/include)

The protobuf modules are:

| Module | Package | Content |
|---|---|---|
| `Types.proto` | `tkm.msg.types` | The data types (`ProcInfo`, `SysProcStat`, `LogPackage`, etc.) and the `DataSourceType` enum which identifies them |
| `Monitor.proto` | `tkm.msg.monitor` | The messages sent by TaskMonitor to the collectors: `SessionInfo`, `Status` and `Data` |
| `Collector.proto` | `tkm.msg.collector` | The messages sent by the collectors to TaskMonitor: `Descriptor`, `Request` and `DataSources` |
| `Logger.proto` | `tkm.msg.logger` | The messages used by the application logger |
| `Envelope.proto` | `tkm.msg` | The envelope which wraps all the messages |

The same `DataSourceType` value identifies a data source in `SessionInfo`, in the `DataSources` request and in the `what` field of the `Data` message.

### Collector session
The collector doesn't poll for data. It selects the data sources it needs when the session is started, and after that TaskMonitor sends the new data of these sources when it is updated.

1. The collector connects to the TCP or UDS server and sends the `Descriptor`
2. The collector sends the `CreateSession` request and receives `SetSession` with the lanes intervals and the data sources available on each lane
3. The collector sends the `StartCollecting` request with a `DataSources` message in `Request.data` listing the data sources it needs. From now it receives the requested data sources of a lane after each update of the lane
4. The collector sends the `StopCollecting` request to stop receiving data. The session can be started again with `StartCollecting`

The requested data sources should be taken from the `SessionInfo` lane sources. The sources not available on the device and the unknown values are ignored, and a warning is logged. TaskMonitor closes the connection if `StartCollecting` has no `DataSources` message or requests no valid data source. A collector which no longer needs any data sends `StopCollecting`. To change the data sources of a started session, the collector sends `StartCollecting` again with the new list, which replaces the previous one. The new selection applies from the next lane update.

```cpp
tkm::msg::collector::DataSources sources;
sources.add_sources(tkm::msg::types::SysProcStatSource);
sources.add_sources(tkm::msg::types::ProcInfoSource);

tkm::msg::collector::Request request;
request.set_id("StartCollecting");
request.set_type(tkm::msg::collector::Request_Type_StartCollecting);
request.mutable_data()->PackFrom(sources);

tkm::msg::Envelope envelope;
envelope.mutable_mesg()->PackFrom(request);
envelope.set_target(tkm::msg::Envelope_Recipient_Monitor);
envelope.set_origin(tkm::msg::Envelope_Recipient_Collector);
```

All data sources of a lane are updated at the lane interval while at least one session is started, also the ones no collector requested. Only the data the collector requested is sent. Some work which is needed only for the data sent is skipped, for example the process accounting is requested from the kernel only if a collector requested `ProcAcct`.

The collector has to send the `KeepAlive` request to keep the connection open. The connection is closed if no `KeepAlive` is received in `CollectorInactiveTimeout`, which is provided as `keep_alive_interval` in session info. This can be disabled for UDS collectors by setting `MonitorCollectorInactivity` to false. The `GetStartupData` request is available only for TCP collectors.

TaskMonitor doesn't wait for a slow collector. If the collector socket buffer is full (see `TxBufferSize`) the new data is skipped for this collector and a warning is logged.

### Application logs
If TaskMonitor is built with `WITH_LOGGER` it receives log messages from applications on the `logger.sock` Unix datagram socket created in `RuntimeDirectory`. Each datagram contains one serialized `LogEntry`. An application can use the `tkm::Logger` class from *libtaskmonitor*:

```cpp
#include <taskmonitor/taskmonitor.h>

tkm::Logger::connectLogger("MyApplication");
tkm::Logger::sendLogInfo() << "Application started";
```

The messages are buffered and sent as one `LogPackage` on each fast lane interval to the collectors with a started session which requested the `LogPackageSource` data source. The messages received while no collector requested them are dropped. The buffer is limited to the maximum size of one message (512KB), a warning is logged if messages are dropped because the buffer is full. The `pid` and `cid` fields are set by TaskMonitor to match the `ProcInfo` data.
