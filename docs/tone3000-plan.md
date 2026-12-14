# Sounds from TONE3000: the plan

**On hold (the owner, 2026-12-14: "let's hold off on tone3000").** Nothing of it is to be started, T0 included, until the owner says so. The owner is downloading sounds by hand to try the built-in amp with.

Written by the architect on 2026-12-14. The owner said yes that day to planning it: a player gets amp sounds (`.nam`), impulse responses (`.wav`, the Cab page) and pedal files (`.nam`) from TONE3000 without leaving Live Room to download, unzip and add by hand. It is for Neural Amp Modeler, built in (`Source/Amp.*`, `Source/AmpPage.*`; `docs/nam-plan.md`).

Nothing here is built. Nothing was downloaded, no account was made, no key was generated and nobody signed in to write it. Read: `docs/realtime-rules.md`, `docs/architecture.md`, `docs/protocol.md`, `docs/nam-plan.md`, `Design/07-built-in-amp.md`, `Source/Amp.h`, parts of `Source/Amp.cpp`, `Source/AmpPage.cpp`, `Source/Remote.cpp`, `CMakeLists.txt`, `deploy.sh`; and TONE3000's public pages and example code (section 16 lists them, and what was not checked). Where a fact is TONE3000's own statement and not something we tried, it says so.

Why it matters: TONE3000's own plugin is the other way to play these sounds. Ours has to be as easy to fill with sounds, and then be better at what only Live Room does: the band, the room, a mix and a phone for each player, the Doubler, the gear in the picture. What is said in `docs/nam-plan.md` section 1 point 4 still holds: nothing from TONE3000 is bundled with the app or put in the repository. A sound arrives only because a person at the band's computer asked for it.

## 1. The decisions in one page

1. **It can be done from a Mac app, and simply.** A player presses **Browse TONE3000** on the amp's page. Their web browser opens TONE3000's own pages, where they sign in (an email and a 6-digit code, once) and choose. TONE3000 sends the browser back to an address on this computer only (`http://127.0.0.1:<a port chosen for that one visit>/callback`), Live Room takes what was chosen, and comes to the front. This is TONE3000's "Select" flow, the one it names for plugins and DAWs, and its own JUCE example does exactly this (section 3).
2. **The phones' port (8750) is not used for it.** That server listens to the whole Wi-Fi, has no encryption, and keeps a log any phone can read. The sign-in gets a listener of its own, on this computer only, alive only while somebody is choosing (section 3.2).
3. **No custom address (`liveroom://`)** either: every copy of the app on the Mac would claim it, and macOS could answer by starting a second Live Room. That breaks the rules that protect the band's app (section 3.3).
4. **One sign-in for the band's computer**, kept in the Mac's Keychain. No Live Room accounts. **Live Room never talks to TONE3000 by itself**: only when a person presses something, never at launch, never on a timer (section 4).
5. **Nothing new runs on the audio thread.** Everything on the network is on a thread of its own, at low priority; not the message thread, not the amp's loader. A file that arrives is checked exactly as a dropped file is today (`amp::Library::add`, `addPedal`), and Live Room keeps its own copy as today (section 5).
6. **Three ways in, one for each kind**, each opening TONE3000 already narrowed to what that page can play: amp sounds (heads, and amps captured with their speaker), impulse responses, pedals. The current kind of amp sound (A2) only, in the first release (section 6).
7. **Each sound from TONE3000 remembers where it came from**: the pack, its maker, its licence, its picture. The chooser shows the picture and the T3K mark, as TONE3000 requires, and the licence and maker are never hidden (sections 7 and 8).
8. **Phones: not in this work.** Getting sounds is done at the band's computer. A phone cannot choose an amp sound at all today, so there is nothing of TONE3000's to mark there yet (section 9).
9. **A dropped .zip or folder is part of this plan, as its first step**, because it needs no account, no key and no network, and it is the way in when TONE3000 cannot be reached (section 10).
10. **Tests never touch the real TONE3000.** A stand-in server on this computer, made-up packs, made-up files, made-up names. A test copy cannot reach the real site or the Keychain, by construction (section 11).

The trades, said plainly:
- **Simplicity for beginners against staying inside the app.** The player leaves Live Room for their browser to choose, and comes back. Choosing inside Live Room's own window is possible later (section 3.4); it costs a web engine inside the app the band plays through.
- **Stability against reach.** A2 only, at most 20 files at a time, and no lists of our own in the first release. Less to choose from inside Live Room, and less that can go wrong during a rehearsal.
- **Latency: none.** Nothing here is in the path of the sound.

## 2. What TONE3000 offers, and what it asks

All of this is TONE3000's own statement, read 2026-12-14. Its API is "version 1; endpoints and data structures may change".

### 2.1 The parts we use

| Part | What it is |
|---|---|
| **Keys** | A *publishable key* (`t3k_pub_...`, the OAuth `client_id`), which TONE3000 says is safe in client code. A *secret key* (`t3k_cs_...`), for servers only: **never in the app, the repository, a test or a log.** Live Room has no server and needs no secret key at all |
| **Select** | `GET /api/v1/oauth/authorize` with `prompt=select_tone`, PKCE (`S256`) and `state`. The person browses and chooses on TONE3000's pages. The browser comes back with `code`, `state`, `tone_id`; or `canceled=true` (which may still carry a `code` if they signed in and chose nothing); or `error` |
| **Narrowing** | `gears` (several joined by `_`, e.g. `amp_amp-cab`), `format` (`nam`, `ir`), `architecture` (`1`, `2`, `custom`). The page says the default is 2 and the example code says leaving it out gives the old kind without A2: **always send it.** `menubar=true` adds a bar with a close button; `preview=true` adds players for demo clips |
| **Tokens** | `POST /api/v1/oauth/token` (`authorization_code`, then `refresh_token`): `access_token`, `refresh_token`, `expires_in`. A refresh answered `invalid_grant` means sign in again. No sign-out or revoke call is documented |
| **A pack** | `GET /tones/{id}`: `title`, `description`, `gear`, `format`, `license`, `sizes`, `images` (a list of addresses), `user` (`username`, `display_name` for verified makers only, `avatar_url`, `url`), `url`, counts (`a1_models_count`, `a2_models_count`, `irs_count`) |
| **Its files** | `GET /models?tone_id={id}` (up to 300 a page): each `id`, `name`, `size` (`standard`, `lite`, `feather`, `nano`, `custom`), `architecture_version` (empty for an impulse response), `model_url`. A file is fetched from `model_url` with the access token as `Authorization: Bearer`. The whole-pack .zip is for approved partners only: not ours |
| **Load** | `prompt=load_tone&tone_id=`: for a pack already known. If it is gone or private, TONE3000 offers a replacement and the id that comes back may differ. For "get it again" (step T7) |
| **Device sign-in** | For things with no browser: a code typed at `tone3000.com/activate`. Sign-in only, no choosing. The last fallback (section 3.4) |
| **Limit** | 100 requests a minute |

