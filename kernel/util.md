# Lab : Utils

## 如何搭建运行环境？
搭建MIT6.S081的实验环境  
https://my.feishu.cn/docs/doccnxrUYjtjuoNnAyxwajplSyf  


使用ubuntuos启动一个名为ubuntu容器  
置容器启动后的工作目录（working directory）为 /root/xv6-labs-2021  

挂载卷（volume）：将宿主机（你的 Windows 电脑）的目录映射到容器内。  
宿主机路径：F:/code/clionProjects/xv6-labs-2021  
容器内路径：/root/xv6-labs-2021  
这样你在容器里修改代码，会实时同步到你本地的 F 盘，反之亦然。  

在windows cmd中执行
```bash
docker run -it -w /root/xv6-labs-2021 -v F:/code/clionProjects/xv6-labs-2021:/root/xv6-labs-2021 --name ubuntu ubuntuos /bin/bash
```

如果你是在 Windows 上克隆的代码 并挂载进 Docker，强烈建议：
在 Windows 上设置 Git 不自动转换换行符：
```bash
git config --global core.autocrlf false
```
删除当前项目，重新克隆：
```bash
git clone git://g.csail.mit.edu/xv6-labs-2021
```

## 1. 概述

第一个lab相对容易，主要是让大家熟悉xv6和系统调用。

## 2. 代码实现

### 2.1 boot xv6

从仓库clone代码，配置好环境后，在命令行运行

```shell
make qemu
```

即可启动xv6操作系统。

### 2.2 sleep

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int 
main(int argc, char const *argv[])
{
	if (argc != 2)
	{
		fprintf(2, "Usage: sleep seconds\n");
		exit(1);
	}
	int time = atoi(argv[1]);
	sleep(time);
	
	exit(0);
}
```

直接调用sleep系统调用即可。

### 2.3 pingpong

这个lab主要是利用pipe系统调用来实现两个进程间的通信，需要注意的是记得close不需要的文件描述符。

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char const *argv[])
{
	int pid;
	int p[2];
	pipe(p);

	if (fork() == 0) // child (receive -> send)
	{
		pid = getpid();
		char buf[2];
		if (read(p[0], buf, 1) != 1)
		{
			fprintf(2, "failed to read in child\n");
			exit(1);
		}
		close(p[0]);
		printf("%d: received ping\n", pid);
		if(write(p[1], buf, 1) != 1)
		{
			fprintf(2, "failed to write in child\n");
			exit(1);
		}
		close(p[1]);
		exit(0);
	}else{			// parent (send -> receive)
		pid = getpid();
		char info[2] = "a";
		char buf[2];
		buf[1] = 0;
		if (write(p[1], info, 1) != 1)
		{
			fprintf(2, "failed to write in parent\n");
			exit(1);
		}
		// wait for child to receive ping
		close(p[1]);
		wait(0);
		if(read(p[0], buf, 1) != 1){
			fprintf(2, "failed to read in parent\n");
			exit(1);
		}
		printf("%d: received pong\n", pid);
		close(p[0]);
		exit(0);
	}
}
```

### 2.4 primes

这个lab主要利用了pipe和fork系统调用实现了一个并行化的素数筛。

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void new_proc(int p[2]){
	int prime;
	int flag;
	int n;
	close(p[1]);
	if(read(p[0], &prime, 4) != 4){
		fprintf(2, "child process failed to read\n");
		exit(1);
	}
	printf("prime %d\n", prime);

	flag = read(p[0], &n, 4);
	if(flag){
		int newp[2];
		pipe(newp);
		if (fork() == 0)
		{
			new_proc(newp);
		}else
		{
			close(newp[0]);
			if(n%prime)write(newp[1], &n, 4);
			
			while(read(p[0], &n, 4)){
				if(n%prime)write(newp[1], &n, 4);
			}
			close(p[0]);
			close(newp[1]);
			wait(0);
		}
	}
	exit(0);
}

