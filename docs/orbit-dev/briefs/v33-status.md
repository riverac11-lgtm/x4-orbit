# Brief v3.3-status (branch orbit-status, worktree ~/wt-status). Flash budget: 25 KB.
Read v33-common.md first. Use BookOrbitLink (do not edit it). Everything here only when
BookOrbitLink::syncAllowed(); otherwise do nothing at all.
1. Finished books -> "Read" in BookOrbit, with an optional rating. On the Book finished screen
   (src/activities/reader/FinishedBookActivity.cpp) add a row "Rate it" -> 1..5 stars (Left/Right pick,
   Confirm saves, Back skips). Queue {book hash (KOReader partial MD5, see lib/KOReaderSync
   KOReaderDocumentId / the cached koreader_docid.txt), status complete, rating or none, modified time}
   in a small bounded SD file; send it in the charge-time run (src/ChargeDelivery.cpp) as
   POST <apiBase>/plugin/book-states (shape: server dto/koreader-plugin.dto.ts BookStatesUploadDto;
   PluginDeviceDto needs deviceId/deviceModel/pluginVersion: use a stable id from the MAC, "Xteink X4",
   "x4-orbit <version>"). Drop entries once accepted; keep on failure.
2. Reading time -> BookOrbit stats: the v3.2 session log (src/ReadingSessionLog.*) has per-session
   seconds/pages. Upload new sessions in the charge run as POST <apiBase>/plugin/page-stats (dto
   PageStatsUploadDto: per book hash, events[page,startTime,durationSeconds,totalPages]). The clock may
   be wrong while asleep (Use Clock off); only send sessions whose time is trustworthy (look at HalClock
   and how the v3.2 clock fix marks approximate time) or send them with the best estimate and say which
   you chose. Mark uploaded sessions so they are never sent twice. Sessions < 10 s are ignored by the
   server anyway.
3. Host tests for the queue files and request JSON. Plain words on screen.