TONE3000's own words for things: a **tone** is a pack (one page on their site: a title, a picture, a maker), and its **models** are the files in it (one amp at several settings, or several sizes). Kinds of gear: `amp`, `amp-cab`, `pedal`, `outboard`, `cab`, `space`, `experimental`. Licences: `t3k`, `cc-by`, `cc-by-sa`, `cc-by-nc`, `cc-by-nc-sa`, `cc-by-nd`, `cc-by-nc-nd`, `cco`.

### 2.2 The terms that bind us

| TONE3000 asks | What we do |
|---|---|
| Independent developers: free and self-serve, **no sign-off**, if the Design Requirements and Cross-Promotion guidelines are followed. They use Select, Load and the short lists (favorited, downloaded, created, trending, latest). "If you're integrating TONE3000 into a company's ... product, a commercial agreement is required", and the example's page puts paid products, and products that go with one, there too | Live Room is the owner's own free project: **the owner confirms this is so** (section 15). We use Select, the pack and its files, later Load and perhaps the short lists. Never search, never the partner .zip, never favouriting |
| "Only download models when a user requests them." No bulk download, no mirror, no cache of the catalogue, nothing preloaded or bundled | Section 4.3: no request without a press. Only the files a person ticked are fetched |
| No redistribution outside the integration | Files go to the band's data folder and nowhere else. Nothing of TONE3000's is ever in git, in a test, in a screenshot in the docs, or sent to a phone |
| "Do not strip, hide, or alter creator names, tone metadata, or license information." Licences are respected, with attribution where the licence asks | Section 7: maker, pack, licence kept beside every sound and shown. Rename... changes the band's name for a sound, not the record of where it came from |
| Shown as TONE3000's, not as ours: "Powered by TONE3000", their logo unaltered, a link to tone3000.com in the product and its README. No implying endorsement without written approval | Section 8. One thing to settle: their recommended splash begins "[Your brand] has partnered with TONE3000" (section 15, question 8) |
| Access tokens only on behalf of the person who signed in; delete a person's data if they revoke access or ask | One sign-in, shown by name wherever TONE3000 is shown. Sign out forgets the tokens and the name (section 4.2) |
| Keys can be revoked for breaking the terms; "you are responsible for all activity under your keys" | Section 4.4: where the publishable key lives |

### 2.3 The seven design requirements, and whose they are here