int main(int argc, char const *argv[])
{
	int p[2];
	pipe(p);
	if (fork() == 0)
	{
		new_proc(p);
	}else
	{
		close(p[0]);
		for(int i = 2; i <= 35; i++)
		{
			if (write(p[1], &i, 4) != 4)
			{
				fprintf(2, "first process failed to write %d into the pipe\n", i);
				exit(1);
			}
		}
		close(p[1]);
		wait(0);
		exit(0);
	}
	return 0;
}
```

### 2.5 find

利用文件系统调用实现一个简单的find函数。

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

void find_helper(char const *path, char const *target)
{
	char buf[512], *p;
	int fd;
	struct dirent de;
	struct stat st;
	if((fd = open(path, 0)) < 0){
		fprintf(2, "find: cannot open %s\n", path);
		exit(1);
	}

	if(fstat(fd, &st) < 0){
		fprintf(2, "find: cannot stat %s\n", path);
		exit(1);
	}

	switch(st.type){
		case T_FILE:
			fprintf(2, "Usage: find dir file\n");
			exit(1);
		case T_DIR:
			if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
				printf("find: path too long\n");
				break;
			}
			strcpy(buf, path);
			p = buf + strlen(buf);
			*p++ = '/';
			while(read(fd, &de, sizeof(de)) == sizeof(de)){
				if (de.inum == 0 || strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
					continue;
				memmove(p, de.name, DIRSIZ);
				p[DIRSIZ] = 0;
				if(stat(buf, &st) < 0){
        			printf("find: cannot stat %s\n", buf);
        			continue;
      			}
      			if(st.type == T_DIR){
      				find_helper(buf, target);
      			}else if (st.type == T_FILE){
      				if (strcmp(de.name, target) == 0)
      				{
      					printf("%s\n", buf);
      				}
      			}
			}
			break;
	}
	close(fd);
}
int main(int argc, char const *argv[])
{
	if (argc != 3)
	{
		fprintf(2, "Usage: find dir file\n");
		exit(1);
	}

	char const *path = argv[1];
	char const *target = argv[2];
	find_helper(path, target);
	exit(0);
}
```

### 2.6 xargs

简易版的xargs实现

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h"

int readline(char *new_argv[32], int curr_argc){
	char buf[1024];
	int n = 0;
	while(read(0, buf+n, 1)){
		if (n == 1023)
		{
			fprintf(2, "argument is too long\n");
			exit(1);
		}
		if (buf[n] == '\n')
		{
			break;
		}
		n++;
	}
	buf[n] = 0;
	if (n == 0)return 0;
	int offset = 0;
	while(offset < n){
		new_argv[curr_argc++] = buf + offset;
		while(buf[offset] != ' ' && offset < n){
			offset++;
		}
		while(buf[offset] == ' ' && offset < n){
			buf[offset++] = 0;
		}
	}
	return curr_argc;
}

