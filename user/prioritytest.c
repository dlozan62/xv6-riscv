#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#define NWORKERS 3
#define WORK 10000000

int
main(void)
{
  int i;
  int pid;
  int ready[2];
  int release[2];
  int events[2];
  int data[2];
  int priorities[NWORKERS] = {49, 30, 10};
  char token;
  volatile uint n;

  printf("\n Priority Scheduler Execution Test \n");

  printf("Expected execution order: 49 -> 30 -> 10\n");

  if (pipe(ready) < 0 ||
      pipe(release) < 0 ||
      pipe(events) < 0) {
    printf("pipe failed\n");
    exit(1);
  }

  // Create workers with different priorities.
  for (i = 0; i < NWORKERS; i++) {
    pid = fork();

    if (pid < 0) {
      printf("fork failed\n");
      exit(1);
    }

    if (pid == 0) {
      int priority = priorities[i];

      close(ready[0]);
      close(release[1]);
      close(events[0]);

      if (setpriority(priority) < 0) {
        printf("setpriority failed\n");
        exit(1);
      }

      // Tell parent this worker is ready.
      token = 'R';
      write(ready[1], &token, 1);
      close(ready[1]);

      // Wait until parent releases all workers.
      if (read(release[0], &token, 1) != 1)
        exit(1);

      close(release[0]);

      // Report worker starting.
      data[0] = getpid();
      data[1] = getpriority();
      write(events[1], data, sizeof(data));

      // Consume CPU time.
      for (n = 0; n < WORK; n++)
        ;

      // Report worker finishing.
      data[0] = getpid();
      data[1] = -priority;
      write(events[1], data, sizeof(data));

      close(events[1]);
      exit(0);
    }
  }

  close(ready[1]);
  close(release[0]);
  close(events[1]);

  // Wait until all workers are ready.
  for (i = 0; i < NWORKERS; i++)
    read(ready[0], &token, 1);

  close(ready[0]);

  printf("\nAll workers ready.\n");
  printf("Releasing workers...\n\n");

  // Release all workers.
  for (i = 0; i < NWORKERS; i++) {
    token = 'G';
    write(release[1], &token, 1);
  }

  close(release[1]);

  printf(" Execution Order \n");

  // Record execution events.
  for (i = 0; i < NWORKERS * 2; i++) {
    if (read(events[0], data, sizeof(data)) != sizeof(data)) {
      printf("Failed to read execution event\n");
      break;
    }

    if (data[1] >= 0) {
      printf("START  PID %d | Priority %d\n",
             data[0], data[1]);
    } else {
      printf("FINISH PID %d | Priority %d\n",
             data[0], -data[1]);
    }
  }

  close(events[0]);

  // Wait for all children.
  for (i = 0; i < NWORKERS; i++)
    wait(0);

  printf("\nPriority scheduler test complete.\n");

  exit(0);
}

