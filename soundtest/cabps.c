/* cabps.c - list the programs that run on the jubeat cab's Windows XP, and stop one by name.
 *
 *   cabps.exe                 list all running programs (number and name)
 *   cabps.exe stop NAME.EXE   stop each running program with that file name
 *
 * The cab's Windows has no tool for this. The program uses no C runtime library.
 * Build: see build.bat.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>

void entry(void) {
    static char line[400];
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE), snap, proc;
    PROCESSENTRY32 pe;
    DWORD done;
    const char *cmd = GetCommandLineA(), *name = NULL, *c;
    BOOL ok;

    /* Find the text after " stop " on the command line. */
    for (c = cmd; *c; c++)
        if (c[0] == ' ' && c[1] == 's' && c[2] == 't' && c[3] == 'o' && c[4] == 'p' && c[5] == ' ') name = c + 6;

    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    pe.dwSize = sizeof(pe);
    for (ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe)) {
        if (!name) {
            wsprintfA(line, "%6lu  %s\r\n", pe.th32ProcessID, pe.szExeFile);
            WriteFile(out, line, lstrlenA(line), &done, NULL);
        } else if (lstrcmpiA(pe.szExeFile, name) == 0) {
            proc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
            wsprintfA(line, "stop %lu %s: %s\r\n", pe.th32ProcessID, pe.szExeFile,
                      proc && TerminateProcess(proc, 1) ? "stopped" : "FAILED");
            WriteFile(out, line, lstrlenA(line), &done, NULL);
            if (proc) CloseHandle(proc);
        }
    }
    ExitProcess(0);
}
