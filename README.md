# System Resource Monitor Kernel Module

Linux kernel module for real-time monitoring of system resources via a virtual file system `/proc`.

## 📊 Features

- **Process Monitoring**: Total, running, and sleeping processes count
- **Memory Statistics**: Total, free, available, buffers, cached, and shared memory
- **CPU Usage**: Percentage utilization for each CPU core
- **Real-time Updates**: Automatic statistics refresh every 2 seconds

## 🛠 Build & Installation

### Prerequisites
- Linux kernel 4.0+
- GCC compiler
- Kernel headers for your current kernel version

## 📁 Project Structure
monitor_module/  
├── monitor.c  
├── monitor.h  
├── Makefile  
└── README.md  

### Build the module
```bash
make
```

### Load the module
```bash
sudo insmod monitor.ko
```

### Verify module Load
```bash
lsmod | grep monitor
```

### Check system logs
```bash
sudo dmesg | tail -<num>
```

### View statistics
```bash
cat /proc/monitor_resource
```

### Unload the module
```bash
sudo rmmod monitor
```

### Clean build files
```bash
make clean
```
## 📊 Sample Output

```plaintext
System Resource Monitor
Last Update: 9291.996071944
Update Interval: 2000 ms
=======================

Processes:
  Total:     280
  Running:   1
  Sleeping:  279

Memory:
  Total:     15933 MB
  Free:      7808 MB
  Available: 11541 MB
  Buffers:   118 MB
  Cached:    3176 MB
  Shared:    81 MB

CPU Usage:
  cpu0: 4%
  cpu1: 3%
  cpu2: 2%
  cpu3: 4%
  cpu4: 2%
  cpu5: 2%
```