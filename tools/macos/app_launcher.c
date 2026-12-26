/* Native entry point for Finder and RecompLauncher. Explicit arguments
 * and launcher data take precedence over a personal build's original ROM.
 * With no existing ROM, let the game handle its own cache and file picker.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>


static void make_dirs(const char *path) {
    char buffer[PATH_MAX];
    snprintf(buffer, sizeof(buffer), "%s", path);
    for (char *p = buffer + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            mkdir(buffer, 0700);
            *p = '/';
        }
    }
    mkdir(buffer, 0700);
}

int main(int argc, char **argv) {
    const char *home = getenv("HOME");
    if (home == NULL || home[0] == '\0') {
        return 1;
    }

    char data[PATH_MAX], logs[PATH_MAX], rom[PATH_MAX], log_file[PATH_MAX];
    snprintf(data, sizeof(data), "%s/Library/Application Support/Blocksphere", home);
    snprintf(logs, sizeof(logs), "%s/Library/Logs/Blocksphere", home);
    snprintf(rom, sizeof(rom), "%s/tetrisphere-us.z64", data);
    snprintf(log_file, sizeof(log_file), "%s/blocksphere.log", logs);
    make_dirs(data);
    make_dirs(logs);

    const char *launcher = getenv("RECOMPLAUNCHER");
    const char *launcher_data = getenv("RECOMPLAUNCHER_DATA");
    const int managed = (launcher && *launcher) || (launcher_data && *launcher_data);
    if (!managed && setenv("TETRISPHERE_DATA_DIR", data, 0) != 0) return 1;

    char self[PATH_MAX];
    uint32_t size = sizeof(self);
    if (_NSGetExecutablePath(self, &size) != 0) {
        return 1;
    }
    char resolved[PATH_MAX];
    if (realpath(self, resolved) == NULL) {
        return 1;
    }
    char *slash = strrchr(resolved, '/');
    if (slash == NULL) {
        return 1;
    }
    *slash = '\0';
    char game[PATH_MAX];
    snprintf(game, sizeof(game), "%s/tetrisphere-m1", resolved);

    int log_fd = (managed || argc > 1) ? -1 : open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (log_fd >= 0) {
        dup2(log_fd, STDOUT_FILENO);
        dup2(log_fd, STDERR_FILENO);
        close(log_fd);
    }

    struct stat info;
    if (!managed && argc == 1 && stat(rom, &info) == 0 && S_ISREG(info.st_mode)) {
        char *const personal[] = {game, rom, NULL};
        execv(game, personal);
    } else {
        argv[0] = game;
        execv(game, argv);
    }
    fprintf(stderr, "Could not start %s: %s\n", game, strerror(errno));
    return 1;
}
