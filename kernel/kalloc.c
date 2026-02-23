// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

void
kinit()
{
  initlock(&kmem.lock, "kmem");  // 初始化锁
  freerange(end, (void*)PHYSTOP);  // 释放内存范围
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start); // 对齐到页边界
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE) // 遍历内存范围，释放每一页
    kfree(p);
}

// 内存局部示意图
// ┌─────────────────────────────────────┐
// │ 0x00000000                          │
// │         ↓                           │
// │    内核代码段                        │
// │    内核数据段                        │
// │         ↓                           │
// │ end → 内核结束位置 ⚠️ 不能释放此处以下 │
// │         ↓                           │
// │    可分配物理内存区                  │
// │    (kalloc/kfree 有效范围)           │
// │         ↓                           │
// │ PHYSTOP → 物理内存上限 ⚠️ 不能释放此处以上│
// │         ↓                           │
// │ 物理内存结束                        │
// └─────────────────────────────────────┘

// 链表操作示意图
// 释放前：
// kmem.freelist → [页 B] → [页 C] → NULL

// 释放页 A：
// 1. r->next = kmem.freelist  (r->next 指向页 B)
// 2. kmem.freelist = r        (链表头指向页 A)

// 释放后：
// kmem.freelist → [页 A] → [页 B] → [页 C] → NULL
// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
// 释放物理内存页
void
kfree(void *pa)
{
  struct run *r;

  // 确保释放的是整页
  // 地址不能低于内核结束地址，防止释放内核代码/数据段
  // 地址不能超过物理内存上限，防止释放无效内存
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.

// 分配一个4096字节的物理内存页

// kmem.freelist → [页1] → [页2] → [页3] → NULL
//                  ↑
//                  r (分配给调用者)
void *
kalloc(void)
{
  struct run *r;  // 指向空闲链表节点的指针

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next; // 将空闲链表的头指针更新为下一个节点
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk 填充垃圾数据
  return (void*)r;
}
