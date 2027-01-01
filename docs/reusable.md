# Reusable pieces in the wapps

- **`sdk/wapp_json.h`**: a growable string (`sb_t`, `sb_puts`, `sb_json`),
  a small JSON reader (`j_get`, `j_str`, `j_num`) and `http_take` for a
  finished `hal_http_request2`. All `static inline`. Lifted out of the AI
  add-on; include it instead of writing another JSON walker.
- **`sdk/wapp_xprs.h`**: the ONLY way a wapp touches a packet (2026-12-08:
  one codec, in the core). `pkt_get(row, key, out, cap)` reads a field of the
  `"packet"` object the host puts on every delivery and history row (the JSON
  form, XPRS.md 4.10, parsed by the core; `m` is the words alone);
  `pkt_put`/`pkt_end` build a packet's JSON form for
  `hal_xprs_send(json, len, id_out, id_cap)` (the core places t:, m:, sig:,
  via:, signs, splits, airs, and writes back the section 5 id) and
  `hal_bot_say`. `jesc` appends JSON-escaped. No libc. A wapp never reads or
  writes wire text: no `" m:"`, no `"t:command f:..."`.
- **Saying a status: `hal_xprs_post` with `"kind":"status"`** (`text`, `r`,
  `edit`, `withdraw`), and a repost as `"react":"repost"`. Status's
  `status_say` is the shape; there is no other status verb.
- **`hal_link_card(url)`**: a link card (title, summary, site, small
  picture) made by the core (`xprs_link_cards_io.dart`, the one maker the
  server edition answers the web chat page with); the answer arrives as
  `link.card.done`. The C page reader it replaced is gone: a wapp that needs
  a page's title asks this, or the `link.card` functionality.
- **Filling a page when it opens (Chat, Status)**: the host runs
  `module_init`, draws the first frame, then sends the page ONE event
  (`wapp_page.dart`). Never wait for a `ready` command: nothing sends it. In
  `module_init` set a pending flag when `hal_ui_attached()`, and at the top of
  `module_handle_event`, before draining core events, do the fill and clear
  the flag (`fill_page` in social/main.c, `catchup_once` in chat/main.c). A
  background engine has no page and nothing pending.
- **`hal_xprs_post` — say anything, in any room, one way** (`say()` in
  `chat/main.c`, the like in `social/main.c`): the wapp names where (`to` a
  callsign, X5 or open group's name, or `scope`) and what (`text`, `r` for a
  reply, `react` like/unlike, `edit`, `withdraw`); the core composes the
  packet. A room kind supplies only its address (`room_where`). Never build a
  `t:message`/`t:reaction` string or write `"+<id> "`/`"+like:"` into the
  words; `chat/tests/native/test_room.c` fails if chat's sources do.
- **`room_for` in `chat/main.c`**: which room a heard packet belongs to, by
  its address -- the same answer for a message, a reaction, a correction and
  a withdrawal.
- **`xgroup_root` / `invite_into` in `chat/main.c`**: a folder's top group,
  and letting somebody into a group and every folder below it the admin
  keeps. Asking to join asks `xgroup_root`, and both a manual invite and a
  yes to a request go through `invite_into`: one request, one answer for the
  whole group (each roster is its own, XPRS.md 10.2). The web page has the
  same pair (`groupRoot`, `acceptGroup` over `groupTreeOf`).
- **`req_prompt` / `req_prompt_first` and `asked_set` / `asked_get` in
  `chat/main.c`**: the one Accept/Decline prompt for a request to join (from
  the member list, on opening the room, when a request lands in the open
  room), and the remembered "I asked to join this group", which makes the
  admin's invitation an automatic join. `room_unread_add` (`room.c`) badges a
  room for something that waits for an answer, like a message would.
- **`blocked_offer` in `chat/main.c`, called from `room_open`**: a room
  that hides something says so when it is opened, with the undo as a chip
  (`ui.prompt`, Unblock / Keep blocked). Every way into a room goes through
  `room_open`, so a state notice belongs there, not in one entry path.
- **`upcase` in `chat/main.c`**: ASCII letters to uppercase in place, for
  callsigns and group names (uppercase on the wire, typed and linked in any
  case). The same loop is open-coded in chat's member search and prompts;
  lift it into the SDK when another wapp needs it.
- **`hal_media_put_bytes`**: bytes a wapp holds (a picture it downloaded)
  into the media store as a token, with the same preview a picked file gets.
  No temporary file needed.
- **`sdk/wapp_ai.h`**: asking the person's AI from any wapp (`ai.chat`).
- **`dv_ver_cmp` in `devices/wire.c`**: orders firmware versions the way
  people mean them (0.10.0 after 0.9.1, 0.6.0-beta.9 before 0.6.0). Lift it
  into the SDK the next time another wapp compares versions.
- **`det_begin` / `det_section` / `det_row` / `det_end` in
  `devices/stations.c`**: a `$type:"details"` field as titled sections of
  label/value rows, leaving out a row with no value instead of printing "?".
  A row before any `det_section` opens an untitled one: the host draws
  nothing for rows outside a section.
  The shape every "what is known about X" screen wants; candidate for the SDK.
- **`store_damaged` / `store_rows_kept` in `devices/stations.c`**: read a
  station's `cmd:zstore` answer for "its flash is full of space nothing it
  keeps accounts for" (the firmware's `idx_lost_space` test) and for its own
  count of what it keeps. A station page that shows a disk reuses them.
