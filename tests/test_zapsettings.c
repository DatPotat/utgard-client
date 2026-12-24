#include "check.h"
#include "zapsettings.h"
#include <string.h>

int main(void)
{
    static const char service[] =
        "call :youtube_ws_mode ws-disorder \"--action\"\r\n"
        "call :youtube_ws_mode ws-fake \"--second\" \"--extra\"\r\n"
        "set \"YoutubeWSOptions=--test\"\r\n"
        "set \"YoutubeWSProfile=--profile %YoutubeWSActions% --new\"\r\n";
    zap_game game;
    char options[128], profile[128];
    CHECK(zap_game_parse("all\r\n", &game) && game.mode == GAME_ALL && !strcmp(game.tcp, "1024-65535"));
    CHECK(zap_game_parse("mode=tcp\r\ntcp=443, 8080-9000\r\nudp=53\n", &game) &&
          game.mode == GAME_TCP && !strcmp(game.tcp, "443,8080-9000") && !strcmp(game.udp, "53"));
    CHECK(!zap_game_parse("udp=65536", &game));
    CHECK(!zap_game_parse("tcp=90-10", &game));
    CHECK(zap_ws(service, NULL, options, profile, sizeof options) &&
          !strcmp(options, "--test") && !strcmp(profile, "--profile --action --new"));
    CHECK(zap_ws(service, "mode=ws-fake\r\n", options, profile, sizeof options) &&
          !strcmp(options, "--test --extra") && !strcmp(profile, "--profile --second --new"));
    CHECK(zap_ws(service, "mode=disabled", options, profile, sizeof options) && !*profile && !*options);
    CHECK(!zap_ws(service, "mode=other", options, profile, sizeof options));
    CHECK(!zap_ws(service, NULL, options, profile, 3));
    return DONE("zapsettings");
}
