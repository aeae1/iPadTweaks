#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define NS_LOG_DIR "Logs"
#define NS_MAKE_LOG_DIR
#include "FileLog.h"

#define CURRENT NS_LOG_DIR "/NoSplit.log"
#define PREVIOUS NS_LOG_DIR "/NoSplit.previous.log"

static void check_file(const char *path, off_t size, int first) {
    struct stat s;
    assert(lstat(path, &s) == 0 && S_ISREG(s.st_mode));
    assert((s.st_mode & 07777) == 0600 && s.st_uid == geteuid() && s.st_nlink == 1);
    assert(s.st_size == size);
    FILE *f = fopen(path, "rb");
    assert(f && fgetc(f) == first && fclose(f) == 0);
}

static void oversized(const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0 && ftruncate(fd, 65537) == 0 && close(fd) == 0);
}

int main(void) {
    char path[] = "/tmp/nosplit-log-XXXXXX";
    char block[1024];
    memset(block, 'A', sizeof block);
    block[1023] = '\n';
    assert(mkdtemp(path) && chdir(path) == 0);
    umask(0); // The writer must set private permissions even without umask.
    assert(ns_append_line("a\n", 2));
    struct stat st;
    assert(!lstat(NS_LOG_DIR, &st) && S_ISDIR(st.st_mode) && (st.st_mode & 0777) == 0700);
    check_file(CURRENT, 2, 'a');
    assert(!unlink(CURRENT) && !rmdir(NS_LOG_DIR));
    assert(!mkdir(NS_LOG_DIR, 0777) && !ns_append_line("a\n", 2));
    assert(!chmod(NS_LOG_DIR, 0700));
    assert(!ns_append_line(NULL, 2) && !ns_append_line("", 0));
    assert(!ns_append_line("\n", 1) && !ns_append_line("ab", 2));
    assert(!ns_append_line("a\nb\n", 4) && !ns_append_line("a\0\n", 3));
    assert(!ns_append_line("a\r\n", 3) && !ns_append_line(block, 1025));
    assert(access(CURRENT, F_OK) < 0 && errno == ENOENT);

    for (int i = 0; i < 64; ++i) assert(ns_append_line(block, 1024));
    check_file(CURRENT, 65536, 'A');
    assert(access(PREVIOUS, F_OK) < 0 && errno == ENOENT);
    assert(!symlink("victim", PREVIOUS) && !ns_append_line("x\n", 2));
    assert(!unlink(PREVIOUS));
    oversized(PREVIOUS);
    assert(!ns_append_line("x\n", 2));
    check_file(PREVIOUS, 65537, 0);
    assert(!unlink(PREVIOUS));
    check_file(CURRENT, 65536, 'A');

    block[0] = 'B';
    for (int i = 0; i < 64; ++i) assert(ns_append_line(block, 1024));
    check_file(CURRENT, 65536, 'B');
    check_file(PREVIOUS, 65536, 'A');
    assert(ns_append_line("c\n", 2) && ns_append_line("d\n", 2));
    check_file(PREVIOUS, 65536, 'B');
    check_file(CURRENT, 4, 'c');
    FILE *f = fopen(CURRENT, "rb");
    char contents[4];
    assert(f && fread(contents, 1, 4, f) == 4 && !memcmp(contents, "c\nd\n", 4) && !fclose(f));

    assert(!chmod(CURRENT, 0644) && !ns_append_line("x\n", 2));
    assert(!chmod(CURRENT, 0600));
    assert(!link(CURRENT, "victim") && !ns_append_line("x\n", 2) && !unlink(CURRENT));
    assert(!symlink("../victim", CURRENT) && !ns_append_line("x\n", 2) && !unlink(CURRENT));
    check_file("victim", 4, 'c');
    assert(!mkfifo(CURRENT, 0600) && !ns_append_line("x\n", 2) && !unlink(CURRENT));
    assert(!mkdir(CURRENT, 0700) && !ns_append_line("x\n", 2) && !rmdir(CURRENT));
    oversized(CURRENT);
    assert(!ns_append_line("x\n", 2));
    check_file(CURRENT, 65537, 0);
    check_file(PREVIOUS, 65536, 'B');
    assert(!unlink(CURRENT) && !unlink(PREVIOUS) && !unlink("victim"));

    assert(!rename(NS_LOG_DIR, "real") && !symlink("real", NS_LOG_DIR));
    assert(!ns_append_line("x\n", 2));
    assert(!unlink(NS_LOG_DIR) && !rmdir("real") && !chdir("/") && !rmdir(path));
    puts("NoSplit file log: validation, rotation, bounds, permissions and unsafe paths passed");
    return 0;
}