- **`ui.callsign.pick` {field, prefix, length}**: any wapp can ask the
  person to choose a callsign. The app opens its one picker
  (`CallsignPickerPage`) and answers with the command `<field>_picked`
  carrying `<field>_call`, and for X1..X4 the secret `<field>_nsec`. For a
  group (X5) the key stays in the core: create with
  `hal_xprs_group_create_as` by the callsign. In a `ui.prompt` whose `cycle`
  offers group callsigns, `"search": "X5"` adds the same picker beside the
  arrows (Chat's new group).
- **`screen_closed`**: the host sends it when the back arrow or the back
  gesture closes a panel. A wapp with nested panels reopens the parent there
  (Devices: WiFi -> Station -> list) instead of adding a Back button.
- **Two wapps in one, `devices/main.c` + `devices.h`**: how Firmwares and
  Things became one wapp without rewriting either. A wapp has one inbox and
  one event queue, so a small shell reads both and hands each command and
  event to the half it belongs to; `dv_sub(who, topic, want)` holds a
  subscription while either half wants it (one half letting go must not
  silence the other); each half writes its list sections with no envelope
  (`st_sections`, `th_sections`) and the shell draws the one list. Reuse the
  shape the next time two wapps merge.
- **Testing one half of a merged wapp, `devices/tests/native/`**: the real
  shell and one real half are linked against a stub of the other half
  (`stub_things.c`, `stub_stations.c`), so each suite keeps its own mock HAL.
- **`devices/wire.c` (`dv_*`)**: the one copy of the no-libc strings, wire
  field reader, small JSON reader, base64 and the 11.9/11.10 command
  builders that Firmwares and Things each carried. Candidate for the SDK.
- **`hal_identity_device`**: this device's own station callsign (its `X3`),
  for a wapp that lists or administers the device it runs on.
- **`sdk/wapp_stations.c` / `.h` (`wst_*`): every XPRS station on a map and
  in a list**, the portal's map (portal/page/chat_page.html `mapStations`,
  `mapPos`, `mapDraw`, `mapList`, `mapChips`) for wapps. Check-in and Mesh
  link it (`MODULE_SRCS += ../sdk/wapp_stations.c`, `-I../sdk`). Pure
  helpers: `wst_pos_square` (a `pos:` with redaction bars placed in the
  MIDDLE of its square, 6.2.1), `wst_pos_parse`, `wst_dist_m`,
  `wst_dist_text`, `wst_xprs_call`, `wst_base_call`, `wst_ago`,
  `wst_tag_name`. The table `places` in the wapp's own store: `wst_init`
  (options: keep stations with no place, how recent is on the map,
  `list_recent` (the list and its counts as recent as the map, a search still
  reaching all), `forget_s` (rows not heard of for that long are deleted), marker
  colour, popup actions, skip/placed/done hooks), `wst_follow` (identities and
  service announcements from anyone), `wst_begin`/`wst_step` (the archive
  walked a few pages a tick, newest first, `since:` an hour before the newest
  held, a whole walk every six hours), `wst_heard` (what this device hears
  now), `wst_named` (what `hal_xprs_names` found), `wst_active_sync`
  (with `active_from_core`: the core's answer of who was active in the last
  24 h, `hal_station_read {"get":"active"}`, as the ONLY thing that makes a
  row recent, so the list, the chips and the pills count what the launcher
  card counts; it also says the network of each row, kept in the column
  `net`, empty for XPRS, and the names of the networks, `wst_net_name`,
  `wst_net_in_reach`; `wst_online_now`/`wst_active_day` give who is heard now
  and how many are in reach). The map: `wst_draw` /
  `wst_draw_f(filter)` (one marker per station, the freshest 1500, with
  `kind` archive/person/station, `tags`, and the actions Visit (every
  station), Message (a key) and Keep my messages here (an archive not yet
  keeping them; `wst_mine` takes `hal_xprs_archivers`' answer, `wst_is_mine`
  asks); the host groups and fans them out), `wst_kinds` (the filter over
  the map, `ui.map.filter`, with counts) and `wst_status`. The list: `wst_filter_t` with `q`, `area` and tags
  (`serve:archive`, `source:solar`, `reach:local`, `placed`, `key`,
  and `kind` "" (everybody a message can get to), "people", "archive",
  "other" (the other stations), "bots" and "net:<network>" (whoever a gateway
  brought in from it): the pills All, People, Archives, Stations, Bots and one
  for each network in reach somebody is on; Telegram and e-mail have no pill
  since Mesh 1.11.31 and are found by search),
  `wst_list`, `wst_count`, `wst_chips` (the tags with their counts, as a
  `$type:"chips"` value), `wst_row`, `wst_row_tags`. Any wapp that maps or
  lists stations uses it; a new kind of station is a new tag, no code.
- **Time in a station's range, from the core** (Check-in, `ci_visit_step` /
  `ci_span` in `checkin/ci.c`, `visits_sample_now` in `main.c`): sample
  the first section of `hal_xprs_stations` (`stations_now`: big buffers, a
  busy LAN lists 40+ rows) on the wapp's tick, take the freshest bearer in
  the core's `direct` map (first-hand: no `via:`, fresh `ts:`; `heard` also
  counts relayed and replayed copies) (`direct_age` in `main.c`, `ci_direct`
  in `ci.c`: Bluetooth, LAN,
  WiFi, ESP-NOW; never LoRa or rns) as when the station was last heard in
  person, and let the pure step open, extend or close a visit
  (gap 10 min, under 2 min is passing by); `ci_span` writes "3 h 20 min",
  "2 d 4 h", "3 wk 2 d". Any wapp that measures presence (a car, a club, a
  family member) reuses both.
- **Follow a station by callsign from a wapp** (Check-in `follow_set`,
  `followed_load`, `is_followed` in `main.c`): `hal_xprs_follow(call,len,on)`
  and `hal_xprs_followed` (a JSON array) are the core's list, so the wapp
  keeps no copy of its own; reload it once per tick or page. The native mock
  (`checkin/tests/native/hal_mock.c`) has both.
- **Tags on records in a zx store** (Check-in `spots.tags`, `mytags`,
  `each_tag`, `ftag_toggle`): a row keeps its tags as ",a,b," so a filter is
  `tags LIKE '%,a,%'` per chosen tag; the chips are every tag with its count
  (`$type:"chips"`), a Tags page lists them with totals. Worth moving to the
  SDK when a second wapp tags things.
