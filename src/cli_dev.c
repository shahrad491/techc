#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include "cli.h"
#include "devserver.h"
#include "parser.h"
#include "codegen.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <dirent.h>
#include <string.h>
#include <time.h>

static volatile int keep_running = 1;

static void sigint_handler(int sig) {
    (void)sig;
    keep_running = 0;
}

static time_t get_file_mtime(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) {
        return st.st_mtime;
    }
    return 0;
}

static int should_skip_watch_path(const char *name) {
    return strcmp(name, ".git") == 0 ||
           strcmp(name, "build") == 0 ||
           strcmp(name, "node_modules") == 0;
}

static time_t get_tree_mtime(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }

    time_t newest = st.st_mtime;

    if (!S_ISDIR(st.st_mode)) {
        return newest;
    }

    DIR *dir = opendir(path);
    if (!dir) {
        return newest;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        if (should_skip_watch_path(entry->d_name)) {
            continue;
        }

        char child_path[1024];
        snprintf(child_path, sizeof(child_path), "%s/%s", path, entry->d_name);
        time_t child_mtime = get_tree_mtime(child_path);
        if (child_mtime > newest) {
            newest = child_mtime;
        }
    }

    closedir(dir);
    return newest;
}

static void write_reload_version(void) {
    static int build_id = 0;
    FILE *f = fopen("build/.techc-version", "w");
    if (!f) {
        return;
    }
    fprintf(f, "%ld-%d\n", (long)time(NULL), ++build_id);
    fclose(f);
}

static int rebuild_project() {
    char *source = read_file("main.techc");
    if (source) {
        SFCComponent *app = parse_sfc(source, ".");
        if (generate_final_output(app, "build/index.html") != 0) {
            free(source);
            return -1;
        }
        free(source);
        
        if (copy_directory_contents("public", "build", "index.html") != 0) {
            printf("Warning: Some public assets could not be copied.\n");
        }
        write_reload_version();
        return 0;
    }
    return -1;
}

void cmd_dev_new(int port) {
    printf("🚀 Starting TechC dev server...\n");
    printf("📡 Server will run at http://localhost:%d\n", port);
    printf("👀 Watching for changes... (Ctrl+C to stop)\n\n");
    
    signal(SIGINT, sigint_handler);
    
    // Ensure build directory exists
    if (access("build", F_OK) != 0) {
        if (mkdir("build", 0755) != 0) {
            perror("Error creating build directory");
            exit(1);
        }
    }
    
    set_dev_mode(1);
    
    // Initial build
    printf("🔨 Initial build...\n");
    if (rebuild_project() != 0) {
        printf("❌ Initial build failed.\n");
    } else {
        printf("✅ Build complete!\n\n");
    }
    
    // Fork: child watches files, parent serves HTTP
    pid_t watcher_pid = fork();
    
    if (watcher_pid == 0) {
        // Child process: file watcher
        time_t last_mtime = get_tree_mtime(".");
        
        while (keep_running) {
            sleep(1); // Check every second
            
            time_t current_mtime = get_tree_mtime(".");
            if (current_mtime > last_mtime) {
                printf("\n🔄 Changes detected, rebuilding...\n");
                if (rebuild_project() != 0) {
                    printf("❌ Rebuild failed.\n");
                } else {
                    printf("✅ Rebuild complete!\n");
                }
                last_mtime = current_mtime;
            }
        }
        
        exit(0);
    }
    
    // Parent process: HTTP server
    printf("🌐 Open http://localhost:%d in your browser\n\n", port);
    start_dev_server(port);
    
    // Cleanup
    kill(watcher_pid, SIGTERM);
    waitpid(watcher_pid, NULL, 0);
    
    set_dev_mode(0);
    printf("\n✅ Dev server stopped.\n");
}
