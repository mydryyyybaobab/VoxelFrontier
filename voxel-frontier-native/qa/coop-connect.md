# Native guest connection and retry

The guest form accepts the active room's grouped/un-grouped 24-character
guest code or a full link on the one configured HTTPS Render origin, with
the invite in #coop=. The Paste button reads the clipboard only on request
and validates before replacing the masked invite field. Unknown origins,
look-alike hostnames, cleartext URLs, malformed fragments and host-key-sized
inputs are rejected. Invite text is only in memory. The existing profile
store still holds name/profile token; it does not store the invite.

Check Connection (F5) uses the unauthenticated relay status API, not a login.
It shows host election, ready, offline, no reply, or status unavailable.
Join does a fresh check then authenticates; no successful reply substitutes
a different saved profile. A retry uses the same invitation and same token
unless the user explicitly selects a new guest profile; that toggle does not
erase the old disk profile on a failed attempt. Escape or Cancel requests
that workers stop and does not admit a late response into gameplay. In-game
recovery asks for the original profile, rejects a changed token, and clears
stale motion/terrain on success.

Native is a guest, not the Go host manager. Creating invitations, QR,
hosting/starting a relay, and generated host keys remain Go host controls.
Native production UI does not accept arbitrary origins, local LAN addresses,
or insecure loopback. Network test API may select only an explicit numeric
127.0.0.1 port; no scanning or TLS override.

Repeat with the already built trusted Go reference executable:
    python3 native-c/qa/coop-connect-fixture.py vf-qa-tools/voxel-frontier-reference

The disposable localhost test starts Go relay and Go host, checks waiting,
online and offline, refuses a bad code, stops/restarts the host against the
same synthetic save, checks the old profile and refuses an unknown token.
It does not contact Render or launch an SDL surface/Android keyboard. GUI
buttons and mobile paste behavior still need platform end-to-end verification.