- **Where something happened, on a small map** (`$type:"place"`, wapp-interfaces
  §14.0.2): set the field to `{"lat","lon","label"}`; Check-in's `place_set`
  turns a `pos:` into that value. Its `d_begin`/`d_section`/`d_item`/`d_end`
  build a `$type:"details"` value fact by fact, leaving out empty ones;
  `find_event` finds the newest announcement a station made under a title in
  the archive (an event's description, a check-in point's words).
- **A map with its list in a drawer** (`"drawer": true` on the map group, a
  `$type:"people"` field on the same screen, `"search": true` on the screen
  for the search box, a `$type:"chips"` field for filters): the host draws
  the portal's layout, a bottom drawer on a phone and a side panel on a wide
  screen. Mesh's Stations tab is the example; `"drawer-state": "half"` on the
  map group opens it half up each time. The wapp moves it with
  `ui.drawer` {state: peek|half|full}; `ui.map.locate` folds it and takes
  an optional `zoom`.
- **Marker `actions`** (`[{"id":"open","label":"Open"}]` on a
  `ui.map.marker`): buttons in the marker's popup; a press sends
  `marker_action` {id, action}. Mesh: Open and Message on a station, Show
  all N here on a square.
- **`ui.map.status` items with `"on": false`**: a plain label pill on the
  map (a count, a time) that stays off the app bar's channel chips, which
  show only items that are on. Shown on a map with `"chat": false` too
  (top left, under the search box if there is one).

- **`reply_marker_split`** (chat/thread.c): the chat box's reply marker
  `+<4|6|64 hex> ` taken off words, the id kept as the parent; anything
  else ("+1234567 back tomorrow") stays words. Chat calls it in `room_admit`
  (every path into the store) and `emit_msg` (every bubble drawn), so no
  path can show one. Any wapp drawing ChatViewField rows reuses it.
- **Bubble leak check** (chat/tests/native/test_room.c `leak_scan`, app
  test/chat_bubbles_render_test.dart `leak`): after every native chat test
  no `ui.convo.msg` may show a reply or vote marker, `((`/`))`, or wire
  fields; the bubbles are saved to tests/native/bubbles.json and the app
  test draws them through ConversationStore + ChatViewField and reads the
  screen back. A wapp with a conversation view copies the pair.

- **Moderation in rooms that belong to nobody** (Chat, XPRS.md 10.10.3): the
  three closed-group verbs (`hal_xprs_group_moderation`,
  `hal_xprs_group_role_at`, `hal_xprs_group_moderate`) answer for the group
  `"*"`, the public rooms. The core holds the list and the verdict; the wapp
  folds removals in with the code it has for a closed group
  (`room_moderation_sync`), listens to `core.moderation`, and declares
  `"mod":"remove"` on the room's row so the host offers Delete alone. A wapp
  showing other public publications can do the same.

## Bots (apps/bots)

- `hal_bots` / `hal_bot_say` (hal/xprs_wasm_hal.h, permission `bots.run`):
  the only way a wapp speaks under a callsign that is not the person's. The
  core holds the key and applies the gate of XPRS.md 11.4; a wapp listens to
  `xprs.bot` and answers. A new kind of bot behaviour belongs in apps/bots
  (or another wapp using these two verbs), never a second key holder.
- `apps/bots/main.c`: `j_get` (one key of an object, also under `"fields"`,
  strings decoded, built on `wapp_ai__get` / `wapp_ai__str`), `pkt_field`
  (one field of a packet row's `"fields"` pairs), `one_line` (words made
  safe for `m:`), and the pattern "ask `ai.chat`, answer when it replies"
  with a small pending table (`ai_ask` / `ai_answer`).
- `apps/bots/tests/native/test_bots.c`: the smallest stand-in host in the
  tree (bots list, kv, event queue, message queue, what was said). Copy it
  for a new wapp that needs no chat network.

- **An open group's moderators** (Chat, XPRS.md 10.10.4): `ogmods_open`
  shows them from `hal_xprs_group_roster(name)` (each row has `by`, who
  appointed them), `og_under(call, top)` walks a line, and a dismissal reads
  the line BEFORE asking the core, then writes to each of them with
  `hal_xprs_post`. All in `ui.prompt` dialogs (chips, input): no screen of
  its own. `opengroup_open` is the check and the opening of a `#name`.

## A bot's script (sdk/bot.h)

- `sdk/bot.h`: the whole SDK of a scripted bot, header-only, over the HAL:
  `reply`, `result`, `send_to`, `http_get` (answered on `http.done`),
  `ask_ai` (through `wapp_ai.h`), `db_exec` / `db_query` (its own zx
  database), `kv_get` / `kv_set`, `field(row, key)`, `starts`, `append`,
  `number`, `me()`, `owner()`, `watch_groups(fn)` (every post in the
  owner's groups, from `xprs.message`, both the packet shape and the core's
  opened-sealed shape) and `hide_post(p)` (`hal_xprs_group_moderate` kind 2).
  A new helper a script needs goes here, not in a template.
- `bots/tests/native/host_stub.h`: the stand-in host for a script's native
  tests (queues for events and host messages, a counting database, one web
  answer, the last group act); include it after the script.
- `bots/t_*.c`: the templates (hello, echo, web watcher, daily digest, chat,
  spam guard),
  embedded by `bots/tools/embed_template.py`; `tests/native/run.sh`
  compiles each and runs the hello one against a stand-in host.
- Bots wapp: `card(...)` writes one score card; `test_watch(on)` holds a
  subscription only while the Script screen is open.
- Bots wapp: `bot_get` / `bot_set` (main.c) read and write a bot's own
  keys (draft, source, who) through `hal_bots` `get` / `set`: the wapp
  keeps nothing per bot. Core side, `XprsBotArchive` is "a thing is one
  zx file" (`bots/bot_<CALL>.zx`: host KV with the key, a `files` KV, its
  tables); `ArchiveProfileStorage` (core profile/) is a whole file tree
  inside one KV store, and `WappEngine.ownStore` / `refuseSql` run a module
  inside an archive its host owns. Reuse both for anything else meant to
  be carried whole.
