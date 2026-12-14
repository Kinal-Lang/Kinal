/* Hosted OS leaves shared by the native package and VM host.
   Returned buffers belong to the caller and use kn_native_heap_free. */
#if defined(_WIN32)
KN_DLLIMPORT KN_BOOL KN_STDCALL MoveFileExW(const uint16_t *, const uint16_t *, KN_DWORD);
KN_DLLIMPORT KN_DWORD KN_STDCALL GetEnvironmentVariableW(const uint16_t *, uint16_t *, KN_DWORD);
KN_DLLIMPORT KN_BOOL KN_STDCALL SetEnvironmentVariableW(const uint16_t *, const uint16_t *);
KN_DLLIMPORT void KN_STDCALL SetLastError(KN_DWORD);
KN_DLLIMPORT KN_HANDLE KN_STDCALL LoadLibraryExW(const uint16_t *, KN_HANDLE, KN_DWORD);
#else
#include <signal.h>
#endif

char *kn_native_env_read(const char *key)
{
    if (!key || !*key || strchr(key, '=')) return NULL;
#ifdef _WIN32
    uint16_t *name = rt_utf8_to_wide(key);
    if (!name) return NULL;
    KN_DWORD count = 128;
    char *result = NULL;
    for (;;) {
        uint16_t *value = malloc(count * sizeof(*value));
        if (!value) break;
        SetLastError(0);
        KN_DWORD n = GetEnvironmentVariableW(name, value, count);
        if (n < count) {
            if (n || !GetLastError()) {
                value[n] = 0;
                result = rt_wide_to_utf8(value);
            }
            free(value);
            break;
        }
        free(value);
        count = n;
    }
    free(name);
    return result;
#else
    const char *value = getenv(key);
    return value ? rt_strdup_native(value) : NULL;
#endif
}

int kn_native_env_write(const char *key, const char *value)
{
    if (!key || !*key || strchr(key, '=')) return 0;
#ifdef _WIN32
    uint16_t *name = rt_utf8_to_wide(key), *data = rt_utf8_to_wide(value);
    int ok = name && (!value || data) && SetEnvironmentVariableW(name, data);
    free(name);
    free(data);
    return ok;
#else
    return (value ? setenv(key, value, 1) : unsetenv(key)) == 0;
#endif
}

static int rt_system_random(unsigned char *out, size_t size)
{
#ifdef _WIN32
    typedef int32_t (KN_STDCALL *random_fn)(void *, unsigned char *, uint32_t, uint32_t);
    KN_HANDLE lib = LoadLibraryExW((const uint16_t *)L"bcrypt.dll", NULL, 0x800);
    if (!lib) return 0;
    random_fn fill = (random_fn)GetProcAddress(lib, "BCryptGenRandom");
    int ok = fill && size <= UINT32_MAX && fill(NULL, out, (uint32_t)size, 2) == 0;
    FreeLibrary(lib);
    return ok;
#else
    int fd;
    do { fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC); } while (fd < 0 && errno == EINTR);
    if (fd < 0) return 0;
    while (size) {
        ssize_t n = read(fd, out, size > 65536 ? 65536 : size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { close(fd); return 0; }
        out += n;
        size -= (size_t)n;
    }
    close(fd);
    return 1;
#endif
}

void *kn_native_random_bytes(uint64_t size)
{
    if (size > INT_MAX) return NULL;
    unsigned char *p = malloc(size ? (size_t)size : 1);
    if (p && size && !rt_system_random(p, (size_t)size)) { free(p); return NULL; }
    return p;
}

int kn_native_file_append_bytes(const char *path, const void *data, uint64_t size)
{
    return rt_write_file_bytes(path, data, size, 1);
}

/* Create exclusively in the destination directory. No path opens for the
   destination until replacement, and no truncation of a previous version. */
