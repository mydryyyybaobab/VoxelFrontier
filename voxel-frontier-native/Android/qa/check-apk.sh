#!/bin/sh
# Structural release verification. This is not a real-device runtime test.
set -eu
: "${ANDROID_BUILD_TOOLS:?API 35 build tools directory}"
apk=${1:?APK filename}
case "$apk" in /*) ;; *) apk="$PWD/$apk";; esac
bt=$ANDROID_BUILD_TOOLS
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT HUP INT TERM
"$bt/apksigner" verify --verbose "$apk" > "$stage/signature"
grep -qx 'Verified using v2 scheme (APK Signature Scheme v2): true' "$stage/signature"
grep -qx 'Verified using v3 scheme (APK Signature Scheme v3): true' "$stage/signature"
grep -qx 'Number of signers: 1' "$stage/signature"
"$bt/zipalign" -c -P 16 4 "$apk"
"$bt/aapt" dump badging "$apk" > "$stage/badging"
grep -q "name='game.voxelfrontier.nativeplay.v132' versionCode='16' versionName='1.3.2'" "$stage/badging"
grep -qx "sdkVersion:'26'" "$stage/badging"
grep -qx "targetSdkVersion:'35'" "$stage/badging"
"$bt/aapt" dump permissions "$apk" > "$stage/permissions"
[ "$(grep -c '^uses-permission:' "$stage/permissions")" -eq 1 ]
grep -qx "uses-permission: name='android.permission.INTERNET'" "$stage/permissions"
"$bt/aapt" dump xmltree "$apk" AndroidManifest.xml > "$stage/manifest"
grep -E 'android:allowBackup.*0x0$' "$stage/manifest" > /dev/null
grep -E 'android:usesCleartextTraffic.*0x0$' "$stage/manifest" > /dev/null
unzip -t "$apk" | tail -1
unzip -q "$apk" -d "$stage/apk"
[ -f "$stage/apk/classes.dex" ]
[ "$(find "$stage/apk/lib" -type f | wc -l)" -eq 2 ]
for lib in libSDL2.so libmain.so; do
 f="$stage/apk/lib/arm64-v8a/$lib"
 readelf -h "$f" | grep -Eq 'Machine:.*AArch64'
 readelf -lW "$f" > "$stage/elf"
 awk '$1 == "LOAD" {n++; if($NF != "0x4000") bad=1} END{exit (!n || bad)}' "$stage/elf"
 grep -q '^  GNU_RELRO' "$stage/elf"
 awk '$1 == "GNU_STACK" {n++; if($(NF-1) != "RW") bad=1} END{exit (!n || bad)}' "$stage/elf"
 printf '%s: AArch64, all LOAD 16 KiB, GNU_RELRO and NX stack\n' "$lib"
done
main="$stage/apk/lib/arm64-v8a/libmain.so"
readelf --dyn-syms -W "$main" > "$stage/symbols"
for symbol in SDL_main vf_app_run vf_core_abi_version vf_core_render_rows vf_core_scan_cache vf_core_cinema_bloom Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeCoreAbiVersion Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeNavigateBack; do
 awk -v sym="$symbol" '$NF == sym && $7 != "UND" && $5 == "GLOBAL" {found=1} END{exit !found}' "$stage/symbols"
 printf 'Defined export: %s\n' "$symbol"
done
readelf -dW "$main" > "$stage/dynamic"
grep -Fq 'libSDL2.so' "$stage/dynamic"
! grep -Fq 'libc++_shared.so' "$stage/dynamic"
"$bt/dexdump" -d "$stage/apk/classes.dex" > "$stage/dex"
for method in nativeCoreAbiVersion nativeNavigateBack frontierRequest; do
 grep -F "name          : '$method'" "$stage/dex" > /dev/null
 printf 'DEX method: %s\n' "$method"
done
# Never package actual user worlds, keys, room data, source, or build caches.
python3 - "$stage/apk" <<'PY'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
for f in p.rglob('*'):
 if f.is_file():
  rel=f.relative_to(p).as_posix()
  assert (rel in {'AndroidManifest.xml','classes.dex','lib/arm64-v8a/libSDL2.so','lib/arm64-v8a/libmain.so'} or rel.startswith('assets/licenses/') or rel.startswith('META-INF/')),rel
PY
cat "$stage/signature"
head -5 "$stage/badging"
sha256sum "$apk"
echo 'APK structural verification passed (not an Android runtime test).'
