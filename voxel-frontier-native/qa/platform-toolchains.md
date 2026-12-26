# Recover platform QA tools after a scratch reset

Use a writable **Linux x86-64** worktree. Do not install system packages, build
as root, or put tools/caches, browser profiles, credentials, saves or signing
files in release archives. The locations below are relative to the directory
containing `native-c/`. Build final games only from a frozen source copy.

## Windows x64: Zig 0.15.2 + SDL 2.30.12

```sh
T="$PWD/vf-qa-tools/platforms/windows"
mkdir -p "$T"
(
 set -eu
 cd "$T"
 curl -fLsS --retry 2 https://ziglang.org/download/index.json -o zig-index.json
 curl -fLsS --retry 2 https://ziglang.org/download/0.15.2/zig-x86_64-linux-0.15.2.tar.xz -o zig-0.15.2.tar.xz
 printf '%s  %s\n' 02aa270f183da276e5b5920b1dac44a63f1a49e55050ebde3aecc9eb82f93239 zig-0.15.2.tar.xz | sha256sum -c -
 tar -xf zig-0.15.2.tar.xz
 ./zig-x86_64-linux-0.15.2/zig version

 curl -fLsS --retry 2 https://libsdl.org/release/SDL2-devel-2.30.12-mingw.tar.gz -o SDL2-devel-2.30.12-mingw.tar.gz
 curl -fLsS --retry 2 https://github.com/libsdl-org/SDL/releases/download/release-2.30.12/SDL2-devel-2.30.12-mingw.tar.gz -o SDL2-devel-2.30.12-github.tar.gz
 cmp SDL2-devel-2.30.12-mingw.tar.gz SDL2-devel-2.30.12-github.tar.gz
 printf '%s  %s\n' dddafbf0705a8cbe1f97c69680886ce147ed4d38f1d04e03523681298e081b0f SDL2-devel-2.30.12-mingw.tar.gz | sha256sum -c -
 tar -xf SDL2-devel-2.30.12-mingw.tar.gz
)
export ZIG="$T/zig-x86_64-linux-0.15.2/zig"
export SDL_MINGW_ROOT="$T/SDL2-2.30.12/x86_64-w64-mingw32"
export ZIG_GLOBAL_CACHE_DIR="$T/zig-global-cache" ZIG_LOCAL_CACHE_DIR="$T/zig-local-cache"
```