int kn_native_file_write_atomic(const char *path, const unsigned char *data, uint64_t size)
{
    if (!path || !*path || size > SIZE_MAX || (size && !data)) return 0;
    size_t n = strlen(path);
    if (n > SIZE_MAX - 25) return 0;
    char *tmp = malloc(n + 25);
    if (!tmp) return 0;
    memcpy(tmp, path, n);
    int ok = 0;
#ifdef _WIN32
    unsigned char suffix[12];
    if (!rt_system_random(suffix, sizeof(suffix))) { free(tmp); return 0; }
    for (size_t i = 0; i < sizeof(suffix); ++i) {
        tmp[n + i * 2] = "0123456789abcdef"[suffix[i] >> 4];
        tmp[n + i * 2 + 1] = "0123456789abcdef"[suffix[i] & 15];
    }
    tmp[n + 24] = 0;
    uint16_t *name = rt_utf8_to_wide(tmp), *target = rt_utf8_to_wide(path);
    if (name && target) {
        KN_HANDLE file = CreateFileW(name, KN_GENERIC_WRITE, 0, NULL, 1, KN_FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != KN_INVALID_HANDLE_VALUE) {
            while (size) {
                KN_DWORD written = 0, next = size > 0x7ffff000 ? 0x7ffff000 : (KN_DWORD)size;
                if (!WriteFile(file, data, next, &written, NULL) || !written) break;
                data += written;
                size -= written;
            }
            ok = CloseHandle(file) && !size && MoveFileExW(name, target, 1);
            if (!ok) DeleteFileW(name);
        }
    }
    free(target);
    free(name);
#else
    memcpy(tmp + n, ".tmp.XXXXXX", 12);
    int file = mkstemp(tmp);
    if (file >= 0) {
        while (size) {
            ssize_t w = write(file, data, size > 0x7ffff000 ? 0x7ffff000 : (size_t)size);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) break;
            data += w;
            size -= (size_t)w;
        }
        ok = close(file) == 0 && !size && rename(tmp, path) == 0;
        if (!ok) unlink(tmp);
    }
#endif
    free(tmp);
    return ok;
}

void *kn_native_stream_open(const char *path, int mode)
{
    if (!path || !*path || mode < 0 || mode > 2) return NULL;
#ifdef _WIN32
    uint16_t *name = rt_utf8_to_wide(path);
    FILE *f = NULL;
    if (name) {
        const wchar_t *access = mode == 0 ? L"rbN" : mode == 1 ? L"wbN" : L"abN";
#ifdef _MSC_VER
        _wfopen_s(&f, (wchar_t *)name, access);
#else
        f = _wfopen((wchar_t *)name, access);
#endif
    }
    free(name);
#else
    FILE *f = fopen(path, mode == 0 ? "rb" : mode == 1 ? "wb" : "ab");
    if (f) fcntl(fileno(f), F_SETFD, FD_CLOEXEC);
#endif
    return f;
}

void *kn_native_stream_read(FILE *file, uint64_t count, uint64_t *length)
{
    if (!file || !length || count > INT_MAX) return NULL;
    unsigned char *bytes = malloc(count ? (size_t)count : 1);
    if (!bytes) return NULL;
    *length = fread(bytes, 1, (size_t)count, file);
    if (ferror(file)) { free(bytes); return NULL; }
    return bytes;
}

int kn_native_stream_write(FILE *file, const void *data, uint64_t size)
{
    return file && size <= SIZE_MAX && (!size || (data && fwrite(data, 1, (size_t)size, file) == size));
}

int64_t kn_native_stream_position(FILE *file, int64_t position)
{
    if (!file) return -1;
#ifdef _WIN32
    if (position >= 0 && _fseeki64(file, position, SEEK_SET)) return -1;
    return _ftelli64(file);
#else
    if (position >= 0 && fseeko(file, (off_t)position, SEEK_SET)) return -1;
    return ftello(file);
#endif
}

int kn_native_stream_flush(FILE *file) { return file && !fflush(file); }
int kn_native_stream_close(FILE *file) { return file && !fclose(file); }

/* Child output is spooled to two anonymous, seekable files. This avoids
   pipe backpressure even when the child writes to both channels at once. */
#ifdef _WIN32
KN_DLLIMPORT KN_BOOL KN_STDCALL TerminateProcess(KN_HANDLE, KN_DWORD);
KN_DLLIMPORT KN_DWORD KN_STDCALL GetTempPathW(KN_DWORD, uint16_t *);
KN_DLLIMPORT KN_BOOL KN_STDCALL SetFilePointerEx(KN_HANDLE, int64_t, int64_t *, KN_DWORD);
KN_DLLIMPORT KN_BOOL KN_STDCALL InitializeProcThreadAttributeList(void *, KN_DWORD, KN_DWORD, size_t *);
KN_DLLIMPORT KN_BOOL KN_STDCALL UpdateProcThreadAttribute(void *, KN_DWORD, uintptr_t, void *, size_t, void *, size_t *);
KN_DLLIMPORT void KN_STDCALL DeleteProcThreadAttributeList(void *);

