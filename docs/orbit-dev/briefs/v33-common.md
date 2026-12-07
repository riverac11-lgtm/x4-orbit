# v3.3-beta common notes (read before your own brief)
Plan: docs/orbit-dev/HANDOFF.md section "NEXT TO-DO: v3.3-beta". The user (Chris) runs a BookOrbit
server (self-hosted, https, Cloudflare tunnel). Readers download books over OPDS from
<origin>/api/v1/opds with HTTP Basic using a per-reader OPDS login. BookOrbit's server source is cloned
read-only at /home/claude/bookorbit/bookorbit (server/src/modules/koreader, .../opds, db/schema): read it
for exact request/response shapes instead of guessing.
Shared contract (already on orbit-next): src/util/BookOrbitLink.{h,cpp}. account()/apiBase()/authKey()
work; state()/refresh() are stubs that only the orbit-sync branch implements. Other branches: call them,
never edit those two files.
Words on screen: never "OPDS", "KOReader", "kosync", "API". Say "library", "BookOrbit account",
"login", "syncing". The readers are used by non-technical people.
Flash: everything together must stay <= 96.5% (see AGENT_SETUP). No device: be conservative.
