#ifndef UTGARD_PACPROTO_H
#define UTGARD_PACPROTO_H

#include <windows.h>

#define PACPROC_PIPE L"\\\\.\\pipe\\utgard-pac-%lu"
#define PACPROC_MAGIC 0x50414332u
/* A new set of scripts for a running helper: pacproc_init with this magic,
   then the scripts exactly as at start. */
#define PACPROC_RELOAD_MAGIC 0x50414352u

typedef struct {
    DWORD magic;
    DWORD script_count;
} pacproc_init;

typedef struct {
    DWORD magic;
    DWORD ok;
    unsigned short pac_port;
    unsigned short dns_port;
    unsigned short proxy_port;
    unsigned short dns_vpn_port;
    unsigned short dns_sys_port;
    unsigned short security_state;
    char password[65];
    wchar_t error[512];
} pacproc_ready;

typedef struct {
    DWORD magic;
    UINT_PTR process_handle;
    UINT_PTR job_handle;
    UINT_PTR status_handle;
} pacproc_command;

#endif
