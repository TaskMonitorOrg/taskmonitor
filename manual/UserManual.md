# User Manual
This manual will describe how to use TaskMonitor system components to collect and analyse data from a target system

## Precondition
We assume the TaskMonitor service is installed and running on a Linux based target. This can be a real hardware (embedded device or Linux machine) or a virtual machine. We will refer to this device as _the target_.

The TaskMonitor target device should be running with the following settings:
1. Profiling mode is enabled (see [taskmonitor.conf:L69](../config/taskmonitor.conf.in#L69))
2. TCP server is enabled (assume default port 3357, [taskmonitor.conf:L109](../config/taskmonitor.conf.in#L109))
3. Target device can accept connections on TaskMonitor TCP port (check device firewall configuration) 

## Data acquisition
The first step is to collect data from the target. There are currently two tools available:
1. [TkmReader](https://github.com/TaskMonitorOrg/tkmreader)
2. [TkmViewer](https://github.com/TaskMonitorOrg/tkmviewer)

### TkmReader
This data aquisition tool can be used to collect data from a single device. It can output data in SQLite3 or PostgreSQL database or JSON (one object per line). For the purpose of this manual we will focus on SQLite3 data output since the visualization tools are easier to use. Follow the instructions to install TkmReader from projects page.   

#### Example
We want to collect data from a target device on local network with address _192.168.200.9_ listening on default port _3357_. We will name this device _rpi4dev_ and we are only interested in SQLite3 database output format which should be stored on host path _/var/cache/tkm-collector/data.tkm.db_. To collect data we need to execute the following command on the host machine:
```
# tkmreader --init --verbose --name rpi4dev --address 192.168.200.9 --database /var/cache/tkm-collector/data.tkm.db
```
The `--init` option drops the existing tables from the database first. Remove it to keep the previous recordings and add a new session to the same database.

You can check tkmreader help for CLI arguments:
```
# tkmreader --help
TaskMonitorReader: read and store data from taskmonitor service

Usage: tkmreader [OPTIONS]

Options:
  -h, --help  Print help

General:
  -n, --name <NAME>        Device name [default: unknown]
  -a, --address <ADDRESS>  Device IP address or host name [default: localhost]
  -p, --port <PORT>        Device TCP port (N or N/tcp) [default: 3357]
  -t, --timeout <TIMEOUT>  Seconds (>= 3) without data before the session is dropped and the connection retried [default: 3]
  -s, --strict             Stop if the device's libtkm version differs from this reader's
  -v, --version            Print version information
  -x, --verbose            Print debug messages

Output:
  -i, --init                 Force output initialization: drop the existing database tables first
  -d, --database <PATH|URL>  Output database: SQLite file or postgresql:// URL. If not set, DB output is disabled
  -j, --json <PATH|stdout>   Output JSON file, or 'stdout'. If not set, JSON output is disabled
      --tui                  Show the live terminal UI while recording

Database: an SQLite file path or postgresql://USER[:PASSWORD]@HOST[:PORT]/DBNAME
(the password can also come from PGPASSWORD).
JSON: a file path (appended to, one object per line) or 'stdout'.
```
The version of tkmreader and of the libtaskmonitor interface it uses are printed with `--version`:
```
# tkmreader --version
tkmreader: 2.0.0-beta1 libtkm: 1.4.1
```
Since the verbose mode is enabled the handshake with the target device will be visible on the standard error output. After the session is accepted, the target device sends the data for each lane at the interval set in its configuration. Use _Ctrl-C_ to stop the recording:
```
[2026-12-17T11:18:13Z INFO  tkmreader::outputs] database /var/cache/tkm-collector/data.tkm.db initialized
[2026-12-17T11:18:13Z INFO  tkmreader::reader] connecting to 192.168.200.9:3357
[2026-12-17T11:18:13Z INFO  tkmreader::reader] connected to 192.168.200.9:3357, requesting session
[2026-12-17T11:18:13Z INFO  tkmreader::reader] monitor accepted session with id: 2471191924380133549
[2026-12-17T11:18:13Z DEBUG tkmreader::reader] lane fast every 1s: [SysProcStat, SysProcMemInfo, LogPackage]
[2026-12-17T11:18:13Z DEBUG tkmreader::reader] lane pace every 5s: [ProcInfo, ContextInfo, ProcEvent, SysProcPressure, SysProcDiskStats]
[2026-12-17T11:18:13Z DEBUG tkmreader::reader] lane slow every 10s: [ProcAcct, SysProcBuddyInfo, SysProcWireless, SysProcVmStat]
[2026-12-17T11:18:13Z INFO  tkmreader::reader] reading data started for session: 2471191924380133549
[2026-12-17T11:18:35Z INFO  tkmreader::reader] signal received, stopping
[2026-12-17T11:18:35Z INFO  tkmreader::reader] 241 samples received
```

To see the live data in the terminal while recording use the `--tui` option.

### TkmViewer
This graphical tool connects to a device, shows its data live and records each connection as a session in a SQLite3 or PostgreSQL database. Follow the instructions to install TkmViewer from the [project page](https://github.com/TaskMonitorOrg/tkmviewer).

## Data visualization
Since data is stored in SQL and JSON output formats as time series the user is free to chose any visualization tool available for these formats. We propose the following tools:

1. [Grafana](https://grafana.com/)
2. [DB Browswer for SQLite](https://sqlitebrowser.org/)
3. [TkmViewer](https://github.com/TaskMonitorOrg/tkmviewer)

### Live monitor with Grafana
A powerful method to visualize data from a live target is to use Grafana with SQLite3 plugin.

#### Install Grafana
Grafana can be installed as a docker container. We need to bind mount the path where SQLite database output is stored inside the container.

```
# docker run -d --name=grafana -p 3000:3000 -v /var/cache/tkm-collector:/tkm-collector grafana/grafana-oss
```

#### Install SQLite3 datasource
Follow the instructions to install SQLite3 datasource plugin for Grafana: [SQLite3 Datasource](https://grafana.com/grafana/plugins/frser-sqlite-datasource)

#### Configure SQLite3 datasource
In Grafana add a new SQLite datasouce named _SQLite_ with the following settings:

* Path: `/tkm-collector/data.tkm.db`
* Path Prefix: `file:`
* Path Options: `mode=ro&_ignore_check_constrains=1&immutable=1`
* Secure Path Options:

Please note that Path option is pointing to the target bind mount directory for the output file. The tkmreader output will be open in read only mode by this data source.

#### Import and customize sample dashboard
For reference download and import the dashboard provided for RPI4 target device. You can customize this dashboard for your specific target by editing the SQL queries for each panel if needed. You can find the dashboard here: [RPI4 Dashboard Sample](./assets/RPI4-1671016536308.json)

#### Start data collector
Grafana dashboard for target device setup is complete. You can start _tkmreader_ to collect the data. The dashboard will show live data:

<img src="./assets/TaskMonitor-RPI4-Dashboard_Screenshot1.png" alt="Grafana Dashboard" width="800"/>

### Offline data visualization with SqliteBrowser
The output data from tkmreader is a timeseries structured in several tables. Each target data source is stored in one table which can be queried using SQL.
Data can be visualized directly from table or queried using SQL for complex scenarios.

<img src="./assets/TaskMonitor-RPI4-SQLiteBrowser_Screenshot1.png" alt="Grafana Dashboard" width="800"/>

#### Useful SQL scripts
Here are some useful SQL sample query: 
+ [System CPU usage](./assets/tkm_system_cpu_usage.sql)
+ [System Memory usage](./assets/tkm_system_mem_usage.sql)
+ [System Pressure information](./assets/tkm_system_psi_usage.sql)
+ [Process CPU usage](./assets/tkm_process_cpu_usage.sql)
+ [Process Memory usage](./assets/tkm_process_mem_usage.sql)

#### DB Browser Project
Sample project for DB browser: 
+ [DB Browser Project](./assets/tkm_dbbrowser_sample_project.sqbpro)
