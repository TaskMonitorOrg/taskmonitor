# TaskMonitor
Monitor and report performance indicators from embedded target systems

<img src="./manual/assets/TaskMonitor-RPI4-Dashboard_Screenshot1.png" alt="Grafana Dashboard" width="800"/>

## Description
**TaskMonitor** is a system daemon that collects performance indicators and sends the data out from the system for processing. 
As part of the project group a set of tools is provided to store and process the output data.

### Components
| Component | Location | Description |
| ------ | ------ | ------ |
| taskmonitor | https://github.com/TaskMonitorOrg/taskmonitor | System daemon running on target system (this project) |
| libtaskmonitor | https://github.com/TaskMonitorOrg/libtaskmonitor | Protobuf interfaces to communicate with the daemon |
| tkmreader | https://github.com/TaskMonitorOrg/tkmreader | A simple reader that output data in SQLite and JSON formats |
| tkmviewer | https://github.com/TaskMonitorOrg/tkmviewer | A live viewer and recorder that stores data in SQLite and PostgreSQL databases |

## Documentation
For more information about TaskMonitor check the manuals:   
    
* [User Manual](./manual/UserManual.md "User Manual")   
* [Developer Manual](./manual/DevelManual.md "Developer Manual")

## Download
Clone this repository with submodules:    
`# git clone --recurse-submodules https://github.com/TaskMonitorOrg/taskmonitor.git`

## Dependencies
TaskMonitor depends on the following libraries

| Library | Reference | Info |
| ------ | ------ | ------ |
| libnl3 | https://www.infradead.org/~tgr/libnl | Used for netlink interfaces to taskstats if WITH_PROC_ACCT is enabled |
| libtaskmonitor | https://github.com/TaskMonitorOrg/libtaskmonitor | TaskMonitor interfaces |
| protobuf | https://developers.google.com/protocol-buffers | Data serialization (libtaskmonitor dependency) |
| libsystemd | https://github.com/systemd/systemd/tree/main/src/libsystemd | Optional if WITH_SYSTEMD is ON |

## Build
### Build time options

| Option | Default | Info |
| ------ | ------ | ------ |
| WITH_SYSTEMD | ON | Enable systemd service, watchdog and journald support |
| WITH_STARTUP_DATA | ON | Support startup data cache with timeout |
| WITH_PROC_EVENT | ON | Enable ProcEvent module and support for event based process list|
| WITH_PROC_ACCT | ON | Enable ProcAcct module to provide TASKSTATS data |
| WITH_LOGGER | ON | Enable SystemLogger to receive log messages from applications and send them to collectors. Also builds the tkmlogadapter tool |
| WITH_LXC | OFF | Use liblxc to set the context name for containers |
| WITH_TESTS | OFF | Build gtests for testing and coverage |
| WITH_GCOV | OFF | Build with gcov coverage support (requires lcov) |
| WITH_INSTALL_CONFIG | ON | Install default taskmonitor.conf on target |
| WITH_INSTALL_LICENSE | ON | Install license file on target for QA checks |

### Local Build
> mkdir build && cd build && cmake .. && make

### Code Coverage
To generate code coverage reports, build with `WITH_GCOV` enabled:

```bash
# Configure and build with coverage
mkdir build && cd build
cmake -DWITH_TESTS=ON -DWITH_GCOV=ON -DCMAKE_BUILD_TYPE=Debug ..
make

# Run the tests
ctest --output-on-failure

# Generate coverage report
lcov --capture --directory . --output-file coverage.info --include "*/source/*"
genhtml coverage.info --output-directory coverage_report

# View the report
# Open coverage_report/index.html in a browser
```

## Execute
The service needs elevated capabilities.    
  
To start in manually:    
> sudo taskmonitor -c /etc/taskmonitor.conf   

