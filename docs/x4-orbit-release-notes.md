# x4-orbit v3.3.1

Custom firmware for the **Xteink X4 and X3**, built for reading EPUBs and pulling books from a home OPDS library
(BookOrbit). Based on [Witch(hunt) Reader](https://github.com/jpirnay/witchhunt-reader) 2.41-dev. Personal,
unofficial build: not supported by the Witch(hunt) or CrossPoint projects. Use at your own risk.

The file is called `x4-orbit-v3.3.1.bin`, and the version shows as **3.3.1** on the boot screen and in Settings.

---

**Coming from v3.2 or earlier:** install this one by hand (File Transfer from your phone, then Settings >
System > SD Card Firmware Update; see "Updating your reader"). From v3.3 on, updates are **Settings > System >
System Update > Check for updates**, and nothing installs unless you press Install.

## New in v3.3.1

**Downloads from the saved book list work after an account move.** BookOrbit stamps each download link
with the account that fetched the book list, and the stamp also expires. A reader whose login was moved to
its own BookOrbit user (or with an old saved list) got "Authentication failed" on Get now / waiting books.
The reader now leaves that stamp off when it downloads, so the saved list keeps working. Readers on 3.3:
Settings > System > System Update > Check for updates.

## What's new since v3.2 (built and tested as 3.3-beta.1 to beta.6)

### Faster typing and a tidier update screen (beta.6)

- **Faster typing.** While a keyboard is on screen (search, Wi-Fi password, login), the screen uses a
  quicker update, about 80 ms less per key. Some faint ghosting while typing is expected. When the keyboard
  closes, the next screen gets one clean refresh (about 1.7 s) and everything else uses the normal update.
- **Update screen** shows the percentage once, with "2.1 of 6.2 MB" under it.

### Search starts fresh (beta.5)

**Search in a book starts fresh every time.** The search button goes straight to an empty keyboard; the
results of the last search and the list of recent searches no longer come up first. (Next/Previous match in
the reader menu still steps through your latest results.)

### Updates download reliably (beta.3)

**Check for updates downloads reliably.** GitHub's reply to a download carries one very long header line
(over 4 KB) that used to stop the download at 0%; the reader now skips long header lines it doesn't use. If an update ever fails, the reader writes what happened to
**update-log.txt** in the hidden .crosspoint folder on the SD card, and the failure screen says so.

### Quiet syncing when a book closes (beta.2)

**Closing a book is quiet now.** When Back (or Go Home) sends your place to BookOrbit, the reader shows one
screen, **"Syncing, please wait..."**, and then Home. No Wi-Fi page, no switching screens. If no saved Wi-Fi
can be joined it says **"Couldn't connect to Wi-Fi. Your place will be sent next time you charge."** (or
"Couldn't reach your library." when Wi-Fi works but the library doesn't) for a few seconds, then Home.
Pressing a button while it joins Wi-Fi cancels it.

### BookOrbit integration (beta.1)

### 1. Check for updates, only when you ask
**Settings > System > System Update > Check for updates.** The reader looks at this project's releases on
GitHub and says either "You're up to date" or "Version X is available" with a few lines about it, then asks
**Download and install?** Nothing downloads or installs until you press **Install**. The file is checked
against GitHub's checksum; a damaged download changes nothing. A reader running a **beta** version also
looks at the beta release; a normal reader never sees beta builds.

### 2. BookOrbit account screen
**Settings, first row: BookOrbit account.** Shows the library address, the username and whether the reader
can reach the library.
- **Test connection**: "Connected", "Wrong username or password", "No internet" or "Can't reach the library".
- **Change login**: username, then password, one screen each. Back at any point changes nothing.
- **Set up from your phone**: the reader shows a web address (and a QR code); open it on a phone on the
  same Wi-Fi and fill in address, username and password there.
- **Change library address**: at the bottom, for when the library moves.
- The detailed server list is still under Settings > System > OPDS Servers.

### 3. Syncing with BookOrbit (only for a reader with its own BookOrbit user)
Syncing switches itself on only when the reader's login also works as that BookOrbit user's e-reader
("KOReader") login. Otherwise the reader stays **download only**, exactly as before, and writes nothing to
BookOrbit. The account screen shows "Syncing: On" or "Off (download only)" after the first check.
When syncing is on:
- **Your place goes up to BookOrbit** when you close a book with Back (quietly; skipped away from Wi-Fi), and
  during each charge for your 3 most recent books.
- **Getting your place from another device:** in the book, Confirm > Sync tab > "Pull progress from other
  devices" (or hold Confirm while reading). This is not automatic, because each pull means a Wi-Fi connection
  and a restart on the X4.
- **Finished books are marked Read** in BookOrbit at the next charge. The Book finished screen has a new
  first row, **Rate it**, for 1-5 stars (Left/Right, Confirm saves, Back skips).
- **Reading time** goes to BookOrbit's stats at the next charge. Times are estimated when the clock was off
  while asleep; minutes are right, the exact time of day may not be.

### 4. Faster "Update catalog" for syncing readers
When nothing was added to BookOrbit, "Update catalog" now asks one small question and says **Already up to
date** instead of walking the whole book list.

### 5. Hyphenation languages
To make room, hyphenation now covers English, French, Spanish, Italian and Portuguese. Books in German,
Russian, Ukrainian, Swedish or Polish read normally but wrap whole words at line ends.

---

## From v3.2

#### 1. Reading Stats, reworked: no more calendar
The X4's clock stops while it sleeps (with **Use Clock** off), so anything based on days was often wrong. The
new screen doesn't use the date at all. Open it from the stats tile on Home (Confirm). Top to bottom:
- **Your book:** a ring with how far you are (e.g. 41%), **"About 3 h 7 min left"** and **"~6 sessions at your
  pace"**, worked out from how fast you've read this book and your usual session length. It appears once you've
  read the book for 10 minutes and 2%; until then it says "Keep reading to see time left". Under it, **"Last
  session: 42 min, 42 pages"**.
- **Recent sessions:** bars for your last 14 sittings (newest on the right) with your average and longest.
  Sittings under a minute don't count. After updating this starts empty and fills as you read.
- **Milestones:** hours read, pages turned and books finished, each with a bar to the next mark
  (e.g. "Next: 50 hours · 12 h 40 min to go"). Marks: 10, 25, 50, 100, 250, 500... hours; 1,000, 2,500, 5,000,
  10,000... pages; 5, 10, 15, 25, 50, 100... books.
- **Top books:** your most-read books. The same book saved twice (e.g. two copies) is now one line with the
  times added together.
- **Confirm** still opens All books. Left/Right do nothing now.

**Home stats tile:** a small ring for your current book and the milestone you're closest to ("Next milestone ·
50 hours · 13 h to go").

**Removed:** the month calendar, the daily streak, "today", the **Daily Reading Goal** setting, and Orbit-B's
"Read N min today" line.

#### 2. The clock fixes itself whenever the reader is online
With Use Clock off, the date falls behind while the reader sleeps. Now, every time it connects to Wi-Fi (a
charging run, Online Library, Get now, File Transfer, Sync Time...), it fetches the correct time if its clock
might be off. If that lookup fails, it takes the time from your BookOrbit server's reply instead. No extra
battery use: it only happens when Wi-Fi is already on. "Last updated" and file dates are right after each
charge.

---

## From v3.1

#### 1. Page through long lists with Left/Right (Online Library)
In **All books**, search results, a series, an author's books, Waiting and New (and the Series / Authors name
lists), **Left/Right now jump a whole screen** (12 books) back or forward. The button labels say "« Page" /
"Page »". At the ends it stops on the first or last book. Up/Down still move one book. The Online Library's
first menu and the Get now / Get when charging menu are unchanged.

#### 2. Big pictures load by themselves
Pictures over 256 KB used to show a box saying **"Large Image / Press Confirm to load"**. Now the box says
**"Loading image..."**, the reader decodes it in the background, and the page redraws itself once when it's
ready. You don't press anything, and **Confirm always opens the reader menu**. If you turn the page before it
finishes, nothing redraws. If memory is very tight, the page decodes it directly instead (or shows the existing
"not enough memory" box).

#### 3. Pictures prepared while charging
When the reader is charging (the same run that downloads books, and only with **Download while charging** on),
it now also prepares the pictures for **the book you were reading**: the rest of the current chapter and the
next 2 chapters, so those image pages open quickly the first time.
- It remembers where you were when you close the book or put the reader to sleep from it.
- At most 4 minutes per charge, screen untouched, Wi-Fi off. It stops on unplug or Power and carries on at the
  next charge.
- **Limits in this version:** it only prepares chapters the reader has already laid out (usually the current and
  the next one, since the reader lays out ahead while you read). Newly downloaded books, and very large pictures
  (over 256 KB), are left for the reader to do when you get there. Change font or margins after closing the book
  and the prepared pictures are simply redone.

#### 4. Picture timings in the Speed check report
**Settings > System > Speed check** now has an **IMAGES** section: the last 16 pictures shown, each with its file
size, type (baseline JPEG, progressive JPEG, PNG, GIF), size in pixels, how long it took, and whether it was
decoded on the page turn, in the background, or came from the saved copy. Totals at the end. Send me one after
reading a picture-heavy book.

#### 5. Finished books free their space
When a book goes into **/COMPLETED**, the reader deletes the files it built for reading it (laid-out chapters,
decoded pictures, fonts and styles copied out of the book). It keeps the book, that it's finished, your place,
bookmarks, stats, its Library entry and its cover. Reopening it later is slower the first time, as it lays the
book out again.
- **Happens:** when the reader moves a finished book there, and for books you move there yourself (file browser,
  File Transfer, a computer) the next time you open the Library.
- **First time after updating:** books already in /COMPLETED are cleaned up a few at a time, so the first few
  Library opens can pause for up to about 1.5 s.

#### 6. "On device" is accurate, finished books show "Read"
- Books in **/COMPLETED** (and in folders one level inside the download folder) now count as on the reader.
  They show **Read** in the Online Library, and **Get all missing**, the **Send to X4** collection and the
  waiting list no longer download them again.
- Confirm on a book that's already on the reader (On device or Read) does nothing, so you can't fetch a
  duplicate. Waiting entries that are already on the reader are removed from the list.
- A book you delete shows as missing the next time you open the Online Library, so you can get it again.

---

## From v3.0

#### 1. Home: "More" is gone, a reading-stats tile takes its place (its contents changed in v3.2)
On Orbit-A, B and C the **More** tile is replaced by a small **reading stats picture**: a ring showing today's reading
against your daily goal, your streak, and seven little bars for the last seven days. Confirm on it opens **Reading
Stats** (today card, month calendar; Left/Right change month).

**File Transfer** moved to **Settings > System > Network > File Transfer**. It works exactly as before.

#### 2. Library: Bookmarks tab, no New tab, easier tab switching
- The tabs are now **Books, Recent, Authors, Bookmarks**. *New* is gone; Bookmarks (all your bookmarks across books)
  is its own tab. Confirm on a bookmark jumps into the book at that spot; Left renames it, Right deletes it.
- **Switching tabs works like Settings:** press **Up** on the first row to move onto the tab bar, then **Left/Right**
  to change tab. **Down** or **Confirm** goes back into the list. Holding Up/Down no longer switches tabs.
- **Hold Confirm** on a book for its **Options** (it used to be the Right button). A short press still opens the book.

#### 3. Online Library: tidier order, fixes
- The list now starts with **Search**, then **All books**, then Waiting, New, Series, Authors, Browse live server and
  Update catalog.
- **All books** opened with a "Get now" label by mistake; it now opens the A–Z list properly.
- **"Last updated"** was always blank because the reader's clock wasn't set during charging runs. The reader now sets
  its clock over Wi-Fi during an update, and the row shows the date and time of the last update. Until the next
  update runs, it shows **"N books saved"** instead.
- Leftover outlines from the previous screen ("ghosts") are cleared when the Online Library opens.

#### 4. More titles per screen
Two-line lists (book title + author) are tighter on the Orbit themes: **12 books per screen instead of 9**. This applies
to the Library, All books, search results, series and authors lists.

#### 5. Keyboard: quicker to respond
Keys now act the moment you **press** a button rather than when you let go, which removes about 0.1 s per key. Holds
still work: **hold Confirm** types the key's alternate character (e.g. capital/symbol), **hold Up** moves the text
cursor, **hold Delete** clears the field.

To be honest about it: each key still waits on the e-ink screen redraw (about half a second), and that part is set by
the panel, so typing feels better but not instant.

---

## From v2.41-orbit.3 and .4

#### 1. Orbit themes (Settings > Display > UI Theme)
Three new looks: **Orbit-A**, **Orbit-B** and **Orbit-C**. **Orbit-A** is switched on for you if you were still on the
standard Lyra theme; the old themes are still in the list.

| Theme | Home screen | Moving around |
| --- | --- | --- |
| **Orbit-A** | Your book in a card (cover, % read, time left, progress bar) over four big tiles | Left/Right go through everything; Up/Down move between rows |
| **Orbit-B** | Large cover in the middle, progress under it, a row of icons at the bottom | Left/Right along the row; Up/Down between the cover and the row |
| **Orbit-C** | Greeting, your book, a "Recently added" shelf of 4 covers, then the menu | Up/Down by row; Left/Right across the shelf. Confirm on a cover opens that book |

Every other screen is restyled when an Orbit theme is on:
- Light grey rounded highlight instead of the black bar.
- Proper › arrows instead of `>>`.
- Cleaner tabs and headers.
- Button labels without `«` `»`, and no more empty label boxes.

#### 2. Online Library: your whole catalog, saved on the reader
Online Library now opens a **saved copy of your BookOrbit catalog** instantly, without Wi-Fi.

**The first time**, choose **Save the book list**. On Wi-Fi it walks through *All Books* once, which takes under a
minute for a few hundred books.

**The rows:**
- **Search**: type a few letters of a title, author or series. Results come straight away.
- **All books** *(new in .4)*: every book in the catalog, A to Z by title (a leading "The", "A" or "An"
  is ignored), up to 1,500 books.
- **Waiting to download (N)**: books queued for the next charge. Confirm on one takes it off the list; the **Get now**
  row at the top downloads them all now.
- **New since last update (N)**: what was added to BookOrbit at the last update.
- **Series** and **Authors**: browse offline. A series lists its books in order, with **Get all missing** at the top.
- **Browse live server**: the old live catalog browser, for anything else.
- **Update catalog** (shows when it was last updated): fetches only what's new from *Recent Books*, usually one
  request.

Books show **On device** or **Waiting** on the right. Confirm on a book offers:
- **Get now**: downloads straight away on Wi-Fi.
- **Get when charging**: adds it to the waiting list. If it's already waiting, this option is **Don't get it**.

#### 3. Downloads while charging, even while asleep
When the reader is on a charger, it updates the saved catalog and downloads everything waiting:
1. Turns Wi-Fi on.
2. Updates the saved catalog.
3. Adds anything in your BookOrbit collection **Send to X4** that isn't on the reader.
4. Downloads the waiting list.
5. Turns Wi-Fi off and goes back to sleep.

**The screen is never touched**: your sleep screen stays as it was. Next time you wake the reader, Home shows what
arrived ("2 new books arrived") with their titles; Confirm fetches anything still waiting.

**When it runs:**
- **Put to sleep while already on the charger:** about 30 seconds later.
- **Plugged in while asleep, X4 with Clock off** (Settings > System > Clock Settings): straight away, because plugging
  in starts the chip.
- **Plugged in while asleep, X4 with the clock on, or an X3:** at the next timed check. The reader wakes for a split
  second, with no screen change, every **3 hours** by default. Change it under **Settings > System > Look for a
  charger while asleep** (Every hour / 3 hours / 6 hours). Without a charger it goes straight back to sleep.
- **Limits:** once per charge, with up to 3 retries if something fails (Wi-Fi, server down). A reader left on its
  charger is checked again every 12 hours. A run stops after 10 minutes.
- **Never on battery.** Unplugging during a run stops it cleanly. Pressing Power during a run stops it and wakes the
  reader normally.

**Settings > System:**
- **Download while charging**: on/off.
- **Look for a charger while asleep**: how often the reader checks.
- **Update catalog now** (under Network): runs an update straight away.

Books downloaded while charging use the cover inside the EPUB.

#### 4. Next in series
When you finish a book and the next one in the series isn't on the reader, the **Book finished** screen offers
**Get next when charging: Title (#n)**, using your saved catalog. It goes on the waiting list. (If the next book is
already on the reader, the existing **Open the next book** row shows instead.)

#### 5. Daily goal and reading calendar (replaced in v3.2)
- **Today card:** a ring filling toward your daily goal ("18 of 30 min"), how much is left, and your streak.
- **Month calendar:** each day is shaded by how much you read, from light grey to black when you met your goal.
  **Left/Right** change the month.
- **Daily goal setting:** Settings > Reader > **Daily Reading Goal** (Off, 10–60 min). It's set to 30 min for you.
- **Orbit-B home** also shows **Read N min today** under the progress bar.
- **No clock set:** the calendar and today card need the clock. Without it the screen shows the usual stats.

#### 6. Battery in days, and chapter marks
- **Days of battery:** the Orbit home screens show **~N days** next to the battery %. It's worked out from how fast
  your battery drains while you read and your usual reading time per day.
  - It appears after the battery has dropped a few percent, and is hidden while charging.
  - It can also go in the reader's status bar: Customise Status Bar > **Days of Reading Left**.
- **Chapter marks:** a thin **book progress bar** is now on at the bottom of the page, with small ticks where
  chapters start.
  - Turn the marks off under Customise Status Bar > **Chapter Marks**; the bar itself is under Lower Progress Bar.

#### 7. Smaller fixes
- **Search keyboard:** now centred.
- **Library folders:** names show without brackets and capitals, so `[COMPLETED]` shows as **Completed**. Nothing
  is renamed on the card.
- **Speed report:** `speed-report.txt` no longer shows up in the Library as a book. It's still in All Files.

---

## Test checklist (v3.3)

| Try this | You should see |
| --- | --- |
| Settings | "BookOrbit account" as the first row |
| BookOrbit account > Test connection | "Connected" (or a plain-words error) |
| Change login, press Back halfway | Nothing changed |
| Set up from your phone | An address/QR; the phone form saves and the reader says "Login saved" |
| On beta.1: System > System Update > Check for updates | "Version 3.3-beta.2 is available" -> Install -> restarts on 3.3-beta.2 |
| Close a book with Back at home / away from Wi-Fi | One "Syncing, please wait..." screen then Home / the "Couldn't connect to Wi-Fi" note then Home |
| After your own BookOrbit e-reader login is set up, charge once, then open BookOrbit account | "Syncing: On" |
| Close a book, then look at it in BookOrbit | Its position moved |
| Read a few pages on the web reader, then Confirm > Sync > Pull on the X4 | Jumps to that place |
| Finish a book, rate it, charge | Marked Read with your stars in BookOrbit |
| Update catalog twice | Second time: "Already up to date" |

### v3.2 checklist

| Try this | You should see |
| --- | --- |
| Boot the reader | "3.2" under the orbit picture |
| Home stats tile | A small ring and "Next milestone ..." |
| Confirm on it | Your book's ring with time left (after 10 min / 2% of reading), Recent sessions, Milestones, Top books |
| Read for a few minutes, back to Reading Stats | A new bar on the right; "Last session" shows it |
| Top books | "The Talisman" only once |
| Settings > Reader | No Daily Reading Goal |
| Put the reader on the charger for a run, or open the Online Library | The date and time are right afterwards (status bar clock, "Last updated") |

**Please tell me:** whether the time-left estimate looks believable after a few sessions, and whether the date ever
stays wrong after a charge.

### v3.1 checklist

| Try this | You should see |
| --- | --- |
| Online Library > All books > Right, Right, Left | Jumps 12 books forward each press, back one screen; hints "« Page" / "Page »" |
| Same in Search results, a series, an author | Same paging |
| A book page with a big picture | "Loading image..." box, then the picture appears by itself. Confirm opens the menu |
| Read a picture book a bit, go Home, put it on the charger to sleep, wake later | The next chapters' picture pages open quickly the first time |
| Speed check report after a picture-heavy book | An IMAGES section with each picture's type and ms |
| Finish a book (moved to /COMPLETED) | Same Library entry and cover; reopening it is slower the first time |
| Online Library on a book in /COMPLETED | Shows "Read"; Confirm does nothing |
| Delete a downloaded book, open Online Library | It no longer shows On device; you can get it again |

**Re-check from v3.0:** Library tabs and hold-Confirm Options, the stats tile, "Last updated" after a charge.

**Please tell me:** whether pictures ever stay on "Loading image..." for good, whether the first few Library opens
pause, and send a Speed check report with the IMAGES section.

### v3.0 checklist

| Try this | You should see |
| --- | --- |
| Home (Orbit-A/B/C) | No More tile; a stats tile with a ring, streak and 7 bars. Confirm opens Reading Stats |
| Settings > System > Network | **File Transfer** is there and starts the web server as before |
| Library | Tabs Books, Recent, Authors, Bookmarks (no New) |
| Library: Up on the first row, then Left/Right | Focus moves onto the tabs; Left/Right change tab; Down/Confirm go back to the list |
| Library: hold Confirm on a book | Options menu opens. A short press opens the book |
| Library > Bookmarks tab | All bookmarks; Confirm opens the book at that place |
| Online Library | Search first, All books second; no stray outlines from the previous screen |
| Online Library > All books | The A–Z list (not "Get now") |
| Online Library > Update catalog (on Wi-Fi), then back | The row shows today's date and time; before that it shows "N books saved" |
| Any two-line book list | 12 books per screen |
| Search keyboard | Keys react on press; hold Confirm for the alternate character, hold Up for the cursor, hold Delete to clear |

**Earlier features to re-check:** downloads while charging, next in series on the Book finished screen, chapter marks
on the bottom bar, and the "~N days" battery estimate.

**Please tell me:**
- Anything that looks crowded with the tighter lists.
- Whether "Last updated" shows a sensible time after a charging run.
- Whether the reader ever wakes or redraws when it shouldn't.

A Speed check report (Settings > System > Speed check > Confirm) after a few days helps too.

---

## Install

1. Copy the `x4-orbit-v….bin` file below to the SD card. Keep your current one as a fallback.
2. On the reader: **Settings > System > SD Card Firmware Update**, then pick the file.
3. Open the reader's web page once on Wi-Fi; it fetches the matching `web-….bin` from this release by itself.

**To go back:** flash the fallback the same way, or hold **Up + Power** while turning the reader on.

**Don't install on:** an X4 Pro / X4 Classic, any non-Xteink device, or a USB-locked X4.
