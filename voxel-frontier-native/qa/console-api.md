# Offline command API

vf_command(line,msg) expects "/..." and an optional VF_TEXT-byte result
buffer. 1 means the command succeeded; 0 means it was rejected. The
caller must have opened a local solo world. The interface never dispatches
network requests, reads files, or enables remote administrative commands.

Run the console API fixture with the real solo implementation, a fresh
disposable save path, C11, and undefined-behavior checks:
    cc -O1 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all qa/console-api-test.c -lm -o /tmp/vf-console-test
    /tmp/vf-console-test /tmp/vf-console-test-world

The parser rejects non-finite inputs, invalid decimal tokens, overlong
commands, control bytes, out-of-map positions, unknown IDs, colliding
writes, whole-stack overflow, missing space and invalid mob kinds.
Occupied/native protected cells use the ordinary world write guards. The
sandbox cannot replace a nonempty chest or a furnace, and doors still
must be placed as paired items. Console spawn shares the native game’s
bounded 24-slot surface actor pool; Go permits 36 total server mobs.