| | TONE3000 requires | In Live Room |
|---|---|---|
| 1 | The way in is where a sound is added to a block | **Browse TONE3000** beside **Add amp sounds...** and **Add impulse responses...** (the list's foot and the empty card, Design/07 A5, A6), and beside **Add a pedal file...** in the saved pedals (A17.4) |
| 2 | A splash before the first sign-in, with their recommended words and the full logo | A panel of ours, shown once before the first visit (and again after Sign out) |
| 3 | Sign-in through Select (email and 6-digit code) | Theirs, in the browser |
| 4 | Any list of their packs shows picture, title, kind of gear, format, maker with avatar, their branding, who is signed in, tabs Favorites / Created / Downloaded, and a lasting way to the whole catalogue | **We show no list of their packs in the first release**: the lists are on their pages, reached by Browse TONE3000, which is always there. Lists of ours are step T8 |
| 5 | A loaded sound shows its picture and the T3K mark in its block; title, kind, format and maker where there is room | The chooser on the Amp and Cab pages and its list's rows; a pedal from TONE3000 on the board and in the saved pedals. The gear picture in the room stays ours ("How it looks (picture only)"): to be settled in the design (section 8.3) |
| 6 | A details view: picture, title, kind, format, maker, a way to switch between the files of the pack, the maker's description where there is room | The panel that opens when the browser comes back, and again later from the sound's "..." (section 8.2) |
| 7 | The full logo first, the T3K mark in small places; their official files | The splash and the panel's head carry the full logo; buttons and choosers the mark. The files come from their site, with the owner's go-ahead |

Cross-promotion (theirs to ask, the owner's to do): the full logo, a sentence on what it gives, and a link to tone3000.com on the product page (ours: `README.md` and a GitHub release's notes). Announcements on social media are in their guidelines too; whether to make any is the owner's.

## 3. Signing in and choosing, from a Mac app

### 3.1 One visit, step by step

1. A player presses **Browse TONE3000** on their Amp, Cab or Pedals page. (The first time: the splash, then **Continue**.)
2. Live Room makes a fresh secret for this visit (the PKCE verifier) and a fresh `state`, both from the system's secure random numbers (`SecRandomCopyBytes`; `juce::Random` is not for secrets), and opens a listener on `127.0.0.1`, on a port the system picks.
3. It opens the player's own browser (`URL::launchInDefaultBrowser`) at TONE3000's authorize address with: the publishable key, `redirect_uri=http://127.0.0.1:<port>/callback`, `response_type=code`, the challenge, `state`, `prompt=select_tone`, `menubar=true`, `preview=true` (section 15, question 7) and the narrowing for the page it was pressed on (section 6.1).
4. The page in Live Room shows that it is waiting, with **Cancel**. Nothing is blocked: the band plays on, and every other control works.
5. The player signs in if TONE3000 asks, browses, chooses. The browser is sent to the listener.
6. The listener checks the `state`. Wrong or missing: `404`, nothing else happens. Right: it answers with a small fixed page of ours ("Back to Live Room. You can close this tab."), hands the answer to the message thread, and closes. Live Room comes to the front.
7. The network thread trades the `code` and the verifier for tokens, then asks for the pack and its files. The panel of section 8.2 opens with them.
8. The player ticks what they want and presses the button. Each file is fetched, checked and added (section 5.3).

`canceled=true`: the waiting ends quietly; if a `code` came with it the sign-in is kept. `error`: the waiting ends, with one plain sentence only if something can be done about it.

One visit at a time for the whole app (there is one sign-in). A second press of Browse TONE3000, on any page, ends the first visit and starts another. The visit remembers which player's instrument asked and for which kind. The listener lives until the answer comes, Cancel, quitting, or two hours (choosing can take long; an idle listener on this computer costs nothing).

### 3.2 Which address the browser comes back to

**`http://127.0.0.1:<port>/callback`, a listener of its own, this computer only, for one visit.** TONE3000's example for JUCE says such addresses are "always accept[ed] without registering them on your key (RFC 8252 §7.3)", and does the same. The API page itself shows only an HTTPS and a custom-scheme example and does not mention them: the first live try (step T6) confirms it.

**Not the phones' server on 8750**, although it is already there:
- It listens on every network interface: the whole room's Wi-Fi can reach it. A sign-in's answer has no business on a port other people's phones can call.
- It has no encryption and (with no room password) no check at all, and `GET /log` shows the last 60 requests to anybody: the `code` would be in it.
- Its port is the first free of 8750 to 8759, and the real app and a test copy both have one. The address must be exactly the same when the code is traded as when the visit began.
- Mixing a sign-in into the server that carries the band's faders makes both harder to reason about. PKCE would in fact protect the code even there (it is useless without the verifier, which never leaves the app); this is about keeping the two apart, not about a known hole.

What the listener is: a `StreamingSocket` on `127.0.0.1` port 0 on a short-lived thread; it reads at most 16 KB with a 2 second deadline, answers only `GET /callback` whose `state` matches, serves one fixed page with no script and nothing loaded from elsewhere, and takes one answer. Any other program or web page on the Mac can send requests at the port; without the `state` they get `404`, and without the verifier a stolen code is worth nothing.

### 3.3 Why not `liveroom://`

TONE3000 accepts a custom scheme if it is registered on the key. macOS gives such an address to whichever app claims it. On the band's Mac that is `dist/Live Room.app`, the copy in `build/`, and every test build: macOS may hand the answer to the wrong copy, or start one. Starting a copy of Live Room by accident is exactly what the rules in `CLAUDE.md` forbid. The loopback address always reaches the copy that asked.

### 3.4 If that does not work

In this order; none is built unless the one before fails in the room:

1. **Choosing inside Live Room's own window** (JUCE's `WebBrowserComponent`, which TONE3000's JUCE example also shows): the page is watched and stopped before it ever loads the callback address, so no listener is needed. Cost: `JUCE_WEB_BROWSER=1`, WebKit inside the app the band plays through, a sign-in that lives apart from the player's browser, and web pages (and their demo clips) running beside the audio engine. It would also be the easier flow for a beginner (nothing leaves the app). Offered to the owner as a later choice, not a first step (section 15, question 6).
2. **Device sign-in, and lists of our own:** Live Room shows a code, the person types it at `tone3000.com/activate` on any phone or computer, and then chooses in Live Room from Favorites / Downloaded / Created, having favourited the pack on TONE3000's site. This needs the lists of step T8.
3. **The .zip from TONE3000's site, dropped on the page** (step T0). Always there.

## 4. The sign-in that is kept

### 4.1 Where it lives

- **The refresh token: in the Mac's Keychain** (a generic password, service "Live Room TONE3000"), through a small wrapper of our own on `Security.framework` (JUCE has none). The installed app is signed with the same certificate from one build to the next (`deploy.sh`), so the Keychain does not ask again after a deploy. An unsigned install would be asked each time: one more reason to keep the signing keychain.
- **The access token: in memory only.** Never written to disk, to a log, to `/state`, `/log` or any test aid.
- **The Keychain is read only when a person presses a TONE3000 control**, on the network thread: never at launch. A Keychain question on screen at start-up would be one more thing that leaves the app waiting while the band wonders why (as the microphone question once did).
- **A test copy never touches the Keychain** (section 11): it keeps its made-up token in a file in its own data folder.

### 4.2 Refresh, sign out, who is signed in

- Before a request, if the access token has under a minute left, it is refreshed first; one refresh at a time; a `401` is retried once after a refresh. This is what TONE3000's example does.
- A refresh answered `400` or `401`: the tokens are forgotten and the next press of Browse TONE3000 signs in again. A network failure or a `5xx`: the tokens are kept, that one request fails, and the page says "Could not reach TONE3000. Check this computer's internet connection." (the designer's words to finish).
- Every visit through Select brings a new code, so new tokens: the kept ones are replaced.
- **Sign out of TONE3000** deletes the Keychain entry and forgets the name. Nothing is said to TONE3000 (no such call is documented). **The sounds stay**: they are the band's copies, like any file a person downloaded. The player's browser stays signed in at TONE3000, which is the browser's business; the splash's or the account line's help says so in one sentence, so that a player who wanted another account knows to sign out there too.
- **One sign-in for the band's computer.** It is whoever signed in on that Mac: the owner, or an account the band shares. TONE3000 counts the downloads as that person's. "Signed in to TONE3000 as (name)" is shown wherever TONE3000 is shown in Live Room. A second player who wants their own account signs out and in. Live Room has no player accounts and this adds none.

### 4.3 The rule: no request without a press

Live Room sends something to TONE3000 only as the direct result of a person pressing **Browse TONE3000**, the panel's add button, **Try again**, or opening a sound's details. Nothing at launch, nothing on a timer, nothing when a band file is opened, no refresh while idle. Reasons: the band's computer may have no internet in a rehearsal room and must not behave differently for it; TONE3000 forbids fetching what nobody asked for; and a program the band plays through should be quiet on the network while they play.

### 4.4 The publishable key

TONE3000 says it is safe in client code. Even so, **recommended: keep it out of git.** CMake reads it from a git-ignored file at the repository's root (`tone3000.key`), and `deploy.sh` builds with it. A build without the file has no TONE3000 control anywhere (nothing is drawn that the engine cannot back). Why: the repository is public, a key in it lets any fork act as "Live Room" at TONE3000, and what is done under the key is the owner's responsibility. The cost is one file to keep beside the signing keychain. If the owner would rather other people's builds work out of the box, it can be checked in; nothing else in the plan changes (section 15, question 3).

On the key at TONE3000, **the owner registers one redirect address, `http://127.0.0.1/callback`**. By the example's README, once any address is registered only registered ones and loopback ones are accepted: this shuts out every web address for our key, so nobody can build a look-alike sign-in with it.

## 5. Threads, and the real-time rules

### 5.1 Who does what

| Thread | Does | Never |
|---|---|---|
| **Audio thread** | Nothing new. It learns of a new sound exactly as today: one atomic pointer (`incoming`), taken at the start of a block (`docs/realtime-rules.md` 3.4) | Anything of this plan |
| **"Live Room TONE3000"** (new, one, started the first time it is needed, low priority) | Every request, every download, the Keychain, decoding and shrinking a picture, unpacking a .zip (step T0). Results go to the message thread with `callAsync` through a weak reference, and are dropped if the page that asked is gone | Touching `Engine`, `Member`, `Processor` or a component |
| **The visit's listener** (new, alive only during a visit) | Section 3.2 | Anything else |
| **Amp loader** (as today) | Checking, measuring and copying an arrived file: `Library::check`, `add`, `checkPedal`, `addPedal`, unchanged | Waiting on the network. **A download is never a job of the loader**: a stalled download must not keep a scene's amp sound waiting |
| **Message thread** | Starting and ending a visit, the panel, the library's list | A request, a Keychain call, a file bigger than a few kilobytes |

### 5.2 Rules for the build

1. **No network call on the audio thread, the message thread or the amp loader.** A stalled connection must freeze nothing: the message thread is also what carries the phones' commands.
2. **Every request has a deadline** (10 s to connect, 60 s for a file) **and a size limit** (a `.nam` 32 MB, an impulse response 8 MB, a picture 8 MB, an answer in JSON 2 MB; plugin-host sets the figures from what the loader accepts today). Over the limit: stopped, the part file deleted, one sentence.
3. **The thread is low priority** (JUCE's background priority, which on Apple silicon keeps it to the efficiency cores), so a download can never take a fast core from the audio thread or the loader. It stops within its deadline when the app quits.
4. **Downloads are one at a time**, at most 20 files for one press. With the pack, the list and the picture that is under 25 requests against TONE3000's 100 a minute. A `429` waits as long as the answer says, once, then gives up with a sentence.
5. **The token goes only to TONE3000.** Requests are HTTPS to the one origin compiled in. `model_url` is not trusted as given: its path is taken and put on our origin, as TONE3000's example does. Redirects are not followed with the token. Pictures are fetched without the token, HTTPS only.
6. **What the server sends is not trusted.** Names are cut to a length and never used as file names or paths (files are named by numbers we make, then by fingerprint as today). A picture is decoded on the network thread, shrunk to 512 pixels at most and written again by us as a JPEG; if it cannot be decoded (JUCE reads PNG, JPEG and GIF; ImageIO can be used for others) the sound has no picture, which is not an error. A `.nam` or `.wav` gets every check a dropped file gets.
7. **Files land in a holding folder inside the data folder** (`<data folder>/TONE3000/arriving/`, the same disk, emptied at launch and after each add), and from there go through `Library::add` or `addPedal`, which copy them in under their fingerprint. The data folder holds the only copies.
8. **Not during a take**, as today: `add` and `addPedal` refuse while the band is recorded or counted in (`takeRunning`), so Browse TONE3000 is grey then with the page's usual words ("Not while recording: press Stop first."). If a take starts while files are arriving, what has arrived waits in the holding folder and the panel offers it again after Stop. Nothing is thrown away and nothing is added half-way.
9. **A queue of checks must not hold up a sound somebody is waiting for.** Measuring a file takes about a second on the loader, and a pack can be 20 files. To be read in the code at step T3 (this plan did not): how long a scene's, a preset's or the chooser's load waits behind checks already queued. The bar: no longer than one file's check, as with dropped files today. If the loader's queue is strictly first come, loads go to its front.

### 5.3 What the real-time review will look for (step T6)

That section 1 of `docs/realtime-rules.md` is unchanged (no new code on the audio thread); that no new lock is shared with the audio thread or held by the loader across a request; rule 9's figure; and, in qa-tester's round, no late block in a made-up band of six while a pack of 20 arrives slowly from the stand-in and is added. When built, `docs/realtime-rules.md` 3.4 and `docs/architecture.md` section 6 each get their line.

## 6. What arrives, and where it goes

### 6.1 Three ways in, each already narrowed

| Pressed on | Sent to TONE3000 | Arrives as |
|---|---|---|
| **Amp page** | `format=nam`, `gears=amp_amp-cab`, `architecture=2` | Amp sounds. A pack whose gear is `amp-cab` (an amp captured with its speaker) switches the Cab off by itself with the line the page already has ("This sound already includes its speaker."), as the file's own `gear_type` does today |
| **Cab page** | `format=ir`, `gears=cab` | Impulse responses |
| **Pedals page** (Edit pedals, Add a pedal) | `format=nam`, `gears=pedal_outboard`, `architecture=2` | One pedal file, into the maker (**New pedal**), its name filled in from the file's |

TONE3000 says the kind of gear is locked to what we send, so the player cannot wander into what the page cannot play.

| TONE3000's kind | In Live Room |
|---|---|
| `amp` (a head or amp without speaker) | Amp sound; needs an impulse response |
| `amp-cab` (once `full-rig`) | Amp sound that includes its speaker; Cab off |
| `cab`, format `ir` | Impulse response. As today only its first 0.2 s is used (`longestCabSeconds`) |
| `pedal` | Pedal file |
| `outboard` (preamps, compressors and the like) | Offered as a pedal: it is a `.nam` that goes before the amp, and the loader already treats "preamp" so. Not offered as an amp sound |
| `space` (rooms, reverbs), `experimental` | Not offered. A long room response in the cab's place would be cut to 0.2 s and sound wrong |
| Formats `aida-x`, `aa-snapshot`, `proteus` | Never asked for: Neural Amp Modeler cannot play them |

**Two opinions on what a file is.** The pack's `gear` decides which list a file goes to. The file's own `gear_type` is still read (`Amp.cpp`'s loader) and still has its say as today: a pedal file that says it is an amp gets the maker's question ("This file looks like an amp sound, not a pedal."). If a pack comes back with a gear or format that was not asked for, the files are sorted by what the pack says, and a format we cannot play is refused in one sentence. If a pack of amp sounds also holds impulse responses (the pack has an `irs_count`; how they are listed is not known, section 16), they are offered in the same panel as impulse responses, told apart by the file's ending and its empty `architecture_version`.

### 6.2 A2 and A1

**The first release asks for A2 only** (`architecture=2`). A2 is the current kind, the lightest for its quality (`docs/nam-plan.md` 2.6), and holds Full and Lite in one file, which is what the band's one Full-or-Lite rule works on (`amp::setQuality`). The loader plays A1 as well, and an A1 file dropped by hand is still accepted as today. What this costs: a pack that exists only as A1 cannot be chosen from inside Live Room at first. How much of the catalogue that is, is not known; the first live try looks, and "older amp sounds" becomes a step if it matters (section 13). `custom` is never asked for: the loader refuses kinds it has not measured.

### 6.3 Sizes, and the band's limit

- **Every arrived file is measured on this Mac as any added file is**, and refused if it is too heavy alone (`heaviestPercent`, 12), with the sentence the page has. TONE3000's `size` word is shown in the panel beside each file, as theirs, to choose by; it is never used in place of our own measurement.
- **Amp sounds:** a file with two sizes plays at the size the band's rule says. Amp sounds are always played and only counted (`docs/nam-plan.md` 5d 3.3), so a heavy one can take the band over its limit (`amp::Library::bandRoom`, 22 until P7); the engine's health line already says so (`overFull`). Nothing new.
- **Pedals:** a file with two sizes plays at the smaller, always, as today. A pedal with no room is not put on the board, with the sentence the page has ("... use a smaller version of this pedal (often called lite, feather or nano)"). When a pedal pack has several sizes the panel lists the smaller first.
- **What a file costs is not known before it is here.** We do not fetch files to measure them before a person asks (TONE3000 forbids it, and so does section 4.3). So a refusal comes after the download, in the file's row, and the file is not kept.

### 6.4 A pack with many files

A pack is often one amp at several settings, sometimes in several sizes: up to 300 files. The panel lists them all, by TONE3000's own order, each with its name and size.
- **Amp sounds and impulse responses:** tick any, at most 20 at a time. A pack of one file comes ticked. The first one added starts playing for the player who asked, the rest join the band's list (as Design/07 A7).
- **Pedals:** one at a time, because each goes through the maker.
- A file the band already has (the same contents) is not added twice; its row says so, as today.
- Each sound gets the name TONE3000 gives the file; where a pack's file names say nothing by themselves ("Standard"), the pack's title goes in front. **Rename...** works as for any sound. The look is the plain one until **How it looks...** is used.

## 7. What is kept for each sound

### 7.1 Beside the sound, in the library's index

`Amps/index.xml` and `Pedals/index.xml` gain one optional element under a sound or a pedal. A sound added from a file has none.

```
<From site="tone3000" tone="(pack id)" model="(file id)" title="(pack title)" file="(the file's name at TONE3000)"
      gear="amp" format="nam" size="standard" architecture="2" licence="cc-by-nc"
      by="(username)" byName="(display name, if any)" page="(the pack's address, without its query)" got="2026-12-20"/>
```

- **The picture:** one for each pack, `<data folder>/TONE3000/pictures/<pack id>.jpg`, made by us from the first of the pack's `images` (section 5.2, rule 6). Every sound of the pack shares it. Kept, because TONE3000 requires a loaded sound to show it and the band may be offline.
- **The pack's address is kept without its query**: for a private pack it can carry a sharing token, which is not ours to keep.
- **Not kept:** the description and the maker's avatar (fetched when the details are opened and there is a connection; without one the details show what is kept), who was signed in, any token.
- `amp::Sound` and `amp::Pedal` each gain the same optional record (`from`), which `Library::sounds`, `find`, `pedals` hand to the page. Nothing in the audio path reads it.
- **Rename..., How it looks... and the maker change the band's name and look only.** The record of pack, maker and licence cannot be edited from the page.
- A folder brought from another Mac brings its index and its pictures with it, as today.

### 7.2 The licence

Kept as TONE3000 gives it and **shown as it is given, with the maker, in the details and one press away from every sound** ("..." on its row: **About this sound**), with **View on TONE3000**, which opens the pack's page in the browser. Live Room does not explain or judge a licence: what `t3k` or a no-derivatives licence allows a band to do is between the band and the maker. What Live Room itself guarantees: it does not alter a file, does not send it anywhere, and does not hide who made it. The Credits window gains "Sounds from TONE3000", listing each such sound of this band with its maker and licence, which is also where attribution is given for licences that ask for it.

### 7.3 In the amp's settings: later

The amp's settings name a sound by its fingerprint and name (`createState`: `amp`, `ampName`, `cab`, `cabName`, a pedal's `id`). For **Get it again from TONE3000** (step T7: a band file opened on a Mac without its sounds) they must also carry where the sound came from: optional `ampFrom`, `cabFrom` and a pedal's `from`, each `t3k:<pack id>/<file id>`, written from the index, kept when the sound is missing, and left out of the comparison that says a preset is "edited". Not in the first release: it changes what a saved band holds, and deserves its own step and review. Band files saved before that step cannot offer it; **Find the file...** works as today.

## 8. The page: what it must be able to ask and do

The layout, the words and the pictures are the ux-designer's (a new section of `Design/07-built-in-amp.md`, with its mockup), reviewed by the beginner-advocate before anything is built. This is what the engine side offers and what TONE3000 requires of the result.

### 8.1 What the page can ask

A sketch of the surface; plugin-host names it as built. All on the message thread; everything slow happens elsewhere and answers later.

| The page asks | The answer |
|---|---|
| Is TONE3000 here? | Built with a key (or, in a test copy, given a stand-in). If not, no TONE3000 control is drawn |
| Who is signed in? | Nobody, or a name. Known without the network once it has been read |
| Browse (for this instrument, for amp sounds / impulse responses / a pedal) | Starts a visit. Later, once: cancelled, failed (one sentence), or a pack with its files |
| Cancel | Ends the visit |
| Get these files of this pack | For each: getting, checking, added (the sound, as `Library::add` answers), or refused with the sentence `Library` gives today |
| Details of this sound | What is kept, at once; the description and avatar later if there is a connection |
| Sign out | Done at once |

### 8.2 The panels

- **The splash** (once, before the first visit): the full TONE3000 logo, their recommended words (the designer takes them from tone3000.com/api, exactly; question 8), what will happen ("Your web browser opens. Choose there, and the sound comes back here."), **Continue** and **Not now**.
- **Waiting:** says the browser is open and that choosing happens there, with **Cancel**. It must not cover the amp's knobs or stop the page being used: a player may wait a long time.
- **The pack** (TONE3000's "tone details", requirement 6; also our adding panel, Design/07 A7, with a head of TONE3000's): the pack's picture, title, kind, format, the maker with avatar, the licence, the description where there is room, the full logo, who is signed in; the files with their sizes, to tick; one button that fetches, checks and adds what is ticked in one press (the rows then read as A7's do: "Checking...", "Ready", or the refusal); **Browse TONE3000** to go back for another; **View on TONE3000**.
- **About this sound** (from "..." on a row of the list, or on a saved pedal): the same head, what is kept, and the other files of the same pack the band has. Requirement 6 asks that a player can "easily switch between models within a tone pack from this view": choosing one of them here plays it, as the list does.

### 8.3 The marks

- **The chooser** (‹ name ▾ ›) on the Amp and Cab pages: for a sound from TONE3000, its pack's picture and the T3K mark, and where there is room the pack's title and maker. **The list's rows** the same, small.
- **A pedal from TONE3000:** the mark and the picture where the pedal is named (the saved pedals' row, the pedal's caption on the board). **To settle in the design, and with TONE3000 if it is unclear:** our reading of "the tone image ... in the signal block" is that it sits beside the gear, not in place of it. The drawn head, cab and pedal are Live Room's own look and one of its edges, and what stands in the room is "How it looks (picture only)".
- **Pack pictures are other people's photographs, often of real amps with their makers' names.** They are shown to the band from the band's own data folder. They never go into the repository, a mockup, a test or a screenshot in the docs: those use made-up pictures.

### 8.4 Words

The glossary keeps its words: what arrives is an **amp sound**, an **impulse response** or a **pedal file**, on a **computer**, for a **player**. TONE3000's own names are used where their thing is named: **Browse TONE3000**, **View on TONE3000**, **Sign out of TONE3000**, "Signed in to TONE3000 as ...". Their "tone" (a pack) and "model" (a file in it) are words the glossary avoids for our own things; the designer proposes what the panel calls a pack and its files, and adds the words to `docs/glossary.md`.

**One earlier decision changes.** Design/07 A6 says where to find sounds is not said, by the owner's word of 2026-12-12 ("We do not need to tell them where to get them just that they don't have any."). With this work the empty cards carry **Browse TONE3000** beside **Add amp sounds...**. Taken as part of the owner's yes of 2026-12-14; confirmed in section 15, question 5.

## 9. The phones

**Getting sounds from TONE3000 is done at the band's computer, in this work.** No phone command reaches it, as no phone command adds a file today (`docs/protocol.md` section 7). `docs/protocol.md` changes only by that sentence and the test aids of section 11, when built.

Why a phone cannot simply do it:
- A phone's browser would have to be sent back to the Mac at its Wi-Fi address (`http://192.168...:8750`). That is not a loopback address, changes from room to room, and is the open, unencrypted server of section 3.2.
- A player's phone is signed in to TONE3000 as that player; the band's computer as whoever signed in there. Joining the two is player accounts by another door, which is out of scope.
- A phone cannot choose among the band's amp sounds at all yet (only knobs, switches, presets and the board's pedals reach phones), so a sound fetched from a phone could not even be picked there.

Nothing of TONE3000's is shown on a phone today, so requirement 5 asks nothing of the phone page yet. **When phones come to list amp sounds** (planned in `docs/nam-plan.md` 2.8, not built), each sound from TONE3000 carries its mark and maker there; the picture is served by the Mac from its own copy.

Later, and only on the owner's word (section 13): (a) a phone lists the Favorites of the account signed in on the Mac and asks the Mac to fetch one; the Mac makes every request, the phone sends only a pack's id out of a list the Mac itself fetched. (b) TONE3000's example has a "LAN relay" by which a phone on the same Wi-Fi signs in and the code reaches a device on the network. It is shown only as a development demo and is not on the API page; it would need TONE3000's word that it is supported, and a second look at section 3.2's objections. Neither reaches outside the room's Wi-Fi.

## 10. A dropped .zip or folder

**In this plan, as step T0, ahead of everything else.** It needs no account, no key, no network and no word from TONE3000; it helps every player who downloads by hand, from any site; and it is what is left when TONE3000 cannot be reached. Today a .zip is turned away with "This is a .zip. Double-click it to open it, then drop the .nam and .wav files from inside." (`zipSentence`, Design/07 A6 and A7).

- **Accepted:** a `.zip` or a folder, dropped on the amp's page (and, the designer's choice, pickable in the choosers). Its `.nam` and `.wav` files are found, in folders inside it too; everything else is passed over without a word (notes, pictures, `__MACOSX`, hidden files, a .zip inside the .zip).
- **Sorted:** a `.wav` is an impulse response. A `.nam` is sorted by its own `gear_type` as the loader reads it today: one that says pedal is offered as a pedal file, any other (and an empty one: the field is often empty or wrong) as an amp sound. The rows go to the adding panel that exists (A7); what the panel does with pedal files found among amp sounds is the designer's (send the player to the Pedals page, or offer the maker from there).
- **Bounds** (a .zip is untrusted): at most 300 files looked at, 32 MB for any one unpacked, 256 MB in all; over that, one sentence and nothing added. Each wanted entry is unpacked by itself into the holding folder under a number of ours: a name or path from inside the .zip is never used as a path. A folder is walked four levels deep at most.
- **Where:** unpacking is done on the new low-priority thread of section 5.1 (which this step therefore brings, before any network exists), never on the message thread or the loader. The checks and the copy are the loader's, as today.
- **One new check, for both ways in:** a `.wav` that is plainly a recording and not an impulse response (packs may carry demo clips; a clip would today be taken as a cab made of its first 0.2 s) is refused: "This .wav is a recording, not an impulse response." plugin-host proposes the length above which that is said.
- Not during a take, as any adding.