- `bots/panels.c` (a panel per score card): `bar_tile` (a stats tile with a
  progress bar, part of a whole), `draw_days` (eight days as bars against
  the busiest), `day_name` ("Sun 29 Nov" from days since 1970, Hinnant's
  civil_from_days, also in chat/xprs.c and files/main.c: a candidate for
  the SDK), `obj_at` (one {..} of a JSON array copied out, so `j_get` reads
  only it), `ints_of` (a JSON array of numbers), `detail_mono`. The pattern
  for any dashboard: tiles with `tap:true`, `<field>_tap` opens a hidden
  screen of its own, Back returns to the page.
- Check-in's score (`checkin/main.c`, 0.12): `tile_in` writes a score card
  (icon, colour, hint, raw extra JSON for `spark` / `progress` / `wide`)
  into any buffer; `ds_begin` / `ds_num` / `ds_time` / `ds_end` give a
  detail screen its own cards (a `stats` field over the list), and a page
  with none sends an empty set so the last page's cards do not stay. The
  first section of a `people` list is the tab it opens on: put the answer
  first, the nudge ("In reach now, not followed", with Follow) last.
  `ci_level` (levels by days at a place, with what the next needs),
  `ci_goal` (streak goals) and `ci_streak` (current and best run from
  distinct day numbers) are pure, in `checkin/ci.c`. `day_name` there is
  the fourth copy (bots, chat, files): it belongs in the SDK.


## Files in a list (apps/collections)

- **`kind_of(name)` in `collections/main.c`**: a file's icon, tile colour
  (`tint`) and word ("Video", "Subtitles", "PDF") from its extension. Rows
  write `icon`+`tint`, subtitle `"<word> · <size>"`; folders `folder`/`amber`
  with `"chevron": true`. Lift it into the SDK when a second wapp lists files.
- **One back arrow in a panel**: after `ui.screen.open`, send
  `ui.nav {back:true,title}`; the arrow then arrives as `nav_back`: go up a
  folder, at the top `ui.screen.close`. No "Up" action, no ".." row.
- **The host's picker (`fs.pick` → `fs.picked {path,name,dir}`)** instead of
  a folder chooser of the wapp's own; a name after it with `ui.prompt`
  `input.value` written in.
- **An info dialog**: `ui.prompt` with `cancel:"Close"` and no `confirm`, so
  it has one button.
- **Devices: `policy_from(s, wire)`** reads the policy keys (owner, use,
  first, serve, room, pos/acc) from an `s:policy` observation or a `cmd:set`
  result alike; **`only_relayed(s, via)`** says when a station is heard only
  through another one (commands to it are refused when relayed, 11.4), so a
  page explains a missing answer instead of waiting five minutes.

## Firmware roads in a wapp (apps/devices, Devices 1.5.0)

`hal_fwup_start` / `hal_fwup_cancel` / `hal_fwup_state` and the `core.fwup`
event: a wapp names the station, the board and the road ("ble" from this
phone, or "carrier" with one of the owner's LoRa stations), and draws the
state the core reports (`send{...}` or `carry{...}`: pieces, airtime spent
and allowed this hour, expected end). Devices' `fw_carriers` (the owner's
boards with a LoRa radio, not the target), `fw_draw` and `on_fwup` are the
pattern; the board a station does not announce is kept per station in kv
`fwb.<call>`.

## Wapp packaging checks (sdk/check_screens.py)

- **`sdk/check_screens.py <wapp dir>`** — fails when a wapp's
  `screens/*.json` give two screens one name (`ui.screen.open` finds the
  first, so the other can never be opened). build-archive.sh runs it before
  compiling; put further static checks of a wapp's files beside it.

## Mentions and group names (chat, XPRS.md 7.5.2, 7.5.3)

- **`mentions_me(body)`** / **`mention_muted(call)`** / **`mention_mute_set`** /
  **`mutes_publish()`** (`chat/room.c`): whether words name this person as 7.5.2 reads
  it, and the callsigns whose mentions do not notify (`ui.chat.mutes`). A mention
  notifies in any room, a silenced one too.
- **`room_suggest(room, q)`** (`chat/room.c`): the composer's completions for an `@` /
  `#` word (`ui.chat.suggest`): the room's recent writers, the person's own chats and
  groups, then `hal_xprs_names`. Another wapp with a chat view answers `<field>_suggest`
  the same way.
- **`wu_upper(in, out, cap)`** / **`wu_group_name(typed, out, cap)`** (`sdk/wapp_utf8.h`,
  2026-12-19): UTF-8 uppercase for the cased scripts (Latin, Greek, Cyrillic, Armenian;
  in place too), and an open group name as 7.3 reads it in any script (`русский` ->
  `РУССКИЙ`, 16 characters, 32 bytes). Any wapp that takes a typed group name or
  compares names a person typed uses these, never an ASCII-only `toupper`. A room file
  name keeps such a name as `_x` + hex per byte (`room_file`).

## A list stated whole is stated only from a read that worked

- **The rule** (`chat/room.c` `room_rail`, `blocked_publish`, `mutes_publish`): a
  message the host takes as the whole list (`ui.rooms.set`, `ui.convo.blocked`,
  `ui.chat.mutes`) is sent only when its query answered (`n >= 0`). A failed read sends
  nothing and the screen keeps what it shows; an empty list sent from a failed read is
  how Chat came up empty. Any wapp stating a list whole does the same.
- **`room_reopen()`** (`chat/room.c`): a store that did not open at start is opened
  again on the next event, and the caller redraws (`room_hydrate`). Event-driven, no
  retry timer.
- **`hal_db_zx_fail(on)`** (`sdk/hal_db_zx.c`): native tests make every open, exec and
  query fail, as a locked profile or a busy store does at the host.
