# Isolated mixed co-op and real relay restart gates

No production host, URL, invite, save, or token is used in these tests. All
Go server listeners and the artificial latency proxy are bound to 127.0.0.1.
The proxy forwards only to its own ephemeral Go host and never prints tokens.

Run (Python Playwright, SDL2, libcurl, C compiler, verified Go, and Chromium):

    CHROMIUM=/path/to/chrome-headless-shell GO=/path/to/go sh native-c/qa/mixed-coop-fixtures.sh

This launches Chromium WebGL2 with the browser app from the pinned worktree.
The test exposes a read-only snapshot of the existing browser state/chunks
through a Playwright response hook. It uses normal browser form and keyboard
input; native uses the shipped C transport and fields. A separate temporary
local admin token creates only a high-altitude synthetic test lane and targets.

The measured run at 1,442 ms median artificial fixture tick RTT (23 accepted
samples; 720 ms each direction plus overhead) joined two equal-world,
distinct profiles. Native moved 2.10 blocks seen by the browser, and the
browser's real key hold moved 6.62 blocks seen in the C snapshot. Native-held
attack removed sand and both clients saw that exact edit. A second log
stayed intact after release; server snapshots showed attack clear and no
mining progress. One fixture 401 triggered native same-token reconnect;
chunks reloaded without undoing the mined block or reviving held attack.
This is not measured Render, LTE, every-latency or physical Android behavior.

Separately, after building the pinned Go binary with Go:

    python3 native-c/qa/mixed-coop-relay-restart.py /path/to/Go-game

This starts an actual temporary stateless relay and actual Go peer host,
joins a generated test guest, and uses a local-only DirectPlay fixture to
edit a block and give three torches. It stops the relay process without
stopping or re-launching the elected host, edits a second block while the
relay is OFF, starts a fresh relay process on the same loopback address with
the same synthetic room and waits for worker re-enrollment. The observed
test returned online in 1.57 s; guest resume returned the exact original
token and both world edits/inventory remained visible. Graceful host stop
then left exactly one save with that original profile and both edits on
disk. This is separate from injected-401 guest recovery and does not access
or change any user's actual saves.

## Recovered-source repeat

The fresh C transport compiled under strict C11 and passed the actual WebGL2
replay with a 1,442 ms median fixture tick RTT (23 samples). In that run,
native advanced 2.10 blocks seen by WebGL; browser movement measured 2.96
blocks in the C snapshot. Mined sand synced both sides, releasing attack
protected the following log, and same-token 401 recovery kept that state.

The separate real relay restart plus optional C driver verified actual Go
compass discoveries at a village and camp, selected the older village
by exact kind/XYZ ID, kept the other guest journal separate, and preserved
both discoveries in the synthetic host save. The same host re-enrolled in
1.54 s after relay-process replacement and retained the two edited blocks
(including one edit while offline) and original guest inventory. This
was localhost only and did not exercise high-latency Android or live Render.

Re-run the current fixture when Go source is recovered under a new path by
setting VF_GO_REFERENCE to that source tree and (optionally) VF_GO_BINARY
to the verified pinned local Go executable. Set CHROMIUM to the verified
local Chromium binary. To include the real journal path with the relay,
pass the compiled mixed-coop-driver executable as the second argument to
mixed-coop-relay-restart.py; it uses an in-memory synthetic guest token,
never a user key/profile or actual save.

With VF_MIXED_EXTENDED=1 the fixture additionally waits for a stationary
browser setup position after clearing stale browser controls. It then
compares both door halves (Native placement, browser toggle via its real
action path), two visible roster members, two accepted PvP opt-ins and Native
opt-out, and scoped older-mark selection. This extended run passed at
1,442 ms median over 55 successful fixture tick replies: Native displacement
2.10 blocks, browser displacement 3.82 blocks, correct door pairs, protected
adjacent log after mining release/same-profile resume. PvP checks flags,
not a player-vs-player fight.
