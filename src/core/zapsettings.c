#include "zapsettings.h"
#include <stdio.h>
#include <string.h>

static int port(const char **s)
{
    int n = 0;
    if (**s == '0') return 0;
    while (**s >= '0' && **s <= '9') {
        n = n * 10 + *(*s)++ - '0';
        if (n > 65535) return 0;
    }
    return n;
}

static int range(const char *s)
{
    for (;;) {
        int first = port(&s);
        if (!first) return 0;
        if (*s == '-') {
            s++;
            if (port(&s) < first) return 0;
        }
        if (!*s) return 1;
        if (*s++ != ',') return 0;
    }
}

int zap_game_parse(const char *text, zap_game *game)
{
    memset(game, 0, sizeof *game);
    memcpy(game->tcp, "1024-65535", 11);
    memcpy(game->udp, "1024-65535", 11);
    while (*text) {
        char line[520];
        size_t n = 0;
        const char *p = line;
        while (*text && *text != '\n') {
            char c = *text++;
            if (c == ' ' || c == '\r' || c == '\t') continue;
            if (n + 1 >= sizeof line) return 0;
            line[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
        }
        if (*text) text++;
        line[n] = 0;
        if (!n) continue;
        if (!strncmp(p, "tcp=", 4) || !strncmp(p, "udp=", 4)) {
            if (n - 4 >= sizeof game->tcp || !range(p + 4)) return 0;
            memcpy(*p == 't' ? game->tcp : game->udp, p + 4, n - 3);
            continue;
        }
        if (!strncmp(p, "mode=", 5)) p += 5;
        if (!strcmp(p, "all")) game->mode = GAME_ALL;
        else if (!strcmp(p, "tcp")) game->mode = GAME_TCP;
        else if (!strcmp(p, "udp")) game->mode = GAME_UDP;
        else if (!strcmp(p, "disabled")) game->mode = GAME_OFF;
        else return 0;
    }
    return 1;
}

static int field(const char *p, char *out, size_t cap)
{
    size_t n = strcspn(p, "\r\n");
    if (!n || p[n - 1] != '"' || n > cap) return 0;
    memcpy(out, p, n - 1);
    out[n - 1] = 0;
    return 1;
}

int zap_ws(const char *service, const char *setting, char *options, char *profile, size_t cap)
{
    static const char opt[] = "set \"YoutubeWSOptions=--";
    static const char prof[] = "set \"YoutubeWSProfile=--";
    static const char key[] = "%YoutubeWSActions%";
    char mode[32], prefix[80], actions[512], extra[128] = "", pattern[1024];
    const char *p, *q, *r;
    char *slot;
    int n;
    if (!cap) return 0;
    options[0] = profile[0] = 0;
    if (!setting) setting = "mode=ws-disorder";
    if (strncmp(setting, "mode=", 5)) return 0;
    setting += 5;
    n = (int)strcspn(setting, "\r\n");
    if (!n || (size_t)n >= sizeof mode) return 0;
    memcpy(mode, setting, n);
    mode[n] = 0;
    if (!strcmp(mode, "disabled")) return 1;
    if (strcmp(mode, "ws-disorder") && strcmp(mode, "ws-disorder2") && strcmp(mode, "ws-fake")) return 0;
    snprintf(prefix, sizeof prefix, "call :youtube_ws_mode %s \"", mode);
    p = strstr(service, prefix);
    q = strstr(service, opt);
    r = strstr(service, prof);
    if (!p || !q || !r || !field(q + sizeof opt - 3, options, cap) ||
        !field(r + sizeof prof - 3, pattern, sizeof pattern)) return 0;
    p += strlen(prefix);
    n = (int)strcspn(p, "\"\r\n");
    if (!n || (size_t)n >= sizeof actions || p[n] != '"') return 0;
    memcpy(actions, p, n);
    actions[n] = 0;
    p += n + 1;
    if (!strncmp(p, " \"", 2)) {
        size_t used = strlen(options);
        if (!field(p + 2, extra, sizeof extra)) return 0;
        n = snprintf(options + used, cap - used, " %s", extra);
        if (n < 0 || (size_t)n >= cap - used) return 0;
    }
    slot = strstr(pattern, key);
    if (!slot) return 0;
    *slot = 0;
    n = snprintf(profile, cap, "%s%s%s", pattern, actions, slot + sizeof key - 1);
    return n > 0 && (size_t)n < cap && !strchr(options, '%') && !strchr(profile, '%');
}