The Zig SHA-256 is published in the official [Zig release catalog](https://ziglang.org/download/index.json)
under `0.15.2.x86_64-linux.shasum`; Linux x64 archive size is 53,733,924 bytes.
The SDL value is our pinned SHA-256 of 13,662,243 identical bytes downloaded
from both official channels (the older GitHub release metadata has no digest).

After a freeze run `sh native-c/build-windows.sh`. Expect a PE32+ x86-64
GUI executable with `DYNAMIC_BASE` and `NX_COMPAT`, and no external
`SDL2.dll` dependency. Check with `file` and `objdump -p`.
Cross-link success does not establish Windows gameplay or performance.

## Android ARM64: NDK r27d + SDK/Build Tools 35 + ECJ 3.38.0

Official [Android SDK catalog](https://dl.google.com/android/repository/repository2-1.xml)
advertised the following Linux archives. The SHA-1 here is the exact publisher
checksum used to verify these downloads from Google's HTTPS repository.

| Archive | Size (bytes) | Google SHA-1 |
| --- | ---: | --- |
| `android-ndk-r27d-linux.zip` | 663956036 | `22105e410cf29afcf163760cc95522b9fb981121` |
| `build-tools_r35_linux.zip` | 61958799 | `2cfaa0bbb2336e9ec18ed3ecea84fa2e2af607bc` |
| `platform-35_r02.zip` | 64273788 | `0bb560a90a7a2cbd0dd8348224d518b638fe7949` |

```sh
A="$PWD/vf-qa-tools/platforms/android"
mkdir -p "$A"
(
 set -eu
 cd "$A"
 U=https://dl.google.com/android/repository
 curl -fLsS --retry 2 "$U/repository2-1.xml" -o repo.xml
 for n in android-ndk-r27d-linux.zip build-tools_r35_linux.zip platform-35_r02.zip; do
   curl -fLsS --retry 2 "$U/$n" -o "$n" || exit
 done
 printf '%s\n' \
 '22105e410cf29afcf163760cc95522b9fb981121  android-ndk-r27d-linux.zip' \
 '2cfaa0bbb2336e9ec18ed3ecea84fa2e2af607bc  build-tools_r35_linux.zip' \
 '0bb560a90a7a2cbd0dd8348224d518b638fe7949  platform-35_r02.zip' | sha1sum -c - || exit
 curl -fLsS --retry 2 https://repo.maven.apache.org/maven2/org/eclipse/jdt/ecj/3.38.0/ecj-3.38.0.jar -o ecj-3.38.0.jar
 printf '%s\n' '97c566b120009c203a2fc8b291f4a9adbc171cf1ccb70f06f6b4e1828c00ce8e  ecj-3.38.0.jar' | sha256sum -c - || exit
 unzip -q android-ndk-r27d-linux.zip -d ndk
 unzip -q build-tools_r35_linux.zip -d tools
 unzip -q platform-35_r02.zip -d platform
)
export ANDROID_NDK_HOME="$A/ndk/android-ndk-r27d"
export ANDROID_BUILD_TOOLS="$A/tools/android-15"
export ANDROID_JAR="$A/platform/android-35/android.jar"
export ECJ_JAR="$A/ecj-3.38.0.jar"
export SDL_TARBALL="$PWD/native-c/vendor/sdl.tar.gz"
printf '%s  %s\n' ac356ea55e8b9dd0b2d1fa27da40ef7e238267ccf9324704850d5d47375b48ea "$SDL_TARBALL" | sha256sum -c -
```

The bundled SDL source tarball matches the official
[SDL 2.30.12 source archive](https://libsdl.org/release/SDL2-2.30.12.tar.gz)
byte-for-byte. The Android build script also checks that source SHA-256 before
extracting. NDK `source.properties` should show `27.3.13750724 (r27d)`;
SDK Build Tools are `35.0.0`; `java -jar "$ECJ_JAR" -version` shows `3.38.0`.
Use the system Java 21/keytool (no Gradle or Android Studio required).

### QA signing only

Use a disposable worktree copy. Once frozen, use a new **test-only** key in a
private temporary directory; the following does not read production credentials.
No actual game APK is built merely by preparing the tools.

```sh
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
export VF_KEYSTORE="$work/android-qa.p12"
VF_STORE_PASSWORD=$(python3 -c 'import secrets; print(secrets.token_hex(24))')
export VF_STORE_PASSWORD
keytool -genkeypair -storetype PKCS12 -keystore "$VF_KEYSTORE" \
  -storepass:env VF_STORE_PASSWORD -keypass:env VF_STORE_PASSWORD \
  -keyalg RSA -keysize 2048 -validity 7 -alias isolated-qa \
  -dname 'CN=VoxelFrontier Android QA'
sh "$QA_SOURCE/Android/build.sh"
apk="$QA_SOURCE/build/android/VoxelFrontier-Native-ARM64.apk"
"$ANDROID_BUILD_TOOLS/apksigner" verify --verbose "$apk"
"$ANDROID_BUILD_TOOLS/zipalign" -c -P 16 -v 4 "$apk"
"$ANDROID_BUILD_TOOLS/aapt" dump badging "$apk"
"$ANDROID_BUILD_TOOLS/aapt" dump permissions "$apk"
unzip -l "$apk"
```

Inspect manifest/launcher (ARM64, minimum API 26, target 35, only Internet
permission, backup disabled); ELF `libmain.so` and `libSDL2.so` should have
16 KiB LOAD alignment, non-executable stack and RELRO/NOW. The licensed
font, Go standard-library-derived data and SDL should appear as three license
assets, with no source saves or credentials. Static checks do not certify
Android device execution or storage behavior.

**The app package remains `game.voxelfrontier.nativeplay`.** A differently
signed QA APK cannot update a prior installation signed by the original
production certificate. If the real release signing identity is unavailable
after a scratch reset, that is an upgrade blocker, not permission to generate
a production replacement. Never deliver QA-signed output as an upgrade,
use an actual user's signing key for QA, uninstall their installed app, or
risk its local world data to install a test APK.
