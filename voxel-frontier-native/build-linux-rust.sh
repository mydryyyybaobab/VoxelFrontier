#!/bin/sh
# Build the one-process Rust frontend against the shared C++/C engine archive.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
core=${VF_CORE_ROOT:-$here}
core=$(CDPATH= cd -- "$core" && pwd)
archive=${VF_CORE_ARCHIVE:-$core/build/core-linux/libvoxel_core.a}
if [ -z "${VF_CORE_ARCHIVE:-}" ]; then
    sh "$core/build-core-linux.sh"
fi
[ -f "$archive" ] || { printf 'Missing core archive: %s\n' "$archive" >&2; exit 1; }
out=${VF_RUST_OUT:-$here/build}
mkdir -p "$out"
"${RUSTC:-rustc}" --edition=2021 --crate-name voxel_frontier_linux -C opt-level=3 -C panic=abort \
    --remap-path-prefix "$here=source" -C relocation-model=pic -C link-arg=-Wl,-z,relro,-z,now \
    "$here/platform/linux/main.rs" -L "native=$(dirname -- "$archive")" \
    -l static=voxel_core -l 'dylib:+verbatim=libSDL2-2.0.so.0' -l dylib=curl -l dylib=stdc++ -l dylib=m -l dylib=pthread \
    -o "$out/VoxelFrontier-Native"