- **signal_word(rssi)** (checkin/main.c): a Bluetooth RSSI as "strong/good/weak signal" for people, instead of dBm. Candidate for the SDK next to wst_ago when a second wapp shows signals.
- **nav_go / nav_show / g_nav stack** (checkin/main.c): levels inside one `ui.screen.open` panel (page → card list → station). Send `{"type":"ui.nav","back":true}` after the screen.open when deeper than one; the host then sends `nav_back` instead of closing, and the wapp pops and redraws. Reuse for any wapp whose panel drills down; collections/files do the same by hand.
- **Blank, not wrongly empty** (checkin home.ui.json `"empty": " "`): a people field shows its empty text before the wapp's first push; leave it blank and have the wapp push its own "nothing here" row once it has read its data.
- **wtr_ago(out, cap, unit, n)** (sdk/wapp_i18n.h, 2026-12-07): "just now / N min ago / N h ago / N d ago" in the person's language from the wapp's own `lang/*.json` keys `ago.just_now`, `ago.min`, `ago.h`, `ago.d` (`{n}` is the number). Used by wst_ago, checkin, bots and xprs; use it for every age line instead of an English literal. Native test mocks need a `hal_i18n_get` stub returning 0 (English fallback).
- **Sections that fold by how a station is reached** (mesh/browse.c `group_of`, `push_list`, 2026-12-07): a people field with `"layout":"headers"`, one section per group with `"collapsed":true|false`; the host folds it and sends `<field>_fold` with `<field>_id` = the section title, which the wapp keeps. Reuse for any grouped list (e.g. people by distance).
- **Open the drawer half way on start**: declare `"drawer-state": "half"` on the map group (mesh 1.11.12). Not `ui.drawer` on `ready`: only HTML pages send `ready`, and a wapp whose engine keeps running is not told when its page opens again.
- **Drawn pictures off** (chat `pics_apply`, 2026-12-07): `{"type":"ui.pictures","drawn":false}` tells the host to draw no generated picture on that page (pictures people set stay). Any wapp may send it; keep the choice in KV and say it again on start.
- **wst_who(out, cap, nick, call)** (sdk/wapp_stations.c): a station as every list shows it, "Archive (X3PTZM)", or the callsign alone when it has no name. Use it for any station title in any wapp instead of `nick[0] ? nick : call`; Check-in's place_name and About title go through it.
- **near_spans / secs_near** (checkin/main.c): time near any station as merged clock spans (visits closed and open), so stations heard together are not counted twice. Reuse for any "time spent" total across several sources.
- **Open the map where it was left** (mesh/browse.c `browse_viewport`, 2026-12-07): keep the host's `setViewport` ("lat,lon,zoom") in KV only when it changed, and say it back as `ui.map.viewport` the first time the map is drawn; fall back to the phone's position, then the screen's default. Reuse for any wapp map.
- **Reading a packet in a wapp**: `pkt_get` on the row's `"packet"` (see
  `sdk/wapp_xprs.h`). The old readers (`al_field`, `dv_field`, `wire_body`)
  cut wires by hand and broke when m:, sig:, via: changed order; they are
  gone.

## A reference anybody can tap: `share_link` / `link_line` / `go_step` (collections/main.c, 2026-12-09)