static KN_HANDLE rt_process_capture(KN_SECURITY_ATTRIBUTES *security)
{
    uint16_t path[32768];
    KN_DWORD n = GetTempPathW(32768, path);
    unsigned char rnd[16];
    if (!n || n >= 32768 - 33 || !rt_system_random(rnd, sizeof(rnd))) return KN_INVALID_HANDLE_VALUE;
    for (int i = 0; i < 16; ++i) {
        path[n++] = "0123456789abcdef"[rnd[i] >> 4];
        path[n++] = "0123456789abcdef"[rnd[i] & 15];
    }
    path[n] = 0;
    return CreateFileW(path, KN_GENERIC_READ | KN_GENERIC_WRITE, 0, security, 1,
                       0x04000100 /* DELETE_ON_CLOSE | TEMPORARY */, NULL);
}
#endif

typedef struct {
#ifdef _WIN32
    KN_HANDLE process, output[2];
#else
    pid_t pid;
    FILE *output[2];
#endif
    int finished, code;
} KnChild;

static void rt_child_free(KnChild *p)
{
    for (int i = 0; i < 2; i++) {
#ifdef _WIN32
        if (p->output[i] && p->output[i] != KN_INVALID_HANDLE_VALUE) CloseHandle(p->output[i]);
#else
        if (p->output[i]) fclose(p->output[i]);
#endif
    }
#ifdef _WIN32
    if (p->process) CloseHandle(p->process);
#endif
    free(p);
}

void *kn_native_child_start(const char *exe, const char *const *args, int count,
                            const char *cmdline, const char *cwd)
{
    if (!exe || !*exe || count < 0 || (count && !args)) return NULL;
    KnChild *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
#ifdef _WIN32
    KN_SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, 1};
    KN_HANDLE handles[3];
    handles[0] = CreateFileW((const uint16_t *)L"NUL", KN_GENERIC_READ,
                             KN_FILE_SHARE_READ | KN_FILE_SHARE_WRITE, &sa, KN_OPEN_EXISTING, 0, NULL);
    handles[1] = p->output[0] = rt_process_capture(&sa);
    handles[2] = p->output[1] = rt_process_capture(&sa);
    uint16_t *app = rt_utf8_to_wide(exe), *line = rt_utf8_to_wide(cmdline);
    uint16_t *dir = cwd && *cwd ? rt_utf8_to_wide(cwd) : NULL;
    struct { KN_STARTUPINFOW info; void *attributes; } startup = {0};
    startup.info.cb = sizeof(startup);
    startup.info.dwFlags = KN_STARTF_USESTDHANDLES;
    startup.info.hStdInput = handles[0];
    startup.info.hStdOutput = handles[1];
    startup.info.hStdError = handles[2];
    KN_PROCESS_INFORMATION process = {0};
    size_t size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    startup.attributes = malloc(size);
    if (startup.attributes && InitializeProcThreadAttributeList(startup.attributes, 1, 0, &size)) {
        if (app && line && (!cwd || !*cwd || dir) &&
            handles[0] != KN_INVALID_HANDLE_VALUE && handles[1] != KN_INVALID_HANDLE_VALUE &&
            handles[2] != KN_INVALID_HANDLE_VALUE &&
            UpdateProcThreadAttribute(startup.attributes, 0, 0x20002 /* HANDLE_LIST */,
                                      handles, sizeof(handles), NULL, NULL) &&
            CreateProcessW(app, line, NULL, NULL, 1, 0x08080000 /* NO_WINDOW | EXTENDED_STARTUPINFO */,
                           NULL, dir, &startup.info, &process)) {
            CloseHandle(process.hThread);
            p->process = process.hProcess;
        }
        DeleteProcThreadAttributeList(startup.attributes);
    }
    if (handles[0] != KN_INVALID_HANDLE_VALUE) CloseHandle(handles[0]);
    free(startup.attributes);
    free(app);
    free(line);
    free(dir);
    if (!p->process) { rt_child_free(p); return NULL; }