As a systemd service if WITH_SYSTEMD is ON:    
> sudo systemctl enable --now taskmonitor.service`

## Send logs to TaskMonitor
If WITH_LOGGER is ON the `tkmlogadapter` tool is installed in the bin directory. It sends logs from other sources to the running TaskMonitor service.

Send each line read from standard input as a log entry:
```
echo 'This is my log line' | tkmlogadapter --input STDIN --app echo --prio Info
```

Send the new entries from the systemd journal until the tool is stopped (requires WITH_SYSTEMD):
```
sudo tkmlogadapter --input JOURNALD
```

Send the messages forwarded by a local syslogd, e.g. busybox `syslogd -R 127.0.0.1:514`, until the tool is stopped:
```
sudo tkmlogadapter --input SYSLOGD
```

| Argument | Default | Info |
| ------ | ------ | ------ |
| --input, -i | | Input type: STDIN, JOURNALD or SYSLOGD (required) |
| --app, -a | | Application name (required for STDIN, not accepted for the other inputs) |
| --prio, -p | Info | Log level: Verbose, Debug, Info, Notice, Warn, Error, Fatal (not accepted for JOURNALD and SYSLOGD) |
| --address, -A | 127.0.0.1:514 | UDP address to receive the syslogd messages: host:port, [IPv6]:port or host for port 514 (only for SYSLOGD) |
| --socket, -s | /run/taskmonitor/logger.sock | TaskMonitor logger socket path |

The exit code is not 0 if some of the entries could not be sent.

The journal fields are mapped to the log entry as follows:

| Log entry | Journal |
| ------ | ------ |
| app_name | `SYSLOG_IDENTIFIER`, or `_COMM` if missing |
| cpid | `_PID`, or `SYSLOG_PID` if missing. It is 0 for kernel messages |
| prio | `PRIORITY`: emerg, alert and crit are sent as Fatal |
| message | `MESSAGE`, truncated to 64KB |
| system_time_sec, monotonic_time_sec | Time when the entry was received by journald |

Notes:
- TaskMonitor sets the `pid` field in all log entries to the PID of the process connected to the logger socket, which is `tkmlogadapter` for the journal entries. Use the `cpid` field to identify the application.
- Only the entries which the user is allowed to read are sent. Run as root or as a member of the `systemd-journal` group to send the system entries.

The syslog messages have the format `<PRI>Mmm dd hh:mm:ss TAG[PID]: MESSAGE` and are mapped to the log entry as follows:

| Log entry | Syslog |
| ------ | ------ |
| app_name | `TAG`, or `unknown` if missing |
| cpid | `PID`, or 0 if missing |
| prio | Level from `PRI`: emerg, alert and crit are sent as Fatal. Notice if `PRI` is missing |
| message | The text after the tag |
| system_time_sec | The local time from the message, or the receive time if missing. The year is not provided, the time is considered from the last year if it is in the future |
| monotonic_time_sec | The receive time |

Notes:
- Listening on port 514 requires root or the `CAP_NET_BIND_SERVICE` capability.
- Busybox syslogd forwards the messages as received from the applications, without hostname. It truncates them to `CONFIG_FEATURE_SYSLOGD_READ_BUFFER_SIZE` (256 bytes by default).
- A message forwarded with hostname, as other syslogd implementations do, is not parsed: the application name is `unknown` and the message includes the header.

## Output sample
You can find bellow a short log sample on a Raspberry Pi4 target device

### Syslog output
```
Okt 05 07:33:13 rpi4dev systemd[1]: Started TaskMonitor Service.
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Logging open for TaskMonitor
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Profiling mode enabled
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Update lanes interval fast=1000000 pace=5000000 slow=10000000
Okt 05 07:33:14 rpi4dev taskmonitor[813]: TCPServer listening on port: 3357
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Control server listening on /run/taskmonitor/taskmonitor.sock
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Startup data will expire in 60000000 usec
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Netlink buffers msgBufferSize=1048576 txBufferSize=524288 rxBufferSize=524288
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Read existing proc entries
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=1 name=systemd context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=2 name=kthreadd context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=3 name=rcu_gp context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=4 name=rcu_par_gp context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=5 name=netns context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=6 name=kworker/0:0-events context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=7 name=kworker/0:0H-events_highpri context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=8 name=kworker/u8:0-events_unbound context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=9 name=mm_percpu_wq context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=10 name=rcu_tasks_kthre context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=11 name=rcu_tasks_rude_ context=root
Okt 05 07:33:14 rpi4dev taskmonitor[813]: Add process monitoring for pid=12 name=rcu_tasks_trace context=root
...
```

### Systemd status

```
● taskmonitor.service - TaskMonitor Service
     Loaded: loaded (/etc/systemd/system/taskmonitor.service; enabled; vendor preset: enabled)
     Active: active (running) since Sat 2025-10-15 10:08:52 CEST; 1 week 5 days ago
   Main PID: 813 (taskmonitor)
      Tasks: 1 (limit: 8885)
     Memory: 10.3M
        CPU: 1h 58min 14.496s
     CGroup: /system.slice/taskmonitor.service
             └─813 /usr/sbin/taskmonitor -c /etc/taskmonitor.conf

Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[gid]: process_pid=76007 process_tgid=76007 rgid=0 egid=0
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[fork]: parent_pid=76007 parent_tgid=76007 child_pid=76008 child_tgid=76008
Okt 28 09:35:13 rpi4dev taskmonitor[813]: Add process monitoring for pid=76008 name=sudo context=root
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[fork]: parent_pid=76008 parent_tgid=76008 child_pid=76009 child_tgid=76009
Okt 28 09:35:13 rpi4dev taskmonitor[813]: Add process monitoring for pid=76009 name=sudo context=root
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[uid]: process_pid=76009 process_tgid=76009 ruid=0 euid=0
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[exec]: process_pid=76009 process_tgid=76009
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[fork]: parent_pid=76009 parent_tgid=76009 child_pid=76010 child_tgid=76010
Okt 28 09:35:13 rpi4dev taskmonitor[813]: Add process monitoring for pid=76010 name=(pager) context=root
Okt 28 09:35:13 rpi4dev taskmonitor[813]: proc.event[exec]: process_pid=76010 process_tgid=76010
```