Things are passed on as an @mention of their callsign (XPRS.md 7.5.2), never
a website address (a domain is only a gateway, and it changes):
`@X6M9Q8` a torrent, `@X6M9Q8/PHOTOS/SATURDAY` a folder,
`@X6M9Q8/PHOTOS/IMG-1-JPG` a file as it changes,
`@X6M9Q8-1F3A9C04B2E7` one version of a file (first 12 hex of its SHA-256;
the share prompt's chip switches between the two). The wapp
never writes or reads one itself: op `reference {id,path}` gives the
reference (checked to lead back), op `resolve {id,ref}` where one leads (core
`collection_ref.dart`, one set of rules for '-', '_', spaces and accents).
Every chat draws it and makes it tappable; the host sends a tap on an
`@X6…` to the wapp whose manifest claims `provides.links: ["/in/x6"]`, as
`{"command":"apply_url","code":"xprs://in/x6…?at=<author>"}`. `link_line`
splits any of those forms into X6, rest and holder; `go_step` asks the core
to resolve, then walks the real folder names one browse answer at a time (no
clock), following an unknown torrent from its author first.
`share_link` offers it with `copy`, a `qr` of the app link, and "Send in a
message" (`hal_xprs_post {to, text, want:3}`: sealed or held for the key).
Copy this for any wapp that shares a thing in a chat.

## Statistics cards with a 14-day sparkline (collections/main.c `tile`)

`ui.stats.set` tiles from a JSON of counters plus a `days` array: `tile()`
writes one card, `size_parts()` splits "3.4 GB" into value and unit, a tile
given the days array and a key gets `wide` and its `spark`. Same contract as
bots' `card_s`; prefer moving both into the sdk if a third wapp needs them.
Third user: homepage's `draw_sections` uses tiles as a pickable,
ordered list (`tap`, `<field>_tap` with `<field>_id`, the chosen one
coloured) with Show/Up/Down actions under it: copy it for any
"choose, order and switch on" list; a `cards` group cannot do this (it
takes the whole screen and only the store's rows).

## Dates and folders as people read them (collections/main.c, 2026-12-09)

`b_date(out, ms, cap)`: "9 Dec 2026" from milliseconds since 1970 (UTC, no
libc time). `folder_text(out, "Photos/Saturday/", cap)`: "Photos / Saturday".
`folder_toggle()` / `folder_chosen()`: a `ui.prompt` toggle "Only the folder
…" and its answer, for any action that can be limited to the folder being
looked at. Move `b_date` into the sdk when a second wapp needs a date.

## A person's page settings as one signed post (homepage/main.c, 2026-12-11)

`parse` / `compose` read and write the `t:blog title:home` words: leading
`sections:` and `recommend:` lines, then Markdown, lines by U+2028 (the
portal's `personHome` reads the same). `ts_now` turns `hal_time_epoch` into
XPRS.md 4.8's `YYYY-MM-DD_hh:mm:ss` with no libc (civil from days); copy it
before writing another. `history(types, limit)` + `row_next` walk
`hal_xprs_history` rows newest first with the SDK's `pkt_get`. The page link
with Copy, QR and Open is one `ui.prompt` (`open_page`).

## A split post read whole: `sdk/wapp_parts.h` (2026-12-12)

`hal_xprs_history` returns a long post (XPRS.md 6.6/7.6) as one row per part.
`wparts_whole(rows, head, text, cap, id)` joins the parts of the post whose
head is `head` and names it by its rebuilt packet (the 7-char id a
withdrawal `r:` uses); it returns 0 for a later part or a post with a hole,
so a list loop just `continue`s. `wparts_id` and `wparts_index` are there for
a wapp that needs the pieces. Header-only; Homepage is the first user, and
Blog and Social lists of long posts should use it instead of showing parts.

## An empty list still says so: `l_end_or` (homepage/main.c)

An inline list with no rows draws nothing, which reads as broken. End the
list with `l_end_or("No rooms yet", icon)`: a dim row only when it is empty.

## One wapp asking another, without starting it on every open (homepage + social, 2026-12-12)

Social provides `people.following` (manifest `provides.functionalities`),
answering `widget.request` with `{"calls":[...]}` before its own command
parse. Each ask starts the provider's engine (a whole wasm instance on the
UI isolate, performance.md 8.40), so the asker keeps the answer in its own
kv and asks only when it is about to be used (Homepage: at Publish with the
section shown, or when it is switched on), never on open. Errors leave the
kept answer standing.

## Never the whole storage by one tap: `wpath_whole_storage` (sdk/wapp_paths.h, 2026-12-13)

A folder picked to share or add is refused when it is the file system's
top, a phone's own storage (`/storage/emulated/0`, `/sdcard`) or a person's
home: everything is in it, private files too. A memory card is allowed.
Any wapp that shares what a picker returns includes `sdk/wapp_paths.h` and
asks `wpath_whole_storage(path)` (Torrents and Homepage do).


## The device's own rooms from any wapp: `station.room` / `station.manage` / `station.share` (homepage/main.c, 2026-12-13)

A wapp makes and changes the rooms of the station on its own device without
any new verb: `{"type":"station.room","action":"create","kind":"chat"|"forum",
"name","visibility"}` (and `rename` with `room`), `{"type":"station.manage",
"room","action":"public"|"private"|"close"}`, moderators with
`{"type":"station.manage","action":"appoint"|"dismiss","member":<call>}`, and
`{"type":"station.share","kind":"gallery"|"music"|"library"}` (the system
file picker and a name dialog; Mesh's station files).
It reads them back with `hal_station_read {"get":"host"}` (its `call` and
`moderators`: `[{call, state: mod|invited}]`) then `{"get":"offers","call"}`
and `{"get":"folders","call","room"}`, and redraws on `core.station`,
subscribed only while on screen.

Homepage's panels are the pattern: Chat is one room called "Chat",
behind one switch (`room_of` finds it, `room_create` makes it); Forum lists
categories (`draw_forums`) with an inline name field, and `draw_mods`.
Row actions go in the row's "⋯" menu (`l_menu` after `l_row`: labelled
entries, never a strip of bare icons); `room_button` + `on_prompt` handle
them.

## Folders on a page are torrents (homepage/main.c, 2026-12-13)

Photos, music and documents are folders with subfolders, kept in the order
the person keeps them on disk. A wapp never files them itself: a folder is
shared as a torrent (`hal_collections` op `create {req, name, folder}`,
answered on `core.collections` `{"ready":req}`, then op `result`), whose
`id` in op `list` is its X6. Homepage keeps which X6s each space shows
(`g_tor`, the home post's `photos:` / `music:` / `documents:` lines),
lists them with what `list` says (`col_of`, `col_sub`) in one people list
of two sections ("On your page", then the person's other own torrents to
add: a people screen shows one list), and opens one in Torrents with
`{"type":"wapp.open","wapp":"collections","view":<X6>}` (Torrents'
`open_view`). The page browses each as its real tree (`torDraw`, back to
the person's page through `tor.back`), files sorted by path as on disk. Copy this for any wapp that puts a
person's folders somewhere.

## A blog in a wapp: list, post, writing panels (homepage/main.c, 2026-12-13)

Homepage's Posts is the pattern for any wapp that publishes writing:

- **Three panels, no tabs.** `Posts` (a menu panel: a `people` list with
  `"toolbar": true`, rows with `chevron`, a New button), `Post` and `Write`
  (`"hidden": true`, opened with `ui.screen.open`; `ui.nav {"back":true}`
  sends the back arrow to the wapp as `nav_back`, which goes up one level).
- **The editor is the host's** `$type:"markdown"` field (app docs/reusable.md),
  the reader the same field with `"readonly": true`. The wapp only moves text.
- **Text helpers** worth copying: `wire_lines` / `wire_unlines` (newlines to
  and from U+2029/U+2028, 4.11 "Lines"), `split_title` (the title as the first
  `# ` line, 18.1), `excerpt` (a row's words without the marks),
  `count_words`, `find_post` (a post by id, its parts joined).
- **Drafts** in the wapp's kv, saved by the field's `apply` action as typing
  pauses and on `nav_back`; one draft, keyed by the post being edited.
- **An edit keeps the slug** so the new text replaces the old (18.1); a new
  title withdraws the old post (`r:<id> remove:blog`). The list shows each
  slug once, newest first, and what was just published before the archive
  lists it (`g_fresh`).

## Bots: sending bytes and drawing pictures

- `http_post(url, headers, body, len, done, ctx)` in `sdk/bot.h`: a POST
  with any bytes (a multipart form, a picture), answered like `http_get`.
  Karma builds a multipart/form-data body with `part` / `mp_field` in
  `bots/karma/karma.c` (copy them for any upload).
- `bots/karma/banner/`: a picture drawn in a script with no font engine.
  `gen_assets.py` rasterises the glyphs of a TTF at build time into a C
  table (alpha masks, offsets, 1/64 px advances, Pillow's own layout) and
  embeds PNG backgrounds; `banner.c` wraps UTF-8 text, blends the glyphs
  and encodes a JPEG with vendored stb (`stb_impl.c`, built with `-w`).
  Reuse it for any bot that answers with an image.
- A call into a script has a budget: work that may come twice in one
  reply (two pictures) goes in a queue drained one per answer
  (`pump` / `photo_sent` in karma.c), never two in one call.
- `field(row, key)` reads both row shapes: a `"packet"` object (posts) and
  the `"fields"` pairs the core hands a bot for its own messages and
  commands (`cmd`, `arg`, `m`). Before 2026-12-21 it read only the first,
  so `on_command` saw no command word.
- `bridge_offer` in `bots/karma/bridge.h`: a command a gateway bot takes
  from the app of a person on the other network, checked there before it
  acts (Telegram `getChatMember` for the account linked with the sender).
  `cmd:ztopic arg:TG<group>H<topic> m:<title>`: a topic the bot could not
  list itself gets its folder. The same list also comes on Telegram, in
  her private chat (`/ztopics <chat>` then `<topic> <name>` a line), where
  Telegram names the sender and no XPRS link is needed. Both wait in the
  `offered` table until `offer_check` hears the account is in the group.
  Reuse the shape (keep, check, act on the answer) for anything a bot must
  learn from a person's account.
- Fetching a Telegram message by number as a bot (`bridge_sync`,
  `fetch_next` in `bots/karma/bridge.h`): `forwardMessage` into a private
  channel the bot's owner gave it (KV `vault`), read the returned
  `forward_origin` and words, delete the copy. A bot cannot read history,
  but this hands back what Telegram holds, never what an asker claims.
  Paced to 15 a minute. `bridge_words` gives a message's words with its
  caption and media said as the app says them (`[photo]`, `[file]`).
- `bridge_unsent` / `bridge_resend` in the same file: what a remote API did
  not take is kept with what is needed to say it again, retried each
  minute, five times at most, dropped on a 400.
- `bots/karma/lang/<code>.json` + `gen_lang.py`: a script's words per
  language as a C table, English the fallback, picked from the language
  the other side names.
- `bot_turn()` in `sdk/bot.h` changes with every call the host makes into a
  script. A script with heavy steps does one per turn (Karma: `heavy_free` /
  `heavy_take`, `warm` decodes a blank card ahead when a turn is free).
  Measured on the server: a 576 x 736 JPEG about 130M instructions, a PNG
  decode about 75-115M, of the 200M a call may use.
- `bots/karma/games.h`: the context a conversation is in (`ctx_set` /
  `ctx_get` / `ctx_end` / `ctx_expire`, one row per person in the
  script's own table). While someone is in an app, their lines go to it
  first; a command ends it. A new game or chat mode in a bot is one more
  app there: start, take a line, end. `talk_t` answers the same way on
  Telegram (with a keyboard) and on XPRS (words), and `fill_ab` fills
  `{a}`/`{b}` numbers into a translated line.

- **A statement test by plan** (Chat, `tests/native/test_room.c`
  `whole_room_reads`, `db.c` `db_on_sql` and `db_calls`): the wapp's two
  database doors count every statement and hand it to a listener; the test
  asks zx `EXPLAIN QUERY PLAN` for each and fails on a bare `SCAN` or a
  temporary tree. Any wapp with a table that grows takes the same three
  pieces instead of timing statements on a small file.
- **A page read by index range with ties** (Chat, `room.c`
  `emit_newest_first`, `room_older`, `room_around`): `ORDER BY ts, seq` with
  an index on `(ts, seq)`, the page read `PAGE_TIES` rows wider and the rows
  at the key's own second stepped over in C. An OR keyset is a scan in zx.
- **A schema number per file** (Chat, `db.c` `db_room_current`,
  `db_room_mark`): one read says a file is current; the CREATE and ALTER
  statements run once per file per `ROOM_SCHEMA`.

### Comparing many rows with a table: keep the compared values in memory (sdk/wapp_stations.c)

A pass that asks a table for each row to learn that nothing changed is a
statement per row, at every pass (Mesh: 4,861 statements a minute on a
phone). `wapp_stations.c` keeps the values its passes compare (reach, heard
time, activity time, whether the row exists) in a sorted array by callsign:
read once in pages of 200 by key (`memo_seed`), kept in step by the one
reader and the one writer of a row (`row_read`, `row_write`), dropped when a
bulk DELETE runs. A pass with nothing new sends no statement; what did
change is one commit (`wst_batch(1)` ... `wst_batch(0)`). Schema checks run
only when one cheap read says the table is not in today's shape.
`wst_db_calls()` lets a test count statements (mesh `test_mesh.c`, the last
block). `tests/native/run.sh` needs `DART=<sdk>/bin/dart` when dart is not
on PATH, or the zx bridge does not start and the store checks fail.

### Storycraft: a game as one text file (games/story.c, games/docs/storycraft.md)

`games/story.c` plays a Markdown script (scenes, choices, random lines, items,
opponents, fight actions) and knows nothing of the HAL: text in, lines out
through a function, the character kept as a short text. Its statement language
(`Gold += 5`, `if Level > 3: say ...`, `go #scene-x`) only calculates with whole
numbers, so a script from a stranger is safe to run. Reuse it for anything a
person steps through by numbered choices: a tutorial, a quiz, a setup guide.
`tools/embed.py` turns `stories/*.md` into `stories.h`; `tests/native/run.sh`
loads a script and lets players pick at random under the address sanitizer.
A whole line that is a command by its form (`2`) is declared with `"bare"` in
`screens/terminal.ui.json` (wapps.md 6.1).
A scene may ask for a number instead of a choice (`## Ask: Bet 0 to Coins`), and
text holds `{N: one|two|three}` (a word by its number) and `{"#" * N}` (a bar, a
track). `# Players` with `If` and `Top` is a ready score board with places.
Other players: `story_shared(get, put)` + `story_clock` give a story the roll
of players, attacks on one who is away, word left for them (`tell`), `news`
and talk (`say`); the wapp keeps these under `all/<story>/` keys, which a
station shares among all visitors of a wapp (wapps.md).
A `# Player` drawing and an opponent drawing (its own or a shared `# Art:`) are
shown side by side at the start of a fight, by the width the terminal reports
(`cli_t.cols`, sdk/wapp_cli.h).
`tools/play.sh story.md [save]` plays a script in a plain terminal on the
writer's own computer (`tools/play.c`): reuse it to try any script before it
is built into a wapp.
Ready parts for a game with other players (2026-12-31), none of them tied to
Dragon: a bonus that ends by itself (`boon Attack 7 3`, `boons(Attack)` for a
cap), a thing nobody can take, sell or be handed (`- Bound: 1`), a count behind
every name wherever it is printed (`- Star:` in `# Players`, the colour changes
every ten) with stronger opponents for it (`- Harder:`), "each of them once a
day" (`meet`, `T.Met`), a book of the last twenty things that happened to a
player, also written by others while they were away (`note`, `tell note`,
`## Book:`), and beginning again while a few values stay (`renew A, B`).
A story that unlocks by level is a counter and a gate: one kept value for the
step (`Saga`), the level it needs worked out from it, one scene that sends to
the step (`# Scene: saga` in `stories/dragon.md`); a test plays fifty days at
one level and checks the counter stopped where it should
(`tests/native/test_story.c`, "what a level opens").
A shop that says what is worn: `worn(weapon)` / `worn(knife)` in a formula,
`{Worn.weapon}` and `{Worn.weapon.Gives}` in a text (`worn_at` in `story.c`);
the list marks the worn item with `{1 + worn(knife): 80 gold|you have it}`.
Any story with a shop uses these, none works it out from its own values.
A year of days as a picture (2027-01-01): `mark 1` in a story and `## Year:`
(`year_mark`, `year_show` in `story.c`) keep one character for each of 371 days and
draw weeks as columns in the width of the terminal, two places for a week until the
marks go back further. `day_date` is days since 1970 as day, month and year, without a
library, and `{date Day}` is the same in a text. Reuse both for any habit or presence:
a check-in, a bot, a station.

## A game or exchange with the people around (games/nearby.c, nearby_ui.c)

Rounds as XPRS polls: the question is a `t:poll`, an answer a `t:reaction`
with `vote:`, the outcome a signed `t:message` with `r:`, all `scope:local` to
an open group. `nearby.c` has the rules without HAL (one host, lost packets
harmless, two tables become one, old packets ignored) and `tests/native/
test_nearby.c` a simulated room with lost, late and repeated packets.
`nearby_ui.c` has the packets, the time stamp and the page. While an exchange
is on the page a wapp sends `{"type":"page.live","on":true}`: the host keeps
the radio attentive until the page is left (app `lib/services/live_radio.dart`).

## Pictures as coloured letters: `games/tools/art/letters.py`, `cli_print_ink` (2026-12-25)

Pictures for a terminal are drawn by hand in a text file with colours
(`games/tools/art/dragon.txt`), with half a picture for what is symmetric;
`letters.read()` gives the signs and the colour of each, `make.py` writes the
`.art` file of the game. A conversion from a photograph was tried and looked like
noise: outlines with `/ \ | _ - . '` and a nearly empty inside are what works.
`ink.py` draws shapes with light on them for a phone page (blobs, tapered
strokes, glows, bright edges). Never wider than 40 signs, ASCII only.

`cli_print_ink(line, ink)` (`sdk/wapp_cli.h`) prints a line in colours in the
terminal, two hex digits a character; ask `cli_t.colors` first, and
`cli_t.cols` / `rows` for the size.

## One key without Enter in a terminal: `cli_next_key`, `cli_next_line` (2026-12-25)

A wapp that is used step by step says after each answer what the next key does:
`cli_next_key("123l", "choose", "Your choice: ", bye)` sends the key pressed as
the next `cli.run` of `choose`; `cli_next_line(label, command, bye)` waits for a
line with Enter (an amount, words). Said again in each answer; when it is not,
the command line is back. 0, q and Ctrl-C always leave, and `bye` is said then.
Games uses it (`games/main.c`, `next()`).

## A page that is played by tapping: `scene.h`, `game_ui.c` (games, 2026-12-25)

`games/scene.h` / `scene.c` build the value of a `$type:"scene"` field block by
block (`sc_begin`, `sc_block`, `sc_item`, `sc_dock`, `sc_show`): tiles, words with
a tone, health bars, playing cards, a race, a number picker without a keyboard,
buttons that stay at the bottom. `sc_show` sends nothing when nothing moved. Use it
for any wapp a person steps through (a tutorial, a quiz, a setup guide), never a log
with a box to type numbers in. `game_ui.c` draws every Storycraft story with it:
`story_viewer()` hands over the parts of a scene instead of lines of text, and a
story adds what is special with `## View:` and `# Screen` (games/docs/storycraft.md).
`tests/native/test_ui.c` plays the whole wapp by taps with a mock HAL and can keep
every page; `app/tool/scratch/scene_shots_test.dart` turns those pages into
pictures in seconds, without building the app: look at them before anybody else does.

**The same pages for somebody who plays through a station** (2027-01-01): with
`"scenes": true` in the `terminal` field of the screen and in `terminal.ui.json`
(wapps.md 6.1), `cli_t.scenes` says that the person has buttons. Build the page as
before and end it with `sc_send(back, again)` instead of `sc_show`: `back` is the line
the back button stands for, `again` the line that leads here after a lost session.
`sc_bar()` begins the row that is always at the bottom (character, back, leave). The
`id` of a choice is the line a terminal would get, so one set of rules serves both;
no button shows its number. `gui_page()` in `game_ui.c` is the example. A story says
what its character page shows with `pair` lines (games/docs/storycraft.md).
