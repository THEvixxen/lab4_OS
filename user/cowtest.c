// user/cowtest.c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user.h"

int
main(void)
{
  char *p = sbrk(4096); // allocate one page
  if(p == (char*)-1){
    printf("sbrk failed\n");
    exit(1);
  }

  p[0] = 'A';
  p[1] = 0;

  int pid = fork();
  if(pid < 0){
    printf("fork failed\n");
    exit(1);
  } else if(pid == 0){
    // child: write to the page and print what it sees
    p[0] = 'B';
    printf("child: 'after write' sees '%c'\n", p[0]);
    exit(0);
  } else {
    // parent waits for child
    wait(0);
    printf("parent: 'after child exit' sees '%c' (should be 'A')\n", p[0]);
    exit(0);
  }
}