#else
    (void)cmdline;
    char **argv = calloc((size_t)count + 2, sizeof(char *));
    if (!argv) { free(p); return NULL; }
    argv[0] = (char *)exe;
    for (int i = 0; i < count; ++i) argv[i + 1] = (char *)args[i];
    p->output[0] = tmpfile();
    p->output[1] = tmpfile();
    int status[2];
    if (!p->output[0] || !p->output[1] || pipe(status)) {
        free(argv); rt_child_free(p); return NULL;
    }
    int out = fileno(p->output[0]), err = fileno(p->output[1]);
    if (out < 3 || err < 3 || fcntl(out, F_SETFD, FD_CLOEXEC) < 0 ||
        fcntl(err, F_SETFD, FD_CLOEXEC) < 0 || fcntl(status[1], F_SETFD, FD_CLOEXEC) < 0) {
        close(status[0]); close(status[1]); free(argv); rt_child_free(p); return NULL;
    }
    p->pid = fork();
    if (p->pid == 0) {
        close(status[0]);
        int input = open("/dev/null", O_RDONLY);
        if (input >= 0 && dup2(input, 0) >= 0 && dup2(out, 1) >= 0 && dup2(err, 2) >= 0 &&
            (!cwd || !*cwd || !chdir(cwd))) {
            if (input > 2) close(input);
            execvp(exe, argv);
        }
        while (write(status[1], "!", 1) < 0 && errno == EINTR) {}
        _exit(127);
    }
    close(status[1]);
    free(argv);
    char error;
    ssize_t n;
    do { n = read(status[0], &error, 1); } while (n < 0 && errno == EINTR);
    close(status[0]);
    if (p->pid < 0 || n != 0) {
        if (p->pid > 0) {
            if (n < 0) kill(p->pid, SIGKILL);
            while (waitpid(p->pid, NULL, 0) < 0 && errno == EINTR) {}
        }
        rt_child_free(p);
        return NULL;
    }
#endif
    return p;
}

uint64_t __kn_time_tick(void);
void __kn_time_sleep(int32_t ms);

int kn_native_child_wait(KnChild *p, int timeout)
{
    if (!p || timeout < -1) return -1;
    if (p->finished) return 1;
#ifdef _WIN32
    KN_DWORD result = WaitForSingleObject(p->process, (KN_DWORD)timeout), code;
    if (result == 258) return 0;
    if (result || !GetExitCodeProcess(p->process, &code)) return -1;
    p->code = (int)code;
#else
    uint64_t start = __kn_time_tick();
    int status;
    for (;;) {
        pid_t child = waitpid(p->pid, &status, timeout < 0 ? 0 : WNOHANG);
        if (child == p->pid) break;
        if (child < 0 && errno != EINTR) return -1;
        if (timeout < 0) continue;
        if (__kn_time_tick() - start >= (uint64_t)timeout) return 0;
        __kn_time_sleep(1);
    }
    p->code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
    p->finished = 1;
    return 1;
}

int kn_native_child_terminate(KnChild *p)
{
    int state = kn_native_child_wait(p, 0);
    if (state != 0) return state > 0;
#ifdef _WIN32
    if (!TerminateProcess(p->process, 1)) return kn_native_child_wait(p, 0) == 1;
#else
    if (kill(p->pid, SIGKILL) && errno != ESRCH) return 0;
#endif
    return kn_native_child_wait(p, -1) == 1;
}

int kn_native_child_code(KnChild *p) { return p && p->finished ? p->code : -1; }

char *kn_native_child_output(KnChild *p, int channel)
{
    if (!p || !p->finished || (channel != 0 && channel != 1)) return NULL;
    int64_t size = 0;
#ifdef _WIN32
    KN_HANDLE file = p->output[channel];
    if (!GetFileSizeEx(file, &size) || !SetFilePointerEx(file, 0, NULL, 0)) return NULL;
#else
    FILE *file = p->output[channel];
    if (fseeko(file, 0, SEEK_END) || (size = ftello(file)) < 0 || fseeko(file, 0, SEEK_SET)) return NULL;
#endif
    if (size < 0 || (uint64_t)size >= SIZE_MAX) return NULL;
    char *text = malloc((size_t)size + 1);
    if (!text) return NULL;
    size_t offset = 0;
    while (offset < (size_t)size) {
#ifdef _WIN32
        KN_DWORD count = 0;
        size_t remaining = (size_t)size - offset;
        if (!ReadFile(file, text + offset, remaining > 65536 ? 65536 : (KN_DWORD)remaining,
                      &count, NULL)) count = 0;
#else
        size_t count = fread(text + offset, 1, (size_t)size - offset, file);
#endif
        if (!count) { free(text); return NULL; }
        offset += count;
    }
    text[offset] = 0;
    return text;
}

void kn_native_child_close(KnChild *p)
{
    if (!p) return;
    if (!p->finished) kn_native_child_terminate(p);
    rt_child_free(p);
}