## 11. Tests

Made-up data only: no file, picture, name or maker from TONE3000 or from the band, ever. **No test, and no test copy started by a test, can reach tone3000.com.**

### 11.1 How a test copy is kept away from the real thing

- In a test copy (`LIVEROOM_DATA_DIR` set) the address of "TONE3000" comes **only** from `LIVEROOM_T3K_URL`, which must be `http://127.0.0.1:<port>`; anything else, or nothing, and the feature is absent. The real address is never used by a test copy whatever key it was built with.
- **The one exception is the live try of step T6**: a test copy started by hand, with the owner there, with `LIVEROOM_T3K_LIVE=yes` beside its data folder. It then uses the real address and the key it was built with, and still keeps its token in its own data folder, never the Keychain. No script in `Tests/` sets that switch, and `Tests/lr.py` refuses to start a copy while it is set in the environment.
- A test copy keeps its token in `<its data folder>/TONE3000/token` and never calls the Keychain.
- A test copy never opens a browser: the address it would open is shown by a test aid, and the test fetches it itself.
- Plain HTTP to `127.0.0.1` from the app may be stopped by macOS's App Transport Security: to be tried in the first hour of step T2. If it is, the app's `Info.plist` allows local networking only (`NSAllowsLocalNetworking`), which loosens nothing for real sites.

