# Brief v3.3-catalog (branch orbit-catalog, worktree ~/wt-catalog). Flash budget: 20 KB.
Read v33-common.md first. Use BookOrbitLink (do not edit it).
Faster "Update catalog" for readers with syncAllowed(): the saved catalog is built by walking the OPDS
feed (src/network/OrbitCatalogSync.*, src/util/OrbitCatalog*). BookOrbit's e-reader API has
GET <apiBase>/plugin/catalog/manifest?size=200&cursor=... (server koreader-catalog.service.ts
getBulkManifest: items {id,title,authors,seriesName,seriesIndex,files[{id,format,...}]}, hasNext,
nextCursor, manifestVersion). Implement a manifest-based full/incremental sync that produces exactly the
same saved-catalog records the OPDS path produces (downloads must keep working: map a file to the
download URL the existing code uses, or to <apiBase>/plugin/catalog/files/:fileId/download with the
x-auth headers, and make the downloader send those headers). Store manifestVersion; when it is unchanged,
"Update catalog" is one small request ("Already up to date"). Fall back to the OPDS walk on any error or
when !syncAllowed(). Stream-parse JSON (existing JsonParser lib); bound memory. Host tests with a sample
manifest page.
If the record mapping or download headers turn out risky, ship only the manifestVersion "anything new?"
check in front of the existing OPDS update and say so.
