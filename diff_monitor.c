#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>

#define MAX_THREADS 4096

typedef struct {
    int tid;
    char state;
    char name[64];
} ThreadInfo;

int get_threads(int pid, ThreadInfo *list) {
    char task_path[256];
    snprintf(task_path, sizeof(task_path), "/proc/%d/task", pid);

    DIR *dir = opendir(task_path);
	    if (!dir) return -1; // Process exited

    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < MAX_THREADS) {
        if (!isdigit(entry->d_name[0])) continue;

        int tid = atoi(entry->d_name);
        char stat_path[512];
        snprintf(stat_path, sizeof(stat_path), "%s/%d/stat", task_path, tid);

        FILE *fp = fopen(stat_path, "r");
        if (fp) {
            // /proc/[pid]/stat format: pid (comm) state ...
            int parsed_tid;
            char comm[64] = {0};
            char state = '?';
            if (fscanf(fp, "%d (%63[^)]) %c", &parsed_tid, comm, &state) == 3) {
                list[count].tid = tid;
                list[count].state = state;
                strncpy(list[count].name, comm, sizeof(list[count].name) - 1);
                count++;
            }
            fclose(fp);
        }
    }
    closedir(dir);
    return count;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <PID>\n", argv[0]);
        return 1;
    }

    int pid = atoi(argv[1]);
    ThreadInfo prev[MAX_THREADS], curr[MAX_THREADS];
    int prev_count = 0;

    printf("Monitoring PID %d (10ms resolution, event-diff mode)...\n", pid);

    while (1) {
        int curr_count = get_threads(pid, curr);
        if (curr_count < 0) {
            printf("[EXIT] Main process PID %d terminated.\n", pid);
            break;
        }

        // Check for new threads or state changes
        for (int i = 0; i < curr_count; i++) {
            int found = 0;
            for (int j = 0; j < prev_count; j++) {
                if (curr[i].tid == prev[j].tid) {
                    found = 1;
                    if (curr[i].state != prev[j].state) {
                        printf("[STATE] TID %-6d (%s): %c -> %c\n",
                               curr[i].tid, curr[i].name, prev[j].state, curr[i].state);
                    }
                    break;
                }
            }
            if (!found) {
                printf("[SPAWN] TID %-6d (%s) [State: %c]\n",
                       curr[i].tid, curr[i].name, curr[i].state);
            }
        }

        // Check for exited threads
        for (int j = 0; j < prev_count; j++) {
            int found = 0;
            for (int i = 0; i < curr_count; i++) {
                if (prev[j].tid == curr[i].tid) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                printf("[EXIT]  TID %-6d (%s)\n", prev[j].tid, prev[j].name);
            }
        }

        fflush(stdout);
        memcpy(prev, curr, curr_count * sizeof(ThreadInfo));
        prev_count = curr_count;

        usleep(10000); // 10ms (100 checks per second)
    }

    return 0;
}
