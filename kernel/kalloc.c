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

struct {
  struct spinlock lock;
  int ref[PHYSTOP / PGSIZE];   // one reference count per physical page
} page_ref;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&page_ref.lock, "pageref");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE) {
    struct run *r = (struct run*)p;

    acquire(&kmem.lock);
    r->next = kmem.freelist;
    kmem.freelist = r;
    release(&kmem.lock);

    acquire(&page_ref.lock);
    page_ref.ref[(uint64)p >> PGSHIFT] = 0;
    release(&page_ref.lock);
  }
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if((uint64)pa % PGSIZE || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  uint64 idx = (uint64)pa >> PGSHIFT;

  // decrement the refcount and only free if it becomes 0
  acquire(&page_ref.lock);
  if(--page_ref.ref[idx] > 0) {
    // still referenced: do not free physical page yet
    release(&page_ref.lock);
    return;
  }
  // now ref went to 0: proceed to actually free
  release(&page_ref.lock);

  // fill with junk to catch dangling refs.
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
void*
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r){
    memset((char*)r, 5, PGSIZE);
    // initialize refcount to 1
    acquire(&page_ref.lock);
    page_ref.ref[(uint64)r >> PGSHIFT] = 1;
    release(&page_ref.lock);
  }
  return (void*)r;
}

// Reference helpers used by VM code
void
inc_ref(uint64 pa)
{
  uint64 idx = pa >> PGSHIFT;
  acquire(&page_ref.lock);
  page_ref.ref[idx]++;
  release(&page_ref.lock);
}

int
dec_ref(uint64 pa)
{
  uint64 idx = pa >> PGSHIFT;
  int v;
  acquire(&page_ref.lock);
  v = --page_ref.ref[idx];
  release(&page_ref.lock);
  return v;
}

int
get_ref(uint64 pa)
{
  int v;
  uint64 idx = pa >> PGSHIFT;
  acquire(&page_ref.lock);
  v = page_ref.ref[idx];
  release(&page_ref.lock);
  return v;
}
