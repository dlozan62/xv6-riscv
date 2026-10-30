
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/pstat.h"
#include "user/user.h"

#define NWORKERS 2
#define WORK 100000000

// Get the waiting age of a process using getprocs().
int
get_process_age(int pid)
{
  struct pstat processes[NPROC];
  int count = getprocs(processes);
  int i;

  for (i = 0; i < count; i++) {
    if (processes[i].pid == pid) {
      return uptime() - processes[i].readytime;
    }
  }

  return -1;
}

int
main(void)
{
  int i;
  int pid;
  int ready[2];
  int release[2];
  int events[2];
  int data[7];

  int priorities[NWORKERS] = {49, 5};

  int start_times[NWORKERS] = {-1, -1};
  int finish_times[NWORKERS] = {-1, -1};

  int creation_time;
  int release_time;
  int total_response = 0;
  int total_turnaround = 0;

  char token;
  volatile uint n;

  printf("\n Priority Scheduler Aging Test \n");
  printf("High priority: 49\n");
  printf("Low priority: 5\n");

  if (pipe(ready) < 0 ||
      pipe(release) < 0 ||
      pipe(events) < 0) {
    printf("pipe failed\n");
    exit(1);
  }

  creation_time = uptime();

  // Create workers.
  for (i = 0; i < NWORKERS; i++) {
    pid = fork();

    if (pid < 0) {
      printf("fork failed\n");
      exit(1);
    }

    if (pid == 0) {
      int priority = priorities[i];
      int age;
      int effective_priority;

      close(ready[0]);
      close(release[1]);
      close(events[0]);

      if (setpriority(priority) < 0)
        exit(1);

      // Tell parent worker is ready.
      token = 'R';
      write(ready[1], &token, 1);
      close(ready[1]);

      // Wait for release.
      if (read(release[0], &token, 1) != 1)
        exit(1);

      close(release[0]);

      // Calculate actual waiting age.
      age = get_process_age(getpid());

      // Calculate effective priority.
      effective_priority = priority + age;

      if (effective_priority > 99)
        effective_priority = 99;

      // Record start event.
      data[0] = 1;
      data[1] = getpid();
      data[2] = priority;
      data[3] = uptime();
      data[4] = i;
      data[5] = age;
      data[6] = effective_priority;

      write(events[1], data, sizeof(data));

      // Consume CPU time.
      for (n = 0; n < WORK; n++)
        ;

      // Record finish event.
      data[0] = 2;
      data[1] = getpid();
      data[2] = priority;
      data[3] = uptime();
      data[4] = i;
      data[5] = 0;
      data[6] = 0;

      write(events[1], data, sizeof(data));

      close(events[1]);
      exit(0);
    }
  }

  close(ready[1]);
  close(release[0]);
  close(events[1]);

  // Wait until both workers are ready.
  for (i = 0; i < NWORKERS; i++)
    read(ready[0], &token, 1);

  close(ready[0]);

  printf("\nBoth workers are ready.\n");
  printf("Releasing workers...\n\n");

  release_time = uptime();

  // Release workers.
  for (i = 0; i < NWORKERS; i++) {
    token = 'G';
    write(release[1], &token, 1);
  }

  close(release[1]);

  printf(" Execution Events \n");

  // Read execution events.
  for (i = 0; i < NWORKERS * 2; i++) {
    if (read(events[0], data, sizeof(data)) != sizeof(data)) {
      printf("Failed to read event\n");
      break;
    }

    if (data[0] == 1) {
      start_times[data[4]] = data[3];

      printf("\nSTART PID %d\n", data[1]);
      printf("  Original Priority: %d\n", data[2]);
      printf("  Waiting Age:       %d ticks\n", data[5]);
      printf("  Effective Priority: %d\n", data[6]);
      printf("  Start Time:        %d ticks\n", data[3]);
    }
    else {
      finish_times[data[4]] = data[3];

      printf("\nFINISH PID %d\n", data[1]);
      printf("  Original Priority: %d\n", data[2]);
      printf("  Finish Time:       %d ticks\n", data[3]);
    }
  }

  close(events[0]);

  // Wait for children.
  for (i = 0; i < NWORKERS; i++)
    wait(0);

  printf("\n Performance Results \n");

  for (i = 0; i < NWORKERS; i++) {
    int response = start_times[i] - release_time;
    int turnaround = finish_times[i] - creation_time;

    printf("\nPriority %d:\n", priorities[i]);
    printf("  Response Time:   %d ticks\n", response);
    printf("  Turnaround Time: %d ticks\n", turnaround);

    total_response += response;
    total_turnaround += turnaround;
  }

  printf("\nAverage Response Time: %d ticks\n",
         total_response / NWORKERS);

  printf("Average Turnaround Time: %d ticks\n",
         total_turnaround / NWORKERS);

  printf("\nAging test complete.\n");

  exit(0);
}

