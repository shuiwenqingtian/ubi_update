# UBI 升级和损坏检查指南

## 概述

本指南介绍如何使用 C++ 语言将 UBI 镜像升级到 UBI 分区，以及如何检查 UBI 分区是否损坏。

## 目录结构

- `ubi_upgrade_example.cpp` - C++ 示例程序
- `Makefile.ubi_example` - 编译 Makefile
- `UBI_UPGRADE_GUIDE.md` - 本文档

## 编译示例程序

在 Linux 环境下编译：

```bash
make -f Makefile.ubi_example
```

或者直接使用 g++ 编译：

```bash
g++ -std=c++11 -Wall -O2 -o ubi_upgrade_example ubi_upgrade_example.cpp
```

## 使用方法

### 1. 升级 UBI 镜像

```bash
./ubi_upgrade_example upgrade /dev/ubi0_0 my_image.ubi
```

其中：
- `/dev/ubi0_0` 是 UBI 卷设备路径
- `my_image.ubi` 是要写入的 UBI 镜像文件

### 2. 检查 UBI 分区是否损坏

```bash
./ubi_upgrade_example check /dev/ubi0_0
```

## 工作原理

### UBI 镜像升级原理

根据 Linux 内核源码（`drivers/mtd/ubi/upd.c`），UBI 卷升级的工作流程如下：

1. **设置更新标记**：内核首先在卷表中设置更新标记（update marker），表明卷正在被更新
2. **擦除卷**：擦除卷上的所有逻辑擦除块（LEB）
3. **写入数据**：按块写入新的镜像数据
4. **清除更新标记**：全部数据写入成功后，清除更新标记
5. **校验数据**：对于静态卷，自动校验 CRC

如果升级过程中断电或失败，更新标记会保留，下次挂载时 UBI 会知道卷处于损坏状态，需要重新升级。

### 损坏检查原理

- **更新标记检测**：如果更新标记被设置，说明上次更新未完成，卷处于损坏状态
- **读取测试**：尝试读取卷数据，如果读取失败（EBADF 等错误），表明卷可能损坏
- **CRC 校验**：对于静态卷，内核在读取时会自动校验 CRC

## 内核代码参考

主要相关的内核文件位于 `linux/drivers/mtd/ubi/` 目录：

- `upd.c` - 实现 UBI 卷更新功能
- `cdev.c` - 实现用户空间 ioctl 接口
- `misc.c` - 包含 `ubi_check_volume()` 函数用于检查静态卷完整性
- `ubi.h` - UBI 核心数据结构定义

### 关键 ioctl 命令

- `UBI_IOCVOLUP` - 开始卷更新（定义在 `<mtd/ubi-user.h>`）

## 注意事项

1. **权限要求**：需要 root 权限来操作 UBI 设备
2. **原子性**：UBI 升级设计为原子操作，失败后可以安全重试
3. **备份**：升级前建议先备份重要数据
4. **静态卷 vs 动态卷**：
   - 静态卷（static volume）有 CRC 校验，升级后会自动验证
   - 动态卷（dynamic volume）不做自动校验，需要应用层自己保证数据完整性

## 其他 UBI 工具

除了本示例程序，您也可以使用 mtd-utils 包中的工具：

- `ubiupdatevol` - 专门用于 UBI 卷更新
- `ubinfo` - 显示 UBI 设备信息
- `ubiattach` / `ubidetach` - 挂载/卸载 UBI 设备
- `ubimkvol` / `ubirmvol` - 创建/删除 UBI 卷

安装 mtd-utils（Debian/Ubuntu）：
```bash
sudo apt-get install mtd-utils
```

## 示例：使用 ubiupdatevol

```bash
# 等效于本示例程序的功能
ubiupdatevol /dev/ubi0_0 my_image.ubi
```
