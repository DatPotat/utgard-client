#ifndef UTGARD_ZAPSETTINGS_H
#define UTGARD_ZAPSETTINGS_H

#include <stddef.h>

typedef enum { GAME_OFF = 0, GAME_ALL, GAME_TCP, GAME_UDP } zapret_game_mode;
typedef struct {
    zapret_game_mode mode;
    char tcp[512], udp[512];
} zap_game;

int zap_game_parse(const char *text, zap_game *game);
/* Read the release's own YouTube WS templates, never execute a batch file. */
int zap_ws(const char *service, const char *setting, char *options, char *profile, size_t cap);

#endif
