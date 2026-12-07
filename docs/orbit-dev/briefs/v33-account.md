# Brief v3.3-account (branch orbit-account, worktree ~/wt-account). Flash budget: 25 KB.
Read v33-common.md first. Non-technical people must be able to fix their library login themselves.
1. "BookOrbit account" near the top of Settings (one entry). Screen shows: Library address (the server
   origin), Username, and a status line from a "Test connection" button that fetches the OPDS root with
   Basic auth: "Connected", "Wrong username or password" (401), "No internet", "Can't reach the
   library". Below it a line for syncing: call BookOrbitLink::state() and show "Syncing: on" /
   "Syncing: off (download only)" / nothing if Unchecked. (Do not edit BookOrbitLink.)
2. "Change login": guided, one field per screen with the existing keyboard: Username, then Password,
   then it saves into OpdsServerStore (same server entry, address untouched) and runs Test connection.
   "Change library address" in a less prominent spot (most people never need it).
3. "Set up from your phone": starts the existing web server (File Transfer), shows the reader's
   address in large text ("On your phone, open: http://192.168.1.23"), and the web page gets a simple
   "Library login" form (address, username, password) that writes the same OpdsServerStore entry. The web
   settings page already has an OPDS servers editor (src/network/CrossPointWebServer.cpp, html/): reuse
   it but make a simple, friendly variant for this. Respect the existing rule that passwords are never
   served back to the browser.
4. Works when there is no server yet (first setup) too: then the guided flow asks for the address first,
   prefilled with "https://".
5. Strings plain; host tests for any pure logic (URL normalising etc.). Keep the old detailed OPDS server
   list reachable somewhere for Chris (e.g. under System > Network), but not in people's way.
