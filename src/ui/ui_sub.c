/*
 * Utgard client - Subscription: fetching it off the UI thread, applying it, refreshing it.
 */

#include "ui.h"

/* State owned by this file (declared in ui.h). */
int g_sub_busy;
int g_sub_failed;
static long long retry;
static char sources[PROFILES_MAX][PROFILE_SRC];
static int pending;

/* Runs off the UI thread and does nothing but fetch: everything that parses
   the answer happens back on the UI thread, in already-tested code. */
static DWORD WINAPI sub_thread(LPVOID param)
{
    sub_job *job = (sub_job *)param;

    int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, job->url, -1, NULL, 0, NULL, NULL);
    if (!bytes || bytes > PROFILE_SRC)
        StringCchCopyW(job->err, 256, L"Некорректный или слишком длинный адрес подписки");
    else job->ok = net_fetch(job->url, &job->body, &job->len, job->err, 256);
    PostMessageW(job->hwnd, WM_APP_SUB_DONE, 0, (LPARAM)job);
    return 0;
}

/* The UI owns the queue. Never replace a live profile behind sing-box. */
static int apply(HWND hwnd, sub_job *job)
{
    static link_profile fetched[PROFILES_MAX + 1];
    static profile_store next;
    char url[PROFILE_SRC], err[256] = { 0 };
    int skipped = 0, ok = 0, merged;
    int n = link_parse_subscription(job->body, job->len, fetched, PROFILES_MAX + 1,
                                    &skipped, err, sizeof err);
    if (n <= 0) {
        to_wide(err, job->err, 256);
    } else if (!WideCharToMultiByte(CP_UTF8, 0, job->url, -1, url, sizeof url, NULL, NULL)) {
        StringCchCopyW(job->err, 256, L"Слишком длинный адрес подписки");
    } else if (!(merged = profiles_merge(&g_prof, url, fetched, n, g_vpn_on, &next))) {
        StringCchPrintfW(job->err, 256, L"Подписка не помещается. Лимит — %d серверов. Список не изменён.", PROFILES_MAX);
    } else if (merged < 0) {
        StringCchCopyW(job->err, 256, L"Работающий сервер изменился. Обновите подписку после отключения VPN.");
    } else if (!profiles_save(&next)) {
        StringCchCopyW(job->err, 256, L"Не удалось сохранить подписку. Список не изменён.");
    } else {
        g_prof = next;
        profiles_reload();
        ok = 1;
        if (skipped && !job->silent) {
            wchar_t msg[128];
            StringCchPrintfW(msg, 128, L"Пропущено неподдерживаемых или неверных записей: %d", skipped);
            problem(hwnd, msg);
        }
    }
    SecureZeroMemory(url, sizeof url);
    SecureZeroMemory(fetched, sizeof fetched);
    SecureZeroMemory(&next, sizeof next);
    return ok;
}

static int fetch(HWND hwnd, const wchar_t *url, int silent)
{
    sub_job *job = (sub_job *)calloc(1, sizeof *job);
    HANDLE thread;
    if (!job) return 0;
    job->hwnd = hwnd;
    job->silent = silent;
    StringCchCopyW(job->url, 2048, url);
    thread = CreateThread(NULL, 0, sub_thread, job, 0, NULL);
    if (!thread) {
        SecureZeroMemory(job, sizeof *job);
        free(job);
        return 0;
    }
    CloseHandle(thread);
    g_sub_busy = 1;
    layout(hwnd);
    return 1;
}

static void refresh_next(HWND hwnd)
{
    while (pending) {
        wchar_t url[2048];
        int ok;
        to_wide(sources[--pending], url, 2048);
        SecureZeroMemory(sources[pending], PROFILE_SRC);
        ok = fetch(hwnd, url, 1);
        SecureZeroMemory(url, sizeof url);
        if (ok) return;
        g_sub_failed = 1;
    }
    if (!g_sub_failed) {
        settings_load(&g_set);
        g_set.sub_last = _time64(NULL);
        if (!settings_save(&g_set)) g_sub_failed = 1;
    }
    retry = g_sub_failed ? _time64(NULL) + 900 : 0;
    g_sub_busy = 0;
}

void sub_done(HWND hwnd, sub_job *job)
{
    int ok = job->ok && apply(hwnd, job);
    if (job->silent) {
        if (!ok) g_sub_failed = 1;
        refresh_next(hwnd);
    } else {
        if (!ok) problem(hwnd, job->err);
        g_sub_busy = 0;
        if (ok && g_prof.count && !g_set.sub_last) {
            settings_load(&g_set);
            if (!g_set.sub_last) {
                g_set.sub_last = _time64(NULL);
                if (!settings_save(&g_set)) g_sub_failed = 1;
            }
        }
    }
    if (job->body) SecureZeroMemory(job->body, job->len);
    free(job->body);
    SecureZeroMemory(job, sizeof *job);
    free(job);
    if (!g_sub_busy) {
        ping_start(hwnd);
        exc_check_start(hwnd);
        layout(hwnd);
    }
}

void act_subscription(HWND hwnd)
{
    wchar_t url[2048];
    if (g_sub_busy || g_busy || g_installing) return;
    if (ask_string(hwnd, L"Подписка",
                   L"Введите адрес. Повторный ввод обновит только эту подписку.",
                   NULL, url, 2048) && !g_sub_busy && !g_busy && !fetch(hwnd, url, 0))
        problem(hwnd, L"Не удалось запустить загрузку");
    SecureZeroMemory(url, sizeof url);
}

void sub_auto_check(HWND hwnd)
{
    int i, k;
    long long now = _time64(NULL);
    if (g_sub_busy || g_busy || g_modal || g_installing || now < retry) return;
    settings_load(&g_set);
    if (g_set.sub_last && now < g_set.sub_last + (long long)settings_sub_hours[g_set.sub_interval] * 3600) return;
    for (i = 0; i < g_prof.count; i++) {
        const char *url = g_prof.items[i].source;
        if (!url[0]) continue;
        for (k = 0; k < pending; k++)
            if (!strcmp(url, sources[k])) break;
        if (k == pending) {
            StringCchCopyA(sources[pending], PROFILE_SRC, url);
            pending++;
        }
    }
    if (!pending) return;
    g_sub_failed = 0;
    refresh_next(hwnd);
}