### 11.2 The stand-in: `Tests/t3k_stand_in.py`

Python's own HTTP server on `127.0.0.1`, a port the system picks, started and stopped by each test. qa-tester writes it first, from section 2.1, so that plugin-host builds against it; it is the contract between them.

- `GET /api/v1/oauth/authorize`: checks what was sent (the key, `S256`, a `state`, a loopback `redirect_uri`, the narrowing) and answers with a redirect to the app's listener, carrying what the test scripted: a pack, `canceled=true` with or without a code, an `error`, a wrong `state`.
- `POST /api/v1/oauth/token`: checks the verifier against the challenge; gives tokens that last a few seconds, so that refresh is exercised; can be told to answer `invalid_grant`.
- `GET /api/v1/tones/{id}`, `GET /api/v1/models?tone_id=`, the files, the pictures: a made-up catalogue built by script each run (amp sounds from the generator the amp's tests already use, impulse responses of a few milliseconds of fading noise, flat-coloured pictures, names like "Stand-in Crunch" by "maker-one"). It refuses a file request without the token.
- Faults on request: `401` once, `403`, `404`, `429` with a wait, `500`, an answer that never ends, a file cut short, a file over the size limit, a page of HTML where JSON is due, a pack of 300 files, a picture that is not a picture, a `model_url` on another host, a pack whose gear is not what was asked for.

Test aids, in a test copy only, written into `docs/protocol.md`'s test-aid table when built: `GET /t3k` (signed in or not, the visit and the address it would open, each row's state, the last sentence; never a token) and `POST /cmd` with `t3kBrowse`, `t3kGet`, `t3kCancel`, `t3kSignOut`. They exist only in a test copy, like `/amps`.

