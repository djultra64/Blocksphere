/*
 * Main executable of the personal Blocksphere.app built by make_app_bundle.sh.
 *
 * It is a small native program rather than a shell script, because macOS on
 * Apple Silicon can ask to install Rosetta for apps whose main executable is
 * a script. make_app_bundle.sh compiles it for the same architecture as the
 * game executable.
 *
 * It creates the data and log folders, shows an alert if the ROM is missing,
 * points the game at the data folder, sends its output to the log file and
 * then replaces itself with the game.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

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

static void show_missing_rom_alert(void) {
    char *const argv[] = {
        "/usr/bin/osascript", "-e",
        "display alert \"Blocksphere\" message \"The ROM was not found. Place your "
        "Tetrisphere (USA) ROM at ~/Library/Application Support/Blocksphere/"
        "tetrisphere-us.z64 and open the app again.\" as critical",
        NULL};
    pid_t pid;
    if (posix_spawn(&pid, argv[0], NULL, NULL, argv, environ) == 0) {
        int status;
        waitpid(pid, &status, 0);
    }
}

int main(void) {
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

    struct stat info;
    if (stat(rom, &info) != 0 || !S_ISREG(info.st_mode)) {
        show_missing_rom_alert();
        return 1;
    }
    if (setenv("TETRISPHERE_DATA_DIR", data, 1) != 0) return 1;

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

    int log_fd = open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (log_fd >= 0) {
        dup2(log_fd, STDOUT_FILENO);
        dup2(log_fd, STDERR_FILENO);
        close(log_fd);
    }

    char *const argv[] = {game, rom, NULL};
    execv(game, argv);
    fprintf(stderr, "Could not start %s: %s\n", game, strerror(errno));
    return 1;
}
