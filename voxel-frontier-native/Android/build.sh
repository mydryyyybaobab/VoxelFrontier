#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
root=$(dirname "$here")
: "${ANDROID_NDK_HOME:?}" "${ANDROID_BUILD_TOOLS:?}" "${ANDROID_JAR:?}" "${ECJ_JAR:?}" "${SDL_TARBALL:?}" "${VF_KEYSTORE:?}" "${VF_STORE_PASSWORD:?}"
out="$root/build/android"
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT HUP INT TERM
mkdir "$stage/jni" "$stage/classes" "$stage/dex" "$stage/assets"
mkdir "$stage/jni/qa" "$stage/jni/core" "$stage/assets/licenses"
# Pinned official SDL 2.30.12 archive; refuse unknown input before extraction.
printf '%s  %s\n' ac356ea55e8b9dd0b2d1fa27da40ef7e238267ccf9324704850d5d47375b48ea "$SDL_TARBALL" | sha256sum -c -
tar -xzf "$SDL_TARBALL" -C "$stage/jni"
mv "$stage/jni/SDL2-2.30.12" "$stage/jni/SDL"
cp "$here/ndk/"*.mk "$here/ndk/android-entry.cpp" "$stage/jni/"
cp "$root/core/vf-core.cpp" "$root/core/vf-entry.cpp" "$stage/jni/core/"
# Runtime inputs only. Deliberately exclude build/, release/, keys, profiles,
# test fixtures and user worlds from the staging directory.
for input in client.c solo.c net.c solo.h net.h vf_bridge.h vf-core-api.h \
 catalog-browser.inc move-predict.inc field-board.inc field-solo.inc village-quest.inc room-profile.inc native-settings.inc settings-panel.inc \
 iso-browser.inc eye-browser.inc survival.inc drops.inc compass.inc water.inc homestead.inc \
 landscape.inc building.inc depths-terrain.inc depths.inc new-depths-runtime.inc new-import.inc \
 new-landmarks.inc new-loot.inc new-loot-rng-table.inc harvest-browser.inc console-native.inc combat-native.inc combat-render.inc font.h hud-font-data.h hud-font.inc \
 browser-icons.h browser-audio.inc browser-title.h browser-tiles.h sky-browser.inc \
 view-browser.inc scene-native.inc actors-browser.inc render-workers.inc cinema-bloom.inc; do
 cp "$root/$input" "$stage/jni/"
done
for input in browser-harvest-port.h browser-physics.h browser-ray-port.h cave-weave-browser.h \
 legacy-caves-browser.h legacy-depths-browser.h legacy-depths-geometry.h legacy-save-bridge-browser.h \
 legacy-save-browser.h legacy-save-game.h legacy-save-import-portable.h legacy-survey-browser.h \
 legacy-survey-geometry.h structure-camps-browser.h structure-crossroads-browser.h \
 structure-crossroads-ramps.h structure-crossroads-sites-tables.h structure-crossroads-sites.h \
 structure-legacy-browser.h structure-legacy-plans.h structure-legacy-tables.h structure-villages-browser.h \
 terrain-base-browser.h world-compose-browser.h world-compose-cache.h; do
 cp "$root/qa/$input" "$stage/jni/qa/"
done
cp "$root/FONT-LICENSE.txt" "$root/GO-MATH-RAND-LICENSE.txt" "$stage/assets/licenses/"
cp "$stage/jni/SDL/LICENSE.txt" "$stage/assets/licenses/SDL2-LICENSE.txt"
"$ANDROID_NDK_HOME/ndk-build" -C "$stage" -j "${JOBS:-4}" NDK_MODULE_PATH="$stage/jni"
find "$stage/jni/SDL/android-project/app/src/main/java" -name '*.java' > "$stage/java.txt"
find "$here/java" -name '*.java' >> "$stage/java.txt"
java -jar "$ECJ_JAR" -source 8 -target 8 -encoding UTF-8 -proc:none -nowarn \
  -bootclasspath "$ANDROID_JAR:$ANDROID_BUILD_TOOLS/core-lambda-stubs.jar" -d "$stage/classes" @"$stage/java.txt"
(cd "$stage/classes" && zip -qr "$stage/classes.jar" .)
"$ANDROID_BUILD_TOOLS/d8" --release --min-api 26 --lib "$ANDROID_JAR" --output "$stage/dex" "$stage/classes.jar"
"$ANDROID_BUILD_TOOLS/aapt" package -f -M "$here/AndroidManifest.xml" -I "$ANDROID_JAR" -A "$stage/assets" -F "$stage/unsigned.apk"
cp "$stage/dex/classes.dex" "$stage/classes.dex"
mkdir "$stage/lib"
cp -R "$stage/libs/arm64-v8a" "$stage/lib/"
(cd "$stage" && zip -q unsigned.apk classes.dex lib/arm64-v8a/libSDL2.so lib/arm64-v8a/libmain.so)
"$ANDROID_BUILD_TOOLS/zipalign" -P 16 -f 4 "$stage/unsigned.apk" "$stage/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" sign --ks "$VF_KEYSTORE" --ks-pass env:VF_STORE_PASSWORD \
  --out "$stage/signed.apk" "$stage/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" verify --verbose "$stage/signed.apk"
mv "$stage/signed.apk" "$out/VoxelFrontier-Native-ARM64.apk"
