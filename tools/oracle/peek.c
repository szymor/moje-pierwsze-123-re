// Print memory of the original MP123.EXE while it runs under Wine (see docs/re/oracle.md).
// Usage: peek.exe ADDRESS:COUNT... (hexadecimal address, decimal number of 32-bit words).
// ADDRESS=VALUE (hexadecimal) writes one word instead.
// An address may start with '*' (follow the pointer) and have an offset: *474bc0+688:1
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

int main(int argc, char **argv) {
    HWND window = FindWindowA("Klasa 123", NULL);
    DWORD id = 0;
    if (window)
        GetWindowThreadProcessId(window, &id);
    HANDLE process = id ? OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, id) : NULL;
    if (!process) {
        fprintf(stderr, "the game is not running\n");
        return 1;
    }
    for (int i = 1; i < argc; i++) {
        char *p = argv[i];
        int depth = 0;
        while (*p == '*') {
            depth++;
            p++;
        }
        // "**A+B+C": each '*' dereferences once, and each '+' is added after the next one.
        unsigned long address = strtoul(p, &p, 16);
        for (int d = 0; d < depth; d++) {
            DWORD value = 0;
            if (!ReadProcessMemory(process, (void *)(ULONG_PTR)address, &value, 4, NULL)) {
                fprintf(stderr, "cannot read %lx\n", address);
                return 1;
            }
            address = value;
            if (*p == '+')
                address += strtoul(p + 1, &p, 16);
        }
        if (*p == '=') {
            DWORD value = strtoul(p + 1, &p, 16);
            if (!WriteProcessMemory(process, (void *)(ULONG_PTR)address, &value, 4, NULL)) {
                fprintf(stderr, "cannot write %lx\n", address);
                return 1;
            }
            continue;
        }
        long count = *p == ':' ? strtol(p + 1, NULL, 10) : 1;
        printf("%s", argv[i]);
        for (long n = 0; n < count; n++) {
            DWORD value = 0;
            if (!ReadProcessMemory(process, (void *)(ULONG_PTR)(address + 4 * n), &value, 4, NULL)) {
                printf(" ?");
                break;
            }
            printf(" %ld", (long)(LONG)value);
        }
        printf("\n");
    }
    return 0;
}