int main(int argc, char const *argv[])
{
	if (argc <= 1)
	{
		fprintf(2, "Usage: xargs command (arg ...)\n");
		exit(1);
	}
	char *command = malloc(strlen(argv[1]) + 1);
	char *new_argv[MAXARG];
	strcpy(command, argv[1]);
	for (int i = 1; i < argc; ++i)
	{
		new_argv[i - 1] = malloc(strlen(argv[i]) + 1);
		strcpy(new_argv[i - 1], argv[i]);
	}

	int curr_argc;
	while((curr_argc = readline(new_argv, argc - 1)) != 0)
	{
		new_argv[curr_argc] = 0;
		if(fork() == 0){
			exec(command, new_argv);
			fprintf(2, "exec failed\n");
			exit(1);
		}
		wait(0);
	}
	exit(0);
}
```

## 3. xv6构建和运行过程详解

一个典型的 xv6 操作系统（RISC-V 版本） 的构建和运行过程。下面我将逐段解释其含义：

### 1. 编译内核入口汇编文件

```bash
riscv64-unknown-elf-gcc -c -o kernel/entry.o kernel/entry.S
```

使用 RISC-V 交叉编译器 riscv64-unknown-elf-gcc 编译汇编文件 kernel/entry.S。

-c 表示只编译不链接，生成目标文件 entry.o。

这是内核的启动入口点（通常包含 _start 符号），负责设置初始寄存器、栈等。

### 2. 编译 C 语言内核启动代码

```bash
riscv64-unknown-elf-gcc -Wall -Werror -O -fno-omit-frame-pointer -ggdb -DSOL_UTIL -MD -mcmodel=medany -ffreestanding -fno-common -nostdlib -mno-relax -I. -fno-stack-protector -fno-pie -no-pie -c -o kernel/start.o kernel/start.c
```

编译 kernel/start.c，这是用 C 写的内核初始化代码（如 main() 函数）。

关键选项说明：

-ffreestanding -nostdlib：不依赖标准 C 库（因为这是操作系统内核）。

-mcmodel=medany：使用适合内核的中等代码模型（地址范围较大）。

-ggdb：保留调试信息。

-fno-omit-frame-pointer：便于调试栈回溯。

-mno-relax：禁用链接时优化，避免地址重定位问题（对 xv6 很重要）。

### 3. 链接用户程序 _zombie

```bash
riscv64-unknown-elf-ld -z max-page-size=4096 -N -e main -Ttext 0 -o user/_zombie user/zombie.o ...
```

使用链接器 ld 将多个 .o 文件（如 zombie.o, ulib.o 等）链接成用户程序 _zombie。

-Ttext 0：将代码段（text segment）加载到虚拟地址 0（xv6 用户程序从 0 开始）。

-e main：入口点为 main 函数。

-N：使 text 和 data 段可读写（简化内存管理）。

-z max-page-size=4096：设置页大小为 4KB（与 RISC-V 页表一致）。

注意：xv6 用户程序被设计为加载到低地址（0x0），由内核通过 exec 系统调用加载并重定位。

### 4. 生成反汇编和符号表

```bash
riscv64-unknown-elf-objdump -S user/_zombie > user/zombie.asm
riscv64-unknown-elf-objdump -t user/_zombie | sed ... > user/zombie.sym
```

objdump -S：生成带源码的反汇编（用于调试）。

objdump -t + sed：提取符号表（函数/全局变量地址），供内核或调试使用。

### 5. 创建文件系统镜像 fs.img

```bash
mkfs/mkfs fs.img README user/_cat user/_echo ... user/_zombie
```

调用 mkfs 工具，将指定文件（如 _sh, _ls, _zombie 等）打包进 fs.img。

这是 xv6 的简易文件系统镜像，将在 QEMU 中作为磁盘挂载。

输出：
```
text
nmeta 46 (boot, super, log blocks 30 inode blocks 13, bitmap blocks 1) blocks 954 total 1000
balloc: first 591 blocks have been allocated
balloc: write bitmap block at sector 45
```

表示文件系统结构：

共 1000 个块（每个块 1KB？或 4KB？取决于实现）。

元数据占 46 块（包括超级块、日志、inode 表、位图等）。

已分配 591 个数据块。

位图（记录哪些块已用）写入磁盘第 45 扇区。

### 6. 启动 QEMU 模拟 RISC-V 虚拟机

```bash
qemu-system-riscv64 -machine virt -bios none -kernel kernel/kernel -m 128M -smp 3 -nographic \
  -drive file=fs.img,if=none,format=raw,id=x0 \
  -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
```

启动 RISC-V 64 位虚拟机：

-machine virt：使用 QEMU 的通用 RISC-V 虚拟平台。

-bios none：不使用 BIOS，直接跳转到 -kernel 指定的内核。

-kernel kernel/kernel：加载编译好的 xv6 内核。

-m 128M：分配 128MB 内存。

-smp 3：启动 3 个 CPU 核心（hart = hardware thread）。

-nographic：禁用图形界面，输出到终端。

-drive ... -device ...：将 fs.img 作为 virtio 块设备挂载（xv6 通过 virtio 访问磁盘）。

### 7. xv6 内核启动输出

```
text
xv6 kernel is booting

hart 2 starting
hart 1 starting
init: starting sh
```

内核成功启动。

多核支持：除了主核（hart 0，未显示），hart 1 和 hart 2 也已启动（共 3 核）。

内核启动后，会运行用户空间的第一个进程 init。

init 会读取 /etc/rc 或直接启动 shell（在 xv6 中通常是 sh）。

最后一行 init: starting sh 表示 shell 已启动，系统进入交互状态。

## 总结

整个过程是：

编译 xv6 内核和用户程序；

打包 用户程序到文件系统镜像；

用 QEMU 模拟 RISC-V 硬件，加载内核和磁盘；

xv6 成功启动多核系统，并运行 shell。

你现在应该看到一个 xv6 $  或  $  提示符，可以输入命令如 ls, cat README 等。
