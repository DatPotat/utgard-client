#!/bin/sh
# Native Windows loopback tests. Build the matching release first.
set -eu
cd "$(dirname "$0")/.."
: "${ARCH:=x64}"
: "${CC:=gcc}"
ver=$(tr -d '\r' < src/version.h | sed -n 's/^#define UTGARD_VERSION "\([^"]*\)"$/\1/p')
helper="release/utgard-client-$ver-windows-$ARCH/bin/utgard-pac-helper.exe"
out="tests/out/windows-$ARCH"
mkdir -p "$out/bin"
cp "$helper" "$out/bin/"
hash=$(sha256sum "$helper" | cut -c1-64)
flags="-std=c11 -O1 -Wall -Wextra -Werror -Isrc -Isrc/core -Isrc/win -Ivendor/parson -Ivendor/puff"
bridge="src/win/pac.c src/win/pacbridge.c src/win/pacdns.c src/win/pacstatus.c src/core/pacguard.c src/core/pacloop.c src/core/paclogic.c src/core/pacrecord.c src/core/pacudp.c src/win/net.c -lwinhttp -lws2_32 -lbcrypt -liphlpapi -lshlwapi"
build_test() {
    name=$1
    shift
    "$CC" $flags -o "$out/$name.exe" "tests/win/$name.c" "$@"
}
build_test pac_win src/win/pac.c src/core/pacloop.c -lwinhttp -lws2_32 -lbcrypt
build_test pacproc_win "-DUTGARD_PAC_HELPER_SHA=\"$hash\"" src/win/pacproc.c src/win/pacstatus.c src/core/pacrecord.c -lbcrypt -ladvapi32 -lws2_32
build_test pac_bridge_win $bridge
build_test pac_dns_route_win $bridge
build_test pac_t0_dns_win -lws2_32
if [ "${1:-}" = build ]; then exit 0; fi
: "${SINGBOX:?set SINGBOX to the absolute path of sing-box 1.14.1}"
cd "$out"
./pac_win.exe
./pacproc_win.exe
./pac_bridge_win.exe "$SINGBOX"
./pac_dns_route_win.exe "$SINGBOX"
./pac_t0_dns_win.exe "$SINGBOX"
