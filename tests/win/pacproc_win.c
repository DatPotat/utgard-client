#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "pacproc.h"
#include "pacproto.h"
#include "pacstore.h"

int main(void)
{
    pac_process process;
    genconf_input input;
    wchar_t error[512] = { 0 };
    STARTUPINFOW startup;
    PROCESS_INFORMATION child;
    HANDLE helper = NULL;
    wchar_t command[MAX_PATH + 32], system_dir[MAX_PATH];
    pac_store store;
    ZeroMemory(&store, sizeof store);
    store.count = 1;
    store.items[0].enabled = 1;
    wcscpy(store.items[0].source, L"rules\\qa.pac");
    store.items[0].text = "function FindProxyForURL(url, host) { return 'DIRECT'; }";
    ZeroMemory(&input, sizeof input);
    if (!pacproc_prepare(&process, &input, &store, error, 512)) {
        fwprintf(stderr, L"PAC helper: %ls\n", error);
        return 1;
    }
    printf("PAC helper: bridge=%d dns=%d selector=%d restricted process=ready\n",
           input.pac_port, input.pac_dns_port, input.vpn_proxy_port);
    if (!input.pac_port || !input.pac_dns_port || !input.pac_dns_vpn_port ||
        !input.pac_dns_sys_port || !input.vpn_proxy_port ||
        !input.proxy_password || !input.client_exe) {
        pacproc_cancel(&process);
        return 2;
    }
    if (!DuplicateHandle(GetCurrentProcess(), process.process, GetCurrentProcess(),
                         &helper, PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, 0)) {
        pacproc_cancel(&process);
        return 3;
    }
    /* A stand-in for sing-box: any long-lived process, found through the
       system directory rather than a fixed path. */
    if (!GetSystemDirectoryW(system_dir, MAX_PATH) ||
        swprintf(command, MAX_PATH + 32, L"\"%ls\\ping.exe\" -n 30 127.0.0.1", system_dir) < 0) {
        CloseHandle(helper); pacproc_cancel(&process); return 4;
    }
    ZeroMemory(&startup, sizeof startup); startup.cb = sizeof startup;
    ZeroMemory(&child, sizeof child);
    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, NULL, &startup, &child)) {
        CloseHandle(helper); pacproc_cancel(&process); return 4;
    }
    CloseHandle(child.hThread);
    if (!pacproc_attach(&process, child.hProcess, error, 512)) {
        fwprintf(stderr, L"PAC attach: %ls\n", error);
        TerminateProcess(child.hProcess, 1); CloseHandle(child.hProcess);
        CloseHandle(helper); pacproc_cancel(&process); return 5;
    }
    if (!pacproc_reload(&store)) {
        TerminateProcess(helper, 9);
        CloseHandle(helper);
        CloseHandle(child.hProcess);
        return 7;
    }
    {
        SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
        PSID admins = NULL;
        BOOL elevated = FALSE;
        int resumed = 0;
        if (!AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                      0, 0, 0, 0, 0, 0, &admins)) return 8;
        CheckTokenMembership(NULL, admins, &elevated);
        FreeSid(admins);
        wchar_t pipe[96];
        swprintf(pipe, 96, PACPROC_PIPE, GetProcessId(helper));
        pacproc_vpn_off();
        for (int i = 0; i < 10 && !resumed; i++) {
            Sleep(100);
            resumed = pacproc_reload(&store);
        }
        printf("PAC resume: elevated=%d resumed=%d\n", (int)elevated, resumed);
        if (resumed != !!elevated || (!elevated && !WaitNamedPipeW(pipe, 500))) {
            TerminateProcess(helper, 9);
            CloseHandle(helper);
            CloseHandle(child.hProcess);
            return 9;
        }
    }
    TerminateProcess(helper, 9);
    WaitForSingleObject(helper, 3000);
    if (WaitForSingleObject(child.hProcess, 3000) != WAIT_OBJECT_0) {
        fputs("PAC helper job: child survived helper crash\n", stderr);
        TerminateProcess(child.hProcess, 1);
        CloseHandle(child.hProcess); CloseHandle(helper); return 6;
    }
    puts("PAC helper job: helper crash stopped attached process");
    CloseHandle(child.hProcess);
    CloseHandle(helper);
    pacproc_vpn_off();
    return 0;
}
