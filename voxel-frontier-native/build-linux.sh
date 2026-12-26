#!/bin/sh
# Native production Linux entry now uses Rust and the shared C++20/C core.
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
exec sh "$here/build-linux-rust.sh" "$@"
