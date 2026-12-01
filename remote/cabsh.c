/* cabsh.c - a small remote command tool for the jubeat cab's Windows XP.
 *
 * Why it exists: the cab has no keyboard, and a write filter erases its logs at
 * power off. With this tool, one trusted PC on the home network can run a
 * command on the cab and read the text that the command prints.
 *
 * How it works:
 *   - It waits for a connection on TCP port PORT.
 *   - It accepts a connection only from the address ALLOWED. To let a different
 *     PC connect, change ALLOWED and build again.
 *   - The PC sends 1 line. The tool then does one of 2 things:
 *       "PUT <path> <size>"  : stores the next <size> bytes as the file <path>
 *       any other text       : runs "cmd.exe /c <text>" and sends back its output
 *   - It closes the connection. A command that runs longer than 2 minutes is stopped.
 *
 * Security: there is no password. Each PC that can use the address ALLOWED can
 * run commands on the cab. C:\WINDOWS\cabstart.bat starts the tool only if the
 * file D:\cabfix\remote-on.txt is there. To switch the tool off, delete that
 * file. To remove the tool, also delete C:\WINDOWS\cabsh.exe on the drive.
 *
 * The program uses no C runtime library. Build: see build.bat.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>

#define PORT 8023
#define ALLOWED "10.0.0.92"
#define TIME_LIMIT_MS 120000

static void zero(void *p, int n) { /* Fill n bytes with 0 (no C runtime here). */
    volatile char *c = (volatile char *)p;
    while (n--) *c++ = 0;
}

static void send_text(SOCKET s, const char *text) {
    send(s, text, lstrlenA(text), 0);
}

/* Read 1 line (without its line end) from the connection. Return its length. */
static int read_line(SOCKET s, char *line, int max) {
    int n = 0;
    char c;
    while (n < max - 1 && recv(s, &c, 1, 0) == 1) {
        if (c == '\n') break;
        if (c != '\r') line[n++] = c;
    }
    line[n] = 0;
    return n;
}

/* "PUT <path> <size>": store the next <size> bytes from the connection in a file. */
static void put_file(SOCKET s, char *args) {
    static char buf[8192];
    char *size_text = args + lstrlenA(args);
    DWORD size = 0, left, done;
    HANDLE file;
    int got;
    while (size_text > args && size_text[-1] != ' ') size_text--;   /* the last word */
    if (size_text == args) { send_text(s, "PUT needs a path and a size\r\n"); return; }
    size_text[-1] = 0;                                              /* cut the path here */
    while (*size_text >= '0' && *size_text <= '9') size = size * 10 + (DWORD)(*size_text++ - '0');
    file = CreateFileA(args, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) { send_text(s, "cannot create the file\r\n"); return; }
    for (left = size; left > 0; left -= (DWORD)got) {
        got = recv(s, buf, left < sizeof(buf) ? (int)left : (int)sizeof(buf), 0);
        if (got <= 0) break;
        WriteFile(file, buf, (DWORD)got, &done, NULL);
    }
    CloseHandle(file);
    send_text(s, left == 0 ? "file stored\r\n" : "connection ended before the file was complete\r\n");
}

/* Run "cmd.exe /c <command>" and send what it prints to the connection. */
static void run_command(SOCKET s, const char *command) {
    static char cmdline[2200], buf[4096];
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE rd, wr, nul;
    DWORD got, ready, start = GetTickCount();

    zero(&sa, sizeof(sa)); sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { send_text(s, "cannot make a pipe\r\n"); return; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);

    zero(&si, sizeof(si)); si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = nul; si.hStdOutput = wr; si.hStdError = wr;
    lstrcpyA(cmdline, "cmd.exe /c ");
    lstrcatA(cmdline, command);
    if (!CreateProcessA(NULL, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        send_text(s, "cannot start cmd.exe\r\n");
        CloseHandle(rd); CloseHandle(wr); CloseHandle(nul);
        return;
    }
    CloseHandle(wr); CloseHandle(nul);

    /* Pass the output on until the command ends or the time limit comes. */
    for (;;) {
        if (!PeekNamedPipe(rd, NULL, 0, NULL, &ready, NULL)) break;      /* the command closed its output */
        if (ready) {
            if (!ReadFile(rd, buf, sizeof(buf), &got, NULL) || got == 0) break;
            send(s, buf, (int)got, 0);
        } else if (GetTickCount() - start > TIME_LIMIT_MS) {
            TerminateProcess(pi.hProcess, 1);
            send_text(s, "\r\n[stopped: time limit of 2 minutes]\r\n");
            break;
        } else {
            Sleep(50);
        }
    }
    CloseHandle(rd); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}

void entry(void) {
    static char line[2048];
    WSADATA wsa;
    SOCKET listener, s;
    struct sockaddr_in addr, peer;
    int peer_size;

    WSAStartup(MAKEWORD(2, 2), &wsa);
    listener = socket(AF_INET, SOCK_STREAM, 0);
    SetHandleInformation((HANDLE)listener, HANDLE_FLAG_INHERIT, 0);
    zero(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) || listen(listener, 2)) ExitProcess(1);

    for (;;) {
        peer_size = sizeof(peer);
        s = accept(listener, (struct sockaddr *)&peer, &peer_size);
        if (s == INVALID_SOCKET) { Sleep(1000); continue; }
        SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
        if (peer.sin_addr.s_addr == inet_addr(ALLOWED) && read_line(s, line, sizeof(line)) > 0) {
            if (line[0] == 'P' && line[1] == 'U' && line[2] == 'T' && line[3] == ' ') put_file(s, line + 4);
            else run_command(s, line);
        }
        shutdown(s, SD_SEND);
        closesocket(s);
    }
}