### 11.3 The tests

| Test | Shows |
|---|---|
| `Tests/amp_zip.py` (T0) | A .zip and a folder of made-up files: sorted by kind, the extras passed over, each bound refused with its sentence, a path inside the .zip never followed, the recording refused, nothing added half-way |
| `Tests/t3k_visit.py` (T2) | A whole visit against the stand-in; a wrong `state` changes nothing and gets `404`; cancel with and without a code; the listener gone after the answer, after Cancel and at quitting; a second visit ends the first; the token refreshed, and forgotten on `invalid_grant`; Sign out; the token in no log, no test aid and no file but the test copy's own |
| `Tests/t3k_get.py` (T3) | Each kind arrives in the right list with its record and picture; an amp captured with its speaker turns the Cab off; too heavy, wrong rate, stereo and already-here are said as today; every fault of 11.2 ends in one sentence with no part file left and the library as it was; over 20 refused; a take starting mid-way keeps what arrived and adds nothing until Stop; the token is never sent to another host |
| `Tests/t3k_page.py` (T4) | The page's side, with pictures looked at: the ways in, the splash once, waiting, the pack's panel, the marks, About this sound, no control at all in a copy with no stand-in |
| In qa-tester's round (T6) | Section 5.3: no late block in a made-up band of six while 20 files arrive slowly and are added; thread sanitizer over the visit and the get; the hold and heap checks of the amp as they are |

