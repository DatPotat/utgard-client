/* Read-only check of an unpacked Flowseal release. No process or service changes. */
#include "zapret.h"
#include <stdio.h>

int wmain(int argc, wchar_t **argv)
{
    static wchar_t names[ZAPRET_MAX_STRATEGIES][ZAPRET_NAME_MAX], args[16384];
    zapret_info info;
    int i, n, v2;
    if (argc != 2 || !zapret_scan(argv[1], &info)) return 2;
    n = zapret_list(info.path, names, ZAPRET_MAX_STRATEGIES);
    if (!n || n > ZAPRET_MAX_STRATEGIES) return 3;
    v2 = info.version[0] == L'2';
    for (i = 0; i < n; i++) {
        if (!zapret_strategy_args(info.path, names[i], args, 16384) || wcsstr(args, L"%") ||
            (v2 && (wcsncmp(args, L"--chdir ", 8) || !wcsstr(args, L"..\\lua\\")))) {
            wprintf(L"Failed: %ls\n", names[i]);
            return 1;
        }
    }
    wprintf(L"zapret %ls: %d strategies ok\n", info.version, n);
    return 0;
}