Following `CLAUDE.md`: a builder runs only its own tests, once; the full round is qa-tester's at T6.

**Not covered by any test:** the real browser and TONE3000 itself, which are the one live try of T6 with the owner at the Mac; and the Keychain wrapper, which only the signed, installed app can show: the owner signs in once more after the deploy, and once again after the deploy that follows (no question from macOS either time).

## 12. Who builds what, in order

| Step | Who | What | Needs |
|---|---|---|---|
| **T0** | plugin-host (engine), ux-designer (words, page), qa-tester (`amp_zip.py`) | A dropped .zip or folder (section 10), and the thread of section 5.1 | Nothing. Can start now |
| **T1** | ux-designer, then beginner-advocate | The design: a new section of `Design/07-built-in-amp.md` and its mockup for section 8 (ways in, splash, waiting, the pack's panel, the marks, About this sound, the account line, every sentence for when something fails), and the new words for `docs/glossary.md` | The owner's answers to questions 5 to 8; TONE3000's logo files (question 4) before a mockup is shown |
| **T2** | qa-tester (the stand-in, first), plugin-host (`Source/Tone3000.*`: PKCE, the listener, the token store, the network thread, the requests), companion-sync (reads the listener and the token handling for safety; owns the test aids in `Remote.cpp`) | Sections 3, 4, 5 against the stand-in. `t3k_visit.py` | Nothing from the owner: built and tested without a key |
| **T3** | plugin-host | The library's side: the record and the picture (section 7.1), getting and adding (sections 5.2, 6), rule 9. `t3k_get.py` | T2 |
| **T4** | ux-designer (builds the page), beginner-advocate (final pass) | Section 8 in `Source/AmpPage.cpp`, the Credits list. `t3k_page.py` | T1, T3 |
| **T5** | ux-designer, the owner | Cross-promotion: the logo, a sentence and the link in `README.md`; "Powered by TONE3000" and the link in Credits | The logo files |
| **T6** | architect (review: section 5.3, and the listener and token), qa-tester (the round), then the owner | One live try before any deploy: a test copy in `build-drums` built with the owner's key and started by hand with `LIVEROOM_T3K_LIVE=yes` (section 11.1), its output muted; the owner signs in and gets one amp sound, one impulse response and one pedal. What to look at: section 16's list. Then the deploy, and the Keychain looked at in the installed app | The owner's account and key; the owner at the Mac; the owner's yes to the live try and, separately, to the deploy, as always |
| **T7** (later) | plugin-host, ux-designer | **Get it again from TONE3000** for a sound that is missing (section 7.3; the Load flow) | The owner's word |
| **T8** (later) | plugin-host, ux-designer | Lists of ours (Favorites, Downloaded, Created; perhaps trending on the empty card), to requirement 4 | The owner's word |
| **T9** (later) | companion-sync, mobile-app | Phones (section 9) | The owner's word; TONE3000's for (b) |

The interfaces between the parts: the stand-in (qa-tester to plugin-host), section 8.1's table (plugin-host to ux-designer), `amp::Library` as it is plus the optional record (plugin-host to everybody). The page never makes a request and never sees a token.

T0 and T1 can go at once and side by side. T2 needs neither. Nothing before T6 needs the owner's account.

## 13. Not built now

- Lists of TONE3000's packs inside Live Room, search of our own, favouriting from Live Room (search and favouriting are outside the free terms anyway).
- Choosing inside Live Room's own window (section 3.4).
- Older amp sounds (A1) from inside Live Room; the other formats; rooms and reverbs.
- Get it again; anything on phones.
- Playing a pack's demo or trying a sound before it is added. (What Live Room does better: once added, the player hears it at once through their own guitar, in their own mix.)
- Removing a sound from the band's list (not built for any sound yet: Design/07 A5).
- Looking up a hand-added file at TONE3000 by its contents to fill in its maker (their `models/lookup`; outside the free terms as we read them).
- Choosing a tone for the player: out of scope for Live Room.

## 14. Risks

| Risk | What we do |
|---|---|
| TONE3000 changes or withdraws the API or the free terms, or revokes the key | Everything already added keeps working: the files and their records are the band's. The .zip way stays. The control disappears in a build without a key |
| Loopback addresses turn out not to be accepted for our key | Found at the live try, before any deploy. Then section 3.4 |
| A download or a slow site during a rehearsal | Its own low-priority thread, deadlines, nothing of it near the audio thread or the loader (section 5); measured at T6 |
| The demo players on TONE3000's page sound through the Mac's own sound output. If that is the band's interface, whoever is on those outputs hears it, at the Mac's volume, past Live Room's limiter | The same as any web page on that Mac today. `preview=true` is one word to remove: question 7 |
| A pack's picture shows a real maker's name | Section 8.3: the band's own data only, never in git or docs |
| Somebody takes a file's licence to allow more than it does | We show it and link to the pack; we do not paraphrase it |
| A fork of the public repository uses our key | Section 4.4: the key out of git, one registered address |
| A player expects their own account's favourites | Section 4.2: the name signed in is always shown |
| The splash's "has partnered" claims more than is true of a free integration | Question 8 |

## 15. For the owner

**To do (only the owner can):**

1. **Say whether Live Room is, in TONE3000's terms, an independent developer's free product** and not a company's or a paid one. The free, no-sign-off terms depend on it. If Live Room is ever sold, or goes with something sold, an agreement with TONE3000 is needed first.
2. **Make the TONE3000 account and its publishable key** (tone3000.com, Settings, API keys), and register the one redirect address `http://127.0.0.1/callback` on it. **Do not put the secret key anywhere near Live Room**: it is not needed. Not needed before step T6.
3. **Where the publishable key lives:** out of git in a file beside the build (recommended, section 4.4), or checked in so that anybody's build has TONE3000.
4. **A yes to downloading TONE3000's logo files** ("TONE3000 Logos.zip", from tone3000.com/api; its size is not known until it is fetched) into `Assets/tone3000/`. They would be in the public repository, unaltered, as their brand guidelines ask.

**To decide:**

5. **The empty cards name TONE3000 now** (Browse TONE3000 beside Add amp sounds...), which changes the answer of 2026-12-12 that the card names no website. Taken as yes.
6. **Choosing happens in the player's web browser** (recommended first: nothing new inside the app the band plays through), or inside Live Room's own window (easier for a beginner, more to go wrong; a later step either way).
7. **Demo players on TONE3000's page: on** (recommended: choosing blind is worse) **or off.** They play through the Mac's own sound output, not through Live Room.
8. **The splash's words.** TONE3000 recommends "[Your brand] has partnered with TONE3000 ...", and its terms say not to imply a partnership without written approval. Use theirs as given (recommended, since they give them), or ask TONE3000 first; a message to TONE3000 is the owner's to send.
9. **Announcing it.** The logo and link in the README are required. A post or a video is in their guidelines and is the owner's to make or not.
10. **Whose account is on the band's computer:** the owner's own, or one made for the band. Downloads are counted to it and its favourites are what later lists would show.
11. **Phones: at the computer only for now.** Agreed?
12. **Which later steps are wanted, and in what order:** get it again (T7), lists of ours (T8), older amp sounds, phones (T9).
13. **The live try** (T6) needs the owner at the Mac for the email and code, and a yes to start one test copy that talks to the real TONE3000, once. It is the only time anything but the installed app does. Then the deploy needs its own yes, as always.

## 16. Sources, and what was and was not checked

Read on 2026-12-14, through a page reader that summarises (so their sentences quoted here are short, and the exact splash copy was not taken down: the designer reads it at the source):
- tone3000.com/api (the API, the flows, the types, Design Requirements, Commercial terms, Cross-Promotion).
- tone3000.com/api/terms (API Terms of Service).
- github.com/tone-3000/t3k-api (MIT): `README.md`, `juce/README.md`, `juce/Source/T3K/LoopbackServer.cpp` and `Client.cpp`, `web/README.md`, `web/src/tone3000-client.ts` and `types.ts`.

**Not checked: nothing was tried against TONE3000.** To look at in the one live try (T6), each small:
- That a loopback address is accepted with no registration, and still is once one address is registered on the key.
- How long an access token lasts, and whether a visit made while signed in returns without asking again.
- What `images` holds (sizes, file kinds), and where `model_url` and the pictures are served from.
- How A2 sizes are listed (one file holding Full and Lite, or one file for each `size`), and how much of the catalogue shows with `architecture=2`.
- Whether a pack of amp sounds lists its impulse responses among its files when `architecture=2` is sent.
- That `gears=pedal_outboard` and `format=ir` with `gears=cab` narrow as expected, and what the Select page offers for the signed-in person's own library.
- Whether fetching a file counts against the 100 a minute.
- After the deploy, in the installed app: the Keychain wrapper, and no question on screen after the next deploy.
- Safari's and Chrome's behaviour on being sent to `http://127.0.0.1` from an HTTPS page.

Also not done: no reading of TONE3000's general Terms and Privacy Policy beyond what `docs/nam-plan.md` section 9 already records; no legal reading of any licence; nothing measured; no test copy started; nothing in `Source/`, `Assets/` or `Tests/` changed.
