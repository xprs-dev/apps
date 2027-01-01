# XPRS Wapp Specification
## Package Format, HAL, and UI Language Reference
**Version 0.8**

---

## 1. Overview

A **wapp** is a self-contained application package that runs identically on ESP32 (Wasm3), Android/Desktop Flutter (Wasmer), CLI (Wasmer), and web browsers. Business logic lives in a single compiled WebAssembly binary. User interfaces are declared in `.ui.json` files using the GeoUI JSON schema — a renderer-agnostic description of screens, fields, actions, and reactive behaviours that each host platform translates into its own native widgets. Because GeoUI uses plain JSON, any language's built-in JSON decoder can read the files (Dart `jsonDecode`, C `cJSON`, Python `json.load`, JS `JSON.parse`).

```
┌─────────────────────────────────────────────────────┐
│                  myapp.wapp (zip)                    │
│                                                      │
│  app.wasm          ← business logic (required)       │
│  manifest.json     ← metadata, deps, permissions     │
│  screens/          ← UI definitions (.ui.json)       │
│    home.ui.json                                      │
│    settings.ui.json                                  │
│    chat.ui.json                                      │
│  media/            ← all assets (default root)       │
│    icons/                                            │
│      send.svg                                        │
│      lock.svg                                        │
│    images/                                           │
│      banner.png                                      │
│      logo.png                                        │
│    audio/                                            │
│      notification.wav                                │
└─────────────────────────────────────────────────────┘
```

The WASM binary is the single source of truth for logic. The `.ui.json` files are data — they can be updated, propagated over the mesh, and rendered by any conforming host without recompiling `app.wasm`.

---

## 2. Package Format — `.wapp`

A `.wapp` file is a standard ZIP archive with the following layout:

```
app.wasm              ← required, must be at archive root
manifest.json         ← required, must be at archive root
screens/              ← required if the app has a UI
  *.ui.json
media/                ← optional, all assets live here
  icons/              ← SVG preferred, PNG acceptable
  images/
  audio/
  fonts/
```

### Rules

- `app.wasm` **must** be at the archive root. No subdirectory.
- `manifest.json` **must** be at the archive root.
- `.ui.json` files **must** live inside `screens/`.
- Media assets **must** live inside `media/`. Subdirectory structure is free-form; the renderer searches recursively.
- Paths in `.ui.json` files reference assets relative to `media/` using function-call syntax: `{"$fn":"media","args":["send.svg"]}` or `{"$fn":"media","args":["icons/send.svg"]}`.
- The archive **must not** contain symlinks, absolute paths, or path traversal (`..`).
- Total uncompressed size on ESP32 is constrained by available flash (~900KB after firmware + OTA + NVS). Individual `.wasm` targets 2–10KB; full packages including media should stay under 512KB for reliable mesh propagation.

### manifest.json

```json
{
  "id":              "chat.XPRS.messenger",
  "version":         "1.0.0",
  "kind":            "app",
  "title":           "Messenger",
  "description":     "Offline mesh chat with NOSTR signing.",
  "summary":         "End-to-end encrypted messaging over BLE, WiFi Direct, and APRS.\nWorks without any internet connection.",
  "icon":            "media/icons/app-icon.svg",
  "screenshots":     ["media/images/screen-home.png", "media/images/screen-settings.png"],
  "tags":            ["messaging", "radio", "mesh"],
  "entry_ui":        "screens/home.ui.json",
  "tick_interval_ms": 2000,
  "permissions":     ["microphone", "network", "storage", "ble", "radio"],
  "provides": {
    "functions": [],
    "events":    ["message.received", "node.seen"],
    "variables": ["my.nickname", "my.callsign"]
  },
  "requires": {
    "hal":       ["kv", "log", "http", "ble"],
    "events":    [],
    "libraries": [],
    "variables": []
  }
}
```

| Field | Type | Required | Description |
|---|---|---|---|
| `id` | string | yes | Reverse-domain identifier |
| `version` | string | yes | Semantic version |
| `kind` | string | yes | `"app"` or `"library"` |
| `title` | string | yes | Short launcher label, 1–3 words (e.g. `"Wapp Store"`). Shown on the home grid and AppBar. |
| `description` | string | yes | One-line explanation used in list views (catalog rows, "Open with…" picker, file-handler subtitles). |
| `summary` | string | no | Paragraph-long explanation for detail / about views. Markdown ok. |
| `icon` | string | no | Path within archive to icon (SVG preferred) |
| `screenshots` | string[] | no | Paths within archive to screenshots |
| `tags` | string[] | no | Category tags for discovery |
| `entry_ui` | string | no | First `.ui.json` file to display on launch |
| `tick_interval_ms` | int\|null | no | WASM tick rate; null for libraries |
| `permissions` | string[] | no | Declared capabilities the host must grant |
| `provides` | object | no | Events, functions, variables this wapp exports |
| `requires` | object | no | HAL features, libraries, and variables needed |

---

## 3. UI Language — GeoUI (.ui.json files)

GeoUI uses plain JSON to describe user interfaces. It is:

- **Standard JSON.** Any language's built-in JSON decoder can read the files — no custom parser needed.
- **Not a stylesheet.** It describes interactive menus and screens, not visual presentation.
- **Renderer-agnostic.** Each host translates GeoUI primitives into its own native widgets.
- **Trivially parseable on ESP32.** `cJSON` handles it; ~30 lines of C to walk blocks.

### 3.1 JSON Schema

Every `.ui.json` file is a **JSON array** of block objects at the root.

**Block structure:**

```json
{
  "$": "keyword",
  "name": "optional name",
  "$type": "optional block type",
  "children": [ ... ],
  "anyDecl": "value"
}
```

| Key | Type | Description |
|---|---|---|
| `$` | string | Block keyword (`screen`, `group`, `field`, `action`, etc.) |
| `name` | string | Optional block name |
| `$type` | string | Optional block type (e.g. `"float"` on a field). Uses `$` prefix to avoid collision with `type` declarations in result blocks. |
| `children` | array | Nested blocks (omit when empty) |
| *(other keys)* | any | Declarations — values are strings, numbers, booleans, arrays, or function calls |

**Function calls** use `{"$fn": "name", "args": [...]}`:

```json
{ "$fn": "field", "args": ["command"] }
{ "$fn": "response", "args": ["error"] }
{ "$fn": "media", "args": ["send.svg"] }
```

### 3.2 Structure

```json
[{
  "$": "app",
  "name": "Label",
  "version": 0.8,
  "base-url": "/api",
  "tip": "...",
  "children": [
    {
      "$": "icons",
      "children": [
        { "$": "set", "name": "file", "for": ["web", "lvgl", "email"] },
        { "$": "set", "name": "emoji", "for": ["web", "cli", "email", "lvgl"] },
        { "$": "set", "name": "text", "for": ["cli", "email"] }
      ]
    },
    { "$": "screen", "name": "Name", "children": [ ] },
    { "$": "screen", "name": "Name", "children": [ ] }
  ]
}]
```

A `.ui.json` file may contain a single `app` block (full definition) or one or more bare `screen` blocks (screen-only file, referenced from a parent app). The `entry_ui` in `manifest.json` points to the app-level file; additional screens may be split into separate `.ui.json` files and included:

```json
{ "$": "include", "name": "screens/settings.ui.json" }
{ "$": "include", "name": "screens/chat.ui.json" }
```

### 3.3 Field Types

| Type | CLI form | Web widget | LVGL widget | Description |
|---|---|---|---|---|
| `string` | `--name value` | `<input type=text>` | `lv_textarea` | Single-line text |
| `text` | `--body "..."` | `<textarea>` | `lv_textarea` multiline | Multi-line text |
| `bool` | `--private` (flag) | `<input type=checkbox>` | `lv_switch` | True/false toggle |
| `int` | `--count 5` | `<input type=number>` | `lv_spinbox` | Integer |
| `float` | `--freq 144.800` | `<input type=number step=any>` | `lv_spinbox` | Decimal |
| `enum` | `--mode [a\|b\|c]` | `<select>` | `lv_roller` | Predefined options |
| `image` | `--avatar path` | file picker | `lv_img` upload | Image file |
| `file` | `--attach path` | file picker | file icon | Binary attachment |
| `scene` | none | the page of a game | none | A whole page played by tapping: pictures, words, cards, a race, a number picker, choices (app `lib/wapp/geoui/widgets/scene_field.dart` lists the blocks; `games/scene.h` builds them in C). Fills the screen. A tap sends `<field>_tap` with `<field>_id` and `<field>_n` |
| `terminal` | none (it is the terminal) | the text screen | none | The text screen of this wapp played on the main station, as a terminal there shows it (see below) |
| `station` | none | a list with one choice | none | Where the `terminal` field named in `"for"` is played: the main station, the stations the person added, and a way to add one. The host draws it and the core keeps the choice, for this wapp alone; what is open moves there at once. The wapp writes nothing for it: put the field on a screen of its own with `"menu": true`, as Games does |
| `secret` | `--pass value` | `<input type=password>` | `lv_textarea` password mode | A password or a private key: obscured, never stored |

**`enum` options are `option` CHILDREN, never an `options` array.** The
renderer reads `field.childrenOf('option')`, and a field whose choices are an
`"options": [{value, label}]` array has no children — so it draws as a bare
label with no control at all, no error anywhere. Each option is
`{"$": "option", "name": "<value>", "label": "<what a person reads>"}`, and
`name` is the value the wapp is sent.

**A `secret` is handed over and forgotten.** Its value reaches the wapp in
the `fields` of the one action that uses it, like any field, and the host
writes it nowhere: not the wapp's KV (other fields are mirrored there on
every keystroke), not the saved field values a headless run reads, and it is
not restored on the next open. The keyboard is told not to suggest or learn
it, there is no copy button, and an eye shows it on request. The wapp's half
of the bargain is to use it at once (seal it with `hal_encrypt`, say), clear
its own buffer, and send `ui.field.set` with `""` to empty the box. The
Devices wapp does exactly that with a WiFi password and an nsec.

**A `terminal` field is the wapp played on the main station.** The host
visits the main station (Settings names it; hub1, the station behind
xprs.chat, by default), or the one the person chose for this wapp (a `station`
field), over the connection the device already has, proves
the key of the person by signature, and shows what the shell of that station
writes for this wapp alone (6.1: its folder, its commands, its bare keys) in
a fixed-width font: the same text and the same keys as over SSH, typed on the keyboard
of the device (a box under the text raises it; every key goes as typed). What
the wapp keeps per person there (`hal_kv`) and what all its visitors share
(`all/...`) are the ones SSH opens, so a character and a board are the same
from a terminal and from a phone. The private key never leaves the device.
The wapp writes nothing for it: it declares the field, and its text mode is
what runs. The field takes the whole screen; put it alone on one.

**With `"scenes": true` it is played with pictures and buttons.** The same
session, character and keys, and nothing to type: where a terminal would get
lines, the wapp on the station answers with a page (the value of a `scene`
field), and the app draws it with the pictures of the wapp installed on the
device. The `id` of what is tapped goes up as the line a person at a terminal
would type. The wapp says `"scenes": true` in its `terminal.ui.json` too, and
6.1 has the rest. A station that is older answers with text, and the text is
shown. The first user is Games (`screens/home.ui.json`).

**A field or an action can be hidden by the wapp.** Setting `<name>__hidden`
to `true` with `ui.field.set` leaves that field or button off the screen
until it is set to `false`, the way `<name>__readonly` disables a field.
What a screen offers then follows the state it shows: the Devices station
screen shows Claim only while nobody owns the station, and WiFi, Name and
Identity only once it is yours. A run of actions that are all hidden takes
no space at all.

**An action's `icon` is drawn on its button** when it is a name the resolver
knows (3.4); an unknown name is left off rather than drawn as the hamburger.

### 3.4 Icon Resolution

Every icon block lists renderers from most specific to most generic. The renderer picks the first entry it supports:

```
icon {
  file:  media(send.svg);    /* web, LVGL, email — from media/ folder */
  emoji: 📤;                 /* universal fallback */
  text:  [send];             /* CLI, plain email — last resort */
}
```

**A screen's `"icon"` is a NAME, and an unknown one is silent.** Screen and tab
icons resolve through `geoUiResolveIcon` in the Flutter host, which is a fixed
switch: a name it does not carry falls back to `Icons.menu`. The Archive
shipped with `inventory_2`, `hub` and `cloud_upload` and wore the hamburger on
three of its four tabs, which reads as a wapp with duplicate tabs rather than
as a typo. Use a name the resolver has, or add it there — there is no warning
either way. Since 2026-09-12 the switch also has `wifi`, `key`, `memory`,
`monitor_heart`, `developer_board`, `how_to_reg`, `power`, `label`,
`schedule`, `bug_report`, `router` and `history`.

### 3.5 Image Sources

| Source | Syntax | Use |
|---|---|---|
| Bundled asset | `media(filename)` | Logo, banner, static art |
| API response | `response(field)` | Dynamic avatars in lists |
| Generated — QR | `qr(value)` | Key export, identity share |
| Generated — initials | `initials(expr)` | Avatar fallback |
| Generated — map | `map(lat, lon)` | GPS position display |

Generated images fall back to text on renderers that cannot produce them: `qr()` prints the URI, `initials()` prints the name, `map()` prints coordinates.

### 3.6 Image Roles

| Role | Web | LVGL | CLI | Email |
|---|---|---|---|---|
| `banner` | full-width header | top strip | skipped | header image |
| `avatar` | circle crop | circle mask | initials | inline attachment |
| `logo` | `<img>` in nav | `lv_img` top-left | skipped | email header |
| `inline` | flows with content | `lv_img` in card | skipped | inline CID |
| `attachment` | download link | file icon | path printed | attached file |

---

## 4. Complete .ui.json Syntax Reference

### 4.1 Screens, Groups, Fields

```json
[{
  "$": "screen",
  "name": "Home",
  "tip": "Compose and send a message over the available transport.",
  "children": [
    {
      "$": "image",
      "source": { "$fn": "media", "args": ["home-banner.png"] },
      "alt": "Mesh network",
      "size": "medium",
      "role": "banner"
    },
    {
      "$": "group",
      "name": "Identity",
      "tip": "Who you are on the mesh. Shared with peers on transmit.",
      "children": [
        {
          "$": "field", "name": "nickname", "$type": "string",
          "label": "Nickname", "default": "",
          "tip": "Your human-readable name. Does not need to be unique.",
          "hint": "e.g. Ritu",
          "children": [{
            "$": "icon",
            "file": { "$fn": "media", "args": ["person.svg"] },
            "emoji": "\ud83d\udc64", "text": "[user]"
          }]
        },
        {
          "$": "field", "name": "callsign", "$type": "string",
          "label": "Callsign", "default": "",
          "tip": "Amateur radio callsign. Used in APRS frames.",
          "hint": "e.g. CT1ABC",
          "validate": { "$fn": "regex", "args": ["[A-Z0-9]{3,8}"] }
        },
        {
          "$": "field", "name": "private", "$type": "bool",
          "label": "Private mode", "default": false,
          "tip": "Omits your identity from unencrypted broadcast frames.",
          "children": [{
            "$": "icon",
            "file": { "$fn": "media", "args": ["lock.svg"] },
            "emoji": "\ud83d\udd12", "text": "[lock]"
          }]
        },
        {
          "$": "field", "name": "avatar", "$type": "image",
          "label": "Avatar",
          "tip": "Profile image shared with peers over NOSTR.",
          "accept": ["jpg", "png", "webp"],
          "max-size": "64kb", "role": "avatar",
          "fallback": { "$fn": "initials", "args": [{ "$fn": "field", "args": ["nickname"] }] }
        }
      ]
    },
    {
      "$": "group",
      "name": "Compose",
      "children": [
        {
          "$": "field", "name": "body", "$type": "text",
          "label": "Message", "required": true,
          "tip": "Free-form message. Signed with your NOSTR key before sending.",
          "hint": "Keep under 256 chars for reliable radio transport.",
          "children": [{
            "$": "bind", "name": "char-counter",
            "source": { "$fn": "local", "args": [{ "$fn": "length", "args": [{ "$fn": "field", "args": ["body"] }] }] },
            "target": { "$fn": "label", "args": ["char-counter"] },
            "format": "{value}/256",
            "level": { "$fn": "if", "args": ["value > 240", "warning", "normal"] }
          }]
        },
        { "$": "label", "name": "char-counter", "text": "0/256", "style": "meta" },
        {
          "$": "field", "name": "channel", "$type": "enum",
          "label": "Transport", "default": "mesh",
          "tip": "Which physical layer carries your message.",
          "hint": "Mesh=local,  Radio=100km,  NOSTR=store-and-forward.",
          "children": [
            {
              "$": "option", "name": "mesh",
              "label": "Mesh (BLE / WiFi)",
              "tip": "Short-range. BLE beacons and WiFi Direct. No license needed.",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["mesh.svg"] }, "emoji": "\ud83d\udce1", "text": "[mesh]" }]
            },
            {
              "$": "option", "name": "radio",
              "label": "Radio (APRS)",
              "tip": "Medium-range ~100km. Requires amateur radio license.",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["radio.svg"] }, "emoji": "\ud83d\udcfb", "text": "[radio]" }]
            },
            {
              "$": "option", "name": "nostr",
              "label": "NOSTR Relay",
              "tip": "Store-and-forward. Syncs when a relay is reachable.",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["nostr.svg"] }, "emoji": "\u26a1", "text": "[nostr]" }]
            }
          ]
        },
        {
          "$": "field", "name": "attachment", "$type": "file",
          "label": "Attachment",
          "tip": "Optional file sent alongside the message.",
          "accept": ["jpg", "png", "pdf"],
          "max-size": "512kb", "required": false,
          "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["attach.svg"] }, "emoji": "\ud83d\udcce", "text": "[attach]" }]
        }
      ]
    }
  ]
}]
```

### 4.2 Actions with API Binding

Actions connect directly to `app.wasm` via the module's internal HTTP API. The `endpoint` path is relative to `base-url`.

```json
{
  "$": "action", "name": "send",
  "label": "Send",
  "style": "primary",
  "confirm": false,
  "tip": "Sign and transmit on the selected transport.",
  "children": [
    {
      "$": "icon",
      "file": { "$fn": "media", "args": ["send.svg"] },
      "emoji": "\ud83d\udce4", "text": "[send]"
    },
    {
      "$": "request",
      "method": "POST",
      "endpoint": "/send",
      "children": [{
        "$": "body",
        "nickname": { "$fn": "field", "args": ["nickname"] },
        "private": { "$fn": "field", "args": ["private"] },
        "message": { "$fn": "field", "args": ["body"] },
        "channel": { "$fn": "field", "args": ["channel"] },
        "attachment": { "$fn": "field", "args": ["attachment"] }
      }]
    },
    {
      "$": "result",
      "children": [
        { "$": "200", "type": "toast", "message": { "$fn": "response", "args": ["status_message"] }, "level": "success", "then": "clear-form" },
        { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
        { "$": "5xx", "type": "toast", "message": "Server error. Try again.", "level": "error" }
      ]
    }
  ]
}
```

A purely local action (no request block):

```json
{
  "$": "action", "name": "clear",
  "label": "Clear",
  "style": "danger",
  "tip": "Discard all fields and reset to defaults.",
  "confirm": true,
  "confirm-label": "Clear everything?",
  "children": [{
    "$": "icon",
    "file": { "$fn": "media", "args": ["trash.svg"] },
    "emoji": "\ud83d\uddd1\ufe0f", "text": "[del]"
  }]
}
```

### 4.3 Result Status Codes

Every `result` block contains one or more **status matchers** as child blocks. Matchers are tested top to bottom; the first match wins.

```json
{
  "$": "result",
  "children": [
    { "$": "optimistic" },
    { "$": "200" },
    { "$": "201" },
    { "$": "404" },
    { "$": "4xx" },
    { "$": "5xx" },
    { "$": "*" }
  ]
}
```

**Supported matcher forms:**

| Matcher (`$`) | Matches |
|---|---|
| `200` | Exactly HTTP 200 |
| `201` | Exactly HTTP 201 |
| `404` | Exactly HTTP 404 |
| `2xx` | Any 200–299 |
| `4xx` | Any 400–499 |
| `5xx` | Any 500–599 |
| `*` | Any code not matched above |

On renderers with no HTTP (pure local actions), the wapp runtime returns `200` on success and `500` on failure, so matchers still work.

---

### 4.4 Result Handler Types

**`toast`** — ephemeral notification

```json
{
  "$": "200",
  "type": "toast",
  "message": { "$fn": "response", "args": ["status_message"] },
  "level": "success",
  "then": "clear-form"
}
```

**`inline`** — rendered beneath the button

```json
{
  "$": "200",
  "type": "inline",
  "title": "Your export key",
  "display": { "$fn": "qr", "args": [{ "$fn": "response", "args": ["bunker_uri"] }] },
  "children": [{
    "$": "display",
    "size": "large",
    "alt": "NOSTR bunker URI QR code",
    "fallback": { "$fn": "text", "args": [{ "$fn": "response", "args": ["bunker_uri"] }] }
  }]
}
```

**`field`** — write a response value back into a named field

```json
{
  "$": "200",
  "type": "field",
  "write": "pubkey <- response(npub)",
  "then": "toast(\"New keypair generated.\")"
}
```

**`mutation`** — modify a live list without full re-render

```json
{
  "$": "200",
  "type": "mutation",
  "target": "messages-list",
  "op": "update",
  "where": "id == response(id)",
  "children": [{
    "$": "set",
    "pending": false,
    "id": { "$fn": "response", "args": ["id"] }
  }]
}
```

**`redirect`** — navigate to another screen

```json
{ "$": "200", "type": "redirect", "screen": "inbox" }
```

---

### 4.5 Reactive Data — `watch`, `bind`, `stream`

#### `watch` — polling (Tier 1, works on all renderers)

```json
{
  "$": "group", "name": "Messages",
  "children": [{
    "$": "watch",
    "endpoint": "/messages",
    "interval": "5s",
    "children": [
      {
        "$": "params",
        "limit": 20,
        "after": { "$fn": "state", "args": ["last_message_id"] }
      },
      {
        "$": "result",
        "type": "list", "id": "messages-list", "empty": "No messages yet.",
        "children": [
          {
            "$": "200",
            "strategy": "append-new",
            "track-by": { "$fn": "response", "args": ["id"] },
            "scroll": "bottom",
            "update": "state(last_message_id) <- response(last_id)"
          },
          { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
          { "$": "5xx", "type": "toast", "message": "Could not fetch messages.", "level": "error" },
          {
            "$": "item",
            "title": { "$fn": "response", "args": ["nickname"] },
            "subtitle": { "$fn": "response", "args": ["message"] },
            "timestamp": { "$fn": "response", "args": ["sent_at"] },
            "children": [
              {
                "$": "image",
                "source": { "$fn": "response", "args": ["avatar_url"] },
                "alt": { "$fn": "response", "args": ["nickname"] },
                "size": "small", "role": "avatar",
                "fallback": { "$fn": "initials", "args": [{ "$fn": "response", "args": ["nickname"] }] }
              },
              {
                "$": "icon",
                "from": { "$fn": "response", "args": ["channel"] },
                "file": [{ "$fn": "media", "args": ["mesh.svg"] }, { "$fn": "media", "args": ["radio.svg"] }, { "$fn": "media", "args": ["nostr.svg"] }],
                "emoji": ["\ud83d\udce1", "\ud83d\udcfb", "\u26a1"],
                "text": ["[mesh]", "[radio]", "[nostr]"]
              },
              {
                "$": "action", "name": "delete-message",
                "label": "Delete", "style": "danger",
                "visible": "if(response(own) == true)",
                "children": [
                  { "$": "icon", "file": { "$fn": "media", "args": ["trash.svg"] }, "emoji": "\ud83d\uddd1\ufe0f", "text": "[del]" },
                  { "$": "request", "method": "DELETE", "endpoint": "/messages/{response(id)}" },
                  {
                    "$": "result", "children": [
                      { "$": "200", "type": "mutation", "target": "messages-list", "op": "remove", "where": "id == response(id)" },
                      { "$": "404", "type": "mutation", "target": "messages-list", "op": "remove", "where": "id == response(id)" },
                      { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
                      { "$": "5xx", "type": "toast", "message": "Could not delete message.", "level": "error" }
                    ]
                  }
                ]
              }
            ]
          }
        ]
      }
    ]
  }]
}
```

#### `bind` — live local or endpoint binding (Tier 2)

`bind` uses named change events rather than status codes, because local binds have no HTTP round-trip. Only endpoint-backed binds use status matchers for their outgoing PATCH/POST:

```json
{
  "$": "bind", "name": "char-counter",
  "source": { "$fn": "local", "args": [{ "$fn": "length", "args": [{ "$fn": "field", "args": ["body"] }] }] },
  "target": { "$fn": "label", "args": ["char-counter"] },
  "format": "{value}/256",
  "level": { "$fn": "if", "args": ["value > 240", "warning", "normal"] }
}
```

Two-way endpoint bind (collaborative shared text field):

```json
{
  "$": "field", "name": "notes", "$type": "text",
  "label": "Shared Notes",
  "children": [{
    "$": "bind", "name": "live-notes",
    "source": "endpoint(/notes/live)",
    "direction": "both",
    "transport": "sse",
    "debounce": "500ms",
    "children": [
      {
        "$": "on-local-change",
        "method": "PATCH", "endpoint": "/notes",
        "children": [
          { "$": "body", "delta": { "$fn": "diff", "args": [{ "$fn": "field", "args": ["notes"] }] } },
          {
            "$": "result", "children": [
              { "$": "2xx" },
              { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
              { "$": "5xx", "type": "toast", "message": "Sync failed.", "level": "error" }
            ]
          }
        ]
      },
      {
        "$": "on-remote-change",
        "op": "merge-diff",
        "then": "update(field(notes))"
      }
    ]
  }]
}
```

#### `stream` — persistent connection for continuous data (Tier 3)

```json
{
  "$": "group", "name": "Audio",
  "tip": "Send and receive audio over the mesh.",
  "children": [
    {
      "$": "stream", "name": "audio-out",
      "type": "audio", "direction": "receive", "transport": "mesh-socket",
      "endpoint": "/stream/audio", "codec": "opus", "fallback": "wav", "requires": "speaker",
      "children": [
        { "$": "indicator", "type": "waveform", "label": "Receiving audio" },
        {
          "$": "controls", "children": [
            { "$": "action", "name": "play-audio", "label": "Play", "style": "primary",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["play.svg"] }, "emoji": "\u25b6\ufe0f", "text": "[play]" }] },
            { "$": "action", "name": "stop-audio", "label": "Stop", "style": "secondary",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["stop.svg"] }, "emoji": "\u23f9\ufe0f", "text": "[stop]" }] }
          ]
        }
      ]
    },
    {
      "$": "stream", "name": "audio-in",
      "type": "audio", "direction": "send", "transport": "mesh-socket",
      "endpoint": "/stream/audio/publish", "codec": "opus", "requires": "microphone",
      "children": [
        { "$": "indicator", "type": "level", "label": "Microphone level" },
        {
          "$": "controls", "children": [
            { "$": "action", "name": "transmit", "label": "Transmit", "style": "primary", "hold": true,
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["mic.svg"] }, "emoji": "\ud83c\udf99\ufe0f", "text": "[tx]" }] }
          ]
        }
      ]
    }
  ]
}
```

### 4.6 Optimistic Updates

`optimistic` is a special matcher that fires **before** the request is sent. If the request fails, the renderer automatically rolls back any mutations made in the `optimistic` block — unless an explicit rollback handler is defined.

```json
{
  "$": "result",
  "children": [
    {
      "$": "optimistic",
      "type": "mutation", "target": "messages-list", "op": "append",
      "children": [{
        "$": "item",
        "nickname": { "$fn": "state", "args": ["my_nickname"] },
        "message": { "$fn": "field", "args": ["body"] },
        "sent_at": { "$fn": "now", "args": [] },
        "own": true, "pending": true
      }]
    },
    {
      "$": "200",
      "type": "mutation", "target": "messages-list", "op": "update",
      "where": "pending == true",
      "then": "clear(field(body))",
      "children": [{ "$": "set", "pending": false, "id": { "$fn": "response", "args": ["id"] } }]
    },
    {
      "$": "4xx",
      "type": "mutation", "target": "messages-list", "op": "remove",
      "where": "pending == true",
      "children": [{ "$": "then", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" }]
    },
    {
      "$": "5xx",
      "type": "mutation", "target": "messages-list", "op": "remove",
      "where": "pending == true",
      "children": [{ "$": "then", "type": "toast", "message": "Failed to send. Message discarded.", "level": "error" }]
    }
  ]
}
```

### 4.7 Group primitives — `$type="menu"`, `$type="header-actions"`

Some `<group>` blocks aren't passive containers; their `$type`
declares a primitive the host renders directly. The two listed
here are the wapp's "action surface" primitives — every wapp
that needs an icon-button or a popup uses them.

#### `$type="menu"`

A `<group $type="menu">` collapses into a single icon button.
Tapping it opens a popup with one entry per `<action>` child;
selecting an entry dispatches the standard
`{"type":"action","action":"<name>"}` outbox message.

```json
{
  "$": "group",
  "$type": "menu",
  "icon": "more_vert",
  "tip": "More",
  "children": [
    { "$": "action", "name": "pick_video",    "label": "Open file…" },
    { "$": "action", "name": "pick_subtitle", "label": "Subtitle…" }
  ]
}
```

| decl   | default  | meaning                                        |
|--------|----------|------------------------------------------------|
| `icon` | `menu`   | Material icon name (engine whitelist; §3.4)    |
| `tip`  | `Menu`   | Tooltip on the trigger button (i18n-resolved)  |
| `name` | (none)   | Optional inline label rendered next to the icon |

A menu placed inline (as a child of an ordinary group / screen)
flows like any other widget. A menu placed inside another
host-rendered primitive (e.g. `$type="video"`) is positioned by
that parent — typically as a corner overlay. To pin the trigger
into the host's title-bar action area, wrap it in a
`$type="header-actions"` group below.

#### `$type="header-actions"`

A `<group $type="header-actions">` declared at the **top level
of a screen** is **not rendered in the screen body**. Its
direct children are hoisted into the host's AppBar `actions`
slot — i.e. they appear on the same line as the wapp's title,
right-aligned, in the order declared. This is the wapp's "title
bar action area" for screen-scoped icons (open file, refresh,
share, …). A wapp can stack as many icons as it wants; each
screen of a multi-screen wapp may declare its own set, and the
host swaps them on tab change.

Two child kinds are supported, and they may be mixed freely:

| child kind                | renders as                              |
|---------------------------|-----------------------------------------|
| `<action icon="…">`       | Single `IconButton`, fires that action  |
| `<group $type="menu">`    | Popup menu (same widget as above)       |

`<action>` decls inside `header-actions`:

| decl    | required | meaning                                                  |
|---------|----------|----------------------------------------------------------|
| `name`  | yes      | Action name dispatched on press                          |
| `icon`  | yes      | Material icon name (engine whitelist)                    |
| `tip`   | no       | Tooltip; falls back to `label`, then to `name`           |
| `label` | no       | Used as tooltip fallback; **not rendered** beside the icon (AppBar real estate is tight) |

Example — three icons in the title bar, the rightmost being a
popup with two extra entries:

```json
{
  "$": "screen",
  "name": "Player",
  "children": [
    {
      "$": "group",
      "$type": "header-actions",
      "children": [
        { "$": "action", "name": "refresh", "icon": "refresh", "tip": "Refresh" },
        { "$": "action", "name": "share",   "icon": "share",   "tip": "Share" },
        {
          "$": "group", "$type": "menu", "icon": "more_vert", "tip": "More",
          "children": [
            { "$": "action", "name": "pick_video",    "label": "Open file…" },
            { "$": "action", "name": "pick_subtitle", "label": "Subtitle…" }
          ]
        }
      ]
    },
    { "$": "group", "$type": "video", "fit": "contain" }
  ]
}
```

Both primitives use the same icon whitelist (see §3.4 — `menu`,
`more_vert`, `more_horiz`, `settings`, `add`, `edit`, `tune`,
`filter_list`, `sort`, `apps`, `refresh`, `search`, `share`,
`save`, `delete`, `info`, `help`, `download`, `upload`, `play`,
`pause`, `stop`, `open`, `close`, `check`, `star`, `favorite`,
`visibility`). Unknown values fall back to `Icons.menu` so a
wapp can't reach into arbitrary glyphs by surprise.

---

## 5. WASM ↔ UI Communication

The `.ui.json` actions call the module's internal HTTP API, which the wapp runtime exposes on localhost. This is the same HTTP API used by `wasm_library_server.dart` — the UI renderer is just another HTTP client.

```
┌─────────────────────────────────────────────────────────┐
│  Renderer (web / Flutter / CLI / LVGL)                  │
│                                                         │
│   .ui.json parsed → screen rendered                     │
│   action fired   → HTTP POST /api/send                  │
│                         ↓                               │
│  ┌──────────────────────────────────────────────────┐   │
│  │  Wapp Runtime (localhost HTTP on each platform)  │   │
│  │                                                  │   │
│  │   /api/<endpoint>  →  hal_msg_send(json)         │   │
│  │   module_tick()    →  watch/bind poll cycles     │   │
│  │   hal_msg_send()   →  push updates to UI         │   │
│  └──────────────────────────────────────────────────┘   │
│                         ↓                               │
│               app.wasm (business logic)                 │
└─────────────────────────────────────────────────────────┘
```

### Push updates from WASM to UI

When `app.wasm` calls `hal_msg_send()` with a JSON payload, the runtime forwards it to any listening UI renderer. The renderer matches the message type to a live list or field binding:

```json
{ "type": "ui.append",   "target": "messages-list", "item": { ... } }
{ "type": "ui.remove",   "target": "messages-list", "where": { "id": "abc" } }
{ "type": "ui.update",   "target": "messages-list", "where": { "id": "abc" }, "set": { ... } }
{ "type": "ui.field",    "target": "pubkey",         "value": "npub1..." }
{ "type": "ui.toast",    "message": "Relay connected.", "level": "info" }
{ "type": "ui.redirect", "screen": "inbox" }
```

This means `watch` polling is the renderer-initiated path (renderer asks the module), while `hal_msg_send` is the module-initiated path (module pushes to renderer). Both are needed: polling covers ESP32 where persistent connections are expensive; push covers desktop/web where events arrive from the mesh asynchronously.

---

## 6. Renderer Behaviour Matrix

| Feature | Web | Flutter/Android | LVGL/ESP32 | CLI |
|---|---|---|---|---|
| `screen` | page / tab | `Navigator` route | `lv_tabview` | subcommand |
| `group` | `<fieldset>` | `Card` widget | `lv_cont` | `--help` section |
| `group $type=menu` | `<details>`/dropdown | `PopupMenuButton` | menu in `lv_dropdown` | listed verbs |
| `group $type=header-actions` | nav bar buttons | `AppBar` actions slot | `lv_tabview` header bar | top of `--help` |
| `field : string` | `<input>` | `TextField` | `lv_textarea` | `--name value` |
| `field : bool` | `<checkbox>` | `Switch` | `lv_switch` | `--flag` |
| `field : enum` | `<select>` | `DropdownButton` | `lv_roller` | `--mode [a\|b\|c]` |
| `action primary` | `<button>` submit | `ElevatedButton` | accent `lv_btn` | positional verb |
| `action danger` | red button | destructive style | red `lv_btn` | prompts confirm |
| `tip` | tooltip on hover | long-press sheet | long-press `lv_msgbox` | `--help` body |
| `hint` | `placeholder=` | `hintText=` | `lv_textarea` placeholder | prompt brackets |
| `result 200` | handle response | handle response | handle response | handle response |
| `result 4xx` | show warning toast | show warning toast | `lv_msgbox` warning | print to stderr |
| `result 5xx` | show error toast | show error toast | `lv_msgbox` error | print to stderr |
| `result *` | catch-all handler | catch-all handler | catch-all handler | catch-all handler |
| `optimistic` | immediate + rollback | immediate + rollback | immediate + rollback | immediate + rollback |
| `watch` | `setInterval` + fetch | `Timer.periodic` | FreeRTOS timer | keypress refresh |
| `bind local` | DOM event | `ValueNotifier` | LVGL event cb | stdin listener |
| `bind sse` | `EventSource` | HTTP poll fallback | HTTP poll fallback | poll + print |
| `stream audio` | `MediaStream` API | platform channel | I2S hardware | pipe to `aplay` |
| `stream screen` | `getDisplayMedia` | platform channel | skipped (no cap) | frames to `/tmp` |
| `mutation append` | `appendChild` | `setState` list add | `lv_list_add` | print new line |
| `mutation remove` | `removeChild` | `setState` list remove | `lv_obj_del` | strikethrough |
| `confirm` | browser `confirm()` | `AlertDialog` | `lv_msgbox` | `[y/N]` prompt |
| `hold` action | `pointerdown/up` | `GestureDetector` | `LV_EVENT_PRESSING` | hold Enter |
| `qr()` | canvas render | `qr_flutter` | skipped, URI logged | print URI |
| `initials()` | canvas circle | custom painter | `lv_label` | print name |
| Email renderer | `200 toast` → subject; `inline` → body paragraph; `stream` ignored | | | |

### 6.1 A wapp's own commands in a terminal

The terminal (`WappText` in the core, reached over SSH) shows a wapp's rooms as
folders, its options as files and its actions under `do`. Everything else a person
can do is a command **of the wapp**, declared by it and run by it. The terminal
knows no command of any wapp.

`screens/terminal.ui.json`, which a phone never reads:

```json
[ { "$": "command", "name": "like", "tip": "@cli.like", "room": true } ]
```

| key | |
|---|---|
| `name`, `tip` | the word typed, and its line in `help` |
| `room` | only inside a conversation |
| `says` | says something to others: held to the pace of the station. `true`, or the form (a regular expression) of a line that does, when the command alone only opens something |
| `plain` | carries words only, as a correction does (XPRS.md 7.8.1): no summary of a link is added |
| `words` | gets what is written in a conversation, line by line; it is not listed |
| `at` | names a moment first (`like 13:23:59`); then it needs no `/` in a room |
| `confirm`, `confirm-label` | asks `[y/N]` first |
| `form` | the form (a regular expression) that makes a line this command wherever people write, in any wapp: `message` |
| `short` | another word for it (`msg`), which works the same and is not listed |
| `bare` | the form (a regular expression) of a whole line that is this command in the folder of the wapp, though it begins with no command: a number alone picks a choice in Games. The wapp gets the line as the arguments |
| `reads` | reads what the station keeps: the newest is written there first |
| `folders` | not a command: the wapp gives folders of its own (below); its `tip` is shown on entering |
| `scenes` | beside `folders`: the wapp draws pages for somebody whose screen has buttons (below) |
| `link` | not a command: a folder of the terminal (`/users`) shown in the wapp's own as `name`, with its `tip` |
| `intro` | shown once when somebody enters the wapp |
| `hint` | not a command: its `tip` is shown above those of `intro`, for what to do first (`Type cd global ...`) |

The wapp gets `cli.run` for Enter and `cli.tab` for Tab and answers with
`sdk/wapp_cli.h`: `cli_print`, `cli_tab_add(value, who, label)`. Each of them says how
large the terminal is (`cols`, `rows`, in `cli_t`), for a wapp that draws, and whether it
has colours (`colors`: 256 or 0). `cli_print_ink(line, ink)` prints a line in colours: `ink`
has two hex digits for each character, one of the 256 colours of a terminal, `00` for none.
Only colours can be asked for: control characters in a line are dropped as in any other.
Draw with plain ASCII: the terminal of a phone has no block or line characters.

A wapp a person goes through step by step (a game, a setup) need not make them press
Enter: `cli_next_key(keys, command, label, bye)` in an answer waits for one key of `keys`
and runs `command` with it, `cli_next_line(label, command, bye)` waits for a whole line. The
person leaves with 0, q or Ctrl-C and reads `bye`. An answer without either gives the
command line back. What answers either comes with `"next":"1"`, so a wapp in the middle of
something can tell it from a command typed anew after the person left (`emails/terminal.h`).

**Pages with buttons.** A person who came with a screen of pictures and buttons (a
`terminal` field with `"scenes": true`) is told of in `cli_t.scenes`. The wapp then answers with
`{"type":"cli.scene","value":{...}}` in place of lines, and gets `cli.open` when they go in.
The value is that of a `scene` field (the blocks are listed in the app,
`lib/wapp/geoui/widgets/scene_field.dart`) with two keys more: `back`, the line the back
button of a phone stands for (left out: back leaves the wapp), and `again`, the line that leads
to this page when the station gave the session up meanwhile. A tap arrives as a line, so
`cli_next_line` stays as it is. `games/game_ui.c` builds them, `sc_send` sends one.

`cli_pause(ms, again)` lets the lines after it wait, at most 10 s; any key goes on at once.
The wapp says everything in one answer and the terminal takes its time. With `again` they
take the place of what was printed since `cli_frame()` or the last pause: a picture that
moves.

**A board of points.** What a wapp keeps under `all/board/NAME` is shown by the station in
its folder `/stats` and at the login: the title on the first line, then a line for each person
with callsign, points, points of that day and the day (days since 1970), between
spaces.

**What all visitors share.** In a terminal each person has a copy of the wapp
and its `hal_kv_*` values of their own. A key that begins with `all/` is one
value for everybody who uses the wapp on that station (at most 16 KB, a key
of at most 96 characters): the players of a game see each other through it.
It is read from the station each time. On a phone such a key is like any other. It may also send
anything a screen takes (`ui.people.set`, `ui.prompt`).

A command without `room` works from any folder. `@cli.enter` in the lang files says
what the wapp is for, beside `cd <wapp>`. An action or a screen with
`"terminal": false` is not shown in a terminal. The folder is called what the wapp is
called (`title`).

**Folders of the wapp's own.** With a `"folders": true` block the wapp says what is in
its folder and in every one below: it gets `cli.ls` with the path (`internet/X1ABCD`, or
nothing for its own folder) at each `ls`, `cd` and Tab, and answers inside the call with
`cli_ls_begin`, `cli_ls_add(name, dir, type, who, info)` and `cli_ls_end`, or
`cli_ls_none` when there is no such folder. A row that is no folder is a file whose words
are `info`: `ls` shows them whole and `cat` alone. The host writes the name of `who`
before `info`. A command may answer with the same rows (`find`), whose names may be paths.
One `cd` asks for each folder on its way, so keep what was read for a second or two. A row with
`"room": id` is a conversation: going in sends `<rooms>_open` with that id, its messages are
`ui.convo.msg`, and a line is said there; with `"writes": false` it is a page to read, listed
by `ls`. With `"files": true` in the block `cat` asks for the whole of a file: `cli.cat` with
its path, answered by `{"type":"cli.text","text":...}`. With `"pages": true` in the block
the wapp draws its folders itself: after each `cd` into one, and at `ls` there, it gets
`cli.open` with the path (and `most` for `ls -50`) and prints the page. There
`{"type":"cli.at","text":...}` says what the prompt calls the place, and a command may take
the person to another folder with `{"type":"cli.cd","path":...}`. Emails is the reference: a
list with numbers, each a folder that shows the message. Mesh
is the reference (`mesh/cli.c`): stations by distance, each a folder with its details.
`cli_ls_row` says too that a row has news. A screen with `"terminal": false` shows neither
its fields nor its actions there.

**An answer that takes its time** (a question to other stations, a folder that is read).
A command that cannot answer inside the call says `cli_wait("Looking for it")`, returns,
prints what it has when the event comes, and ends with `cli_over()`. The prompt comes back
only then, and a program that was started with that one command (`xprs torrents get 2`)
ends only then. Ctrl+C gives up waiting: the wapp gets `cli.stop` and asks for nothing
more. `cli_bad("There is no such torrent.")` is an answer that says it did not work: it is
red, and the program ends with an error for whatever script called it. The reference is
`collections/terminal.h`.

`hal_ui_attached()` is 2 in a terminal: a wapp with a map or a picture draws none there.

**Two kinds of place.** A wapp with rooms (`group`, `$type: rooms`) shows each as a
folder where people talk: a line is said. A wapp with a feed and no rooms (a `chat`
field with `reactions`: Status) is one page of posts: its own folder lists them with
`ls`, new ones appear live, and nothing is published without a command (`post`). It
may send `{"type":"cli.show","mids":[..]}` to have posts of the page printed, and posts
sent to another field (a search) are printed by the command that asked. Naming a
message by its time is `sdk/wapp_cli_said.h` in both.

Inside a conversation a line is what the person says. It is a command when it begins
with `/`, or is `ls`, `cd` or an `at` command in its exact form, so "like that idea"
is said. `ls` lists what was said (`ls -100`, `ls -l`, `ls *radio*`), and what
others say appears as it arrives; both are the terminal's, for every wapp with
conversations.

**Name things by when they happened**, never by a running number: `13:23:59`
today, `2026-12-21 13:23:59` another day, with the callsign after it when two fell
in one second. `cli_when`, `cli_moment_of` and `cli_day_start` do this the same way
in every wapp. Reference: `chat/cli.c`, `social/cli.c`, and `mesh/cli.c` for folders.

---

## 7. Full Example — XPRS-chat.wapp

### Archive layout

```
XPRS-chat.wapp
├── app.wasm
├── manifest.json
├── screens/
│   ├── home.ui.json
│   ├── chat.ui.json
│   ├── live.ui.json
│   └── settings.ui.json
└── media/
    ├── icons/
    │   ├── app-icon.svg
    │   ├── send.svg
    │   ├── save.svg
    │   ├── trash.svg
    │   ├── lock.svg
    │   ├── mesh.svg
    │   ├── radio.svg
    │   ├── nostr.svg
    │   ├── mic.svg
    │   ├── play.svg
    │   ├── stop.svg
    │   └── key.svg
    └── images/
        ├── home-banner.png
        └── logo.png
```

### screens/home.ui.json

```json
[{
  "$": "app", "name": "XPRS Chat",
  "version": 0.8, "base-url": "/api",
  "tip": "Offline-first mesh communication. Works without internet.",
  "children": [
    {
      "$": "icons", "children": [
        { "$": "set", "name": "file", "for": ["web", "lvgl", "email"] },
        { "$": "set", "name": "emoji", "for": ["web", "cli", "email", "lvgl"] },
        { "$": "set", "name": "text", "for": ["cli", "email"] }
      ]
    },
    { "$": "include", "name": "screens/chat.ui.json" },
    { "$": "include", "name": "screens/live.ui.json" },
    { "$": "include", "name": "screens/settings.ui.json" },
    {
      "$": "screen", "name": "Home",
      "tip": "Compose and send a message over the available transport.",
      "children": [
        {
          "$": "image",
          "source": { "$fn": "media", "args": ["home-banner.png"] },
          "alt": "Mesh network visualisation", "size": "medium", "role": "banner"
        },
        {
          "$": "group", "name": "Identity",
          "tip": "Who you are on the mesh. Shared with peers on transmit.",
          "children": [
            {
              "$": "field", "name": "nickname", "$type": "string",
              "label": "Nickname", "default": "",
              "tip": "Your human-readable name. Does not need to be unique.",
              "hint": "e.g. Ritu",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["person.svg"] }, "emoji": "\ud83d\udc64", "text": "[user]" }]
            },
            {
              "$": "field", "name": "callsign", "$type": "string",
              "label": "Callsign", "default": "",
              "tip": "Your amateur radio callsign. Used in APRS frames.",
              "hint": "e.g. CT1ABC",
              "validate": { "$fn": "regex", "args": ["[A-Z0-9]{3,8}"] }
            },
            {
              "$": "field", "name": "private", "$type": "bool",
              "label": "Private mode", "default": false,
              "tip": "Omits your identity from unencrypted broadcast frames.",
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["lock.svg"] }, "emoji": "\ud83d\udd12", "text": "[lock]" }]
            },
            {
              "$": "field", "name": "avatar", "$type": "image",
              "label": "Avatar", "tip": "Profile image shared with peers over NOSTR.",
              "accept": ["jpg", "png", "webp"], "max-size": "64kb", "role": "avatar",
              "fallback": { "$fn": "initials", "args": [{ "$fn": "field", "args": ["nickname"] }] }
            }
          ]
        },
        {
          "$": "group", "name": "Compose",
          "tip": "Your message. Signed and encrypted before sending.",
          "children": [
            {
              "$": "field", "name": "body", "$type": "text",
              "label": "Message", "required": true,
              "tip": "Free-form message body. Signed with your NOSTR key.",
              "hint": "Keep under 256 chars for reliable radio transport.",
              "children": [{
                "$": "bind", "name": "char-counter",
                "source": { "$fn": "local", "args": [{ "$fn": "length", "args": [{ "$fn": "field", "args": ["body"] }] }] },
                "target": { "$fn": "label", "args": ["char-counter"] },
                "format": "{value}/256",
                "level": { "$fn": "if", "args": ["value > 240", "warning", "normal"] }
              }]
            },
            { "$": "label", "name": "char-counter", "text": "0/256", "style": "meta" },
            {
              "$": "field", "name": "channel", "$type": "enum",
              "label": "Transport", "default": "mesh",
              "tip": "Which physical layer carries your message.",
              "children": [
                { "$": "option", "name": "mesh", "label": "Mesh (BLE / WiFi)",
                  "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["mesh.svg"] }, "emoji": "\ud83d\udce1", "text": "[mesh]" }] },
                { "$": "option", "name": "radio", "label": "Radio (APRS)",
                  "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["radio.svg"] }, "emoji": "\ud83d\udcfb", "text": "[radio]" }] },
                { "$": "option", "name": "nostr", "label": "NOSTR Relay",
                  "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["nostr.svg"] }, "emoji": "\u26a1", "text": "[nostr]" }] }
              ]
            },
            {
              "$": "field", "name": "attachment", "$type": "file",
              "label": "Attachment", "tip": "Optional file sent alongside the message.",
              "accept": ["jpg", "png", "pdf"], "max-size": "512kb", "required": false,
              "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["attach.svg"] }, "emoji": "\ud83d\udcce", "text": "[attach]" }]
            }
          ]
        },
        {
          "$": "action", "name": "send",
          "label": "Send", "style": "primary", "confirm": false,
          "tip": "Sign and transmit on the selected transport.",
          "children": [
            { "$": "icon", "file": { "$fn": "media", "args": ["send.svg"] }, "emoji": "\ud83d\udce4", "text": "[send]" },
            { "$": "request", "method": "POST", "endpoint": "/send",
              "children": [{ "$": "body",
                "nickname": { "$fn": "field", "args": ["nickname"] },
                "private": { "$fn": "field", "args": ["private"] },
                "message": { "$fn": "field", "args": ["body"] },
                "channel": { "$fn": "field", "args": ["channel"] },
                "attachment": { "$fn": "field", "args": ["attachment"] }
              }]
            },
            { "$": "result", "children": [
              { "$": "optimistic", "type": "mutation", "target": "messages-list", "op": "append",
                "children": [{ "$": "item",
                  "nickname": { "$fn": "state", "args": ["my_nickname"] },
                  "message": { "$fn": "field", "args": ["body"] },
                  "sent_at": { "$fn": "now", "args": [] }, "own": true, "pending": true
                }]
              },
              { "$": "200", "type": "mutation", "target": "messages-list", "op": "update",
                "where": "pending == true", "then": "clear(field(body))",
                "children": [{ "$": "set", "pending": false, "id": { "$fn": "response", "args": ["id"] } }]
              },
              { "$": "4xx", "type": "mutation", "target": "messages-list", "op": "remove",
                "where": "pending == true",
                "children": [{ "$": "then", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" }]
              },
              { "$": "5xx", "type": "mutation", "target": "messages-list", "op": "remove",
                "where": "pending == true",
                "children": [{ "$": "then", "type": "toast", "message": "Send failed. Try again.", "level": "error" }]
              }
            ]}
          ]
        },
        {
          "$": "action", "name": "draft",
          "label": "Save Draft", "style": "secondary",
          "tip": "Save locally without transmitting.",
          "children": [
            { "$": "icon", "file": { "$fn": "media", "args": ["save.svg"] }, "emoji": "\ud83d\udcbe", "text": "[save]" },
            { "$": "request", "method": "POST", "endpoint": "/drafts",
              "children": [{ "$": "body",
                "message": { "$fn": "field", "args": ["body"] },
                "channel": { "$fn": "field", "args": ["channel"] }
              }]
            },
            { "$": "result", "children": [
              { "$": "200", "type": "toast", "message": "Draft saved.", "level": "success" },
              { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
              { "$": "5xx", "type": "toast", "message": "Could not save draft.", "level": "error" }
            ]}
          ]
        },
        {
          "$": "action", "name": "clear",
          "label": "Clear", "style": "danger", "confirm": true,
          "confirm-label": "Clear everything?",
          "tip": "Discard all fields and reset to defaults.",
          "children": [{ "$": "icon", "file": { "$fn": "media", "args": ["trash.svg"] }, "emoji": "\ud83d\uddd1\ufe0f", "text": "[del]" }]
        }
      ]
    }
  ]
}]
```

### screens/settings.ui.json (excerpt — key regeneration)

```json
[{
  "$": "screen", "name": "Settings",
  "tip": "Configure radio, network, and identity keys.",
  "children": [
    {
      "$": "group", "name": "Identity Keys",
      "tip": "Your NOSTR keypair. The private key never leaves this device.",
      "children": [
        {
          "$": "field", "name": "pubkey", "$type": "string",
          "label": "Public Key (npub)", "readonly": true,
          "tip": "Your NOSTR public key. Safe to share.",
          "hint": "Starts with npub1..."
        },
        {
          "$": "action", "name": "regen",
          "label": "Regenerate Keys", "style": "danger",
          "tip": "Creates a new keypair. Old messages become unreadable.",
          "confirm": true, "confirm-label": "Regenerate? This cannot be undone.",
          "children": [
            { "$": "icon", "file": { "$fn": "media", "args": ["key.svg"] }, "emoji": "\ud83d\udd11", "text": "[key]" },
            { "$": "request", "method": "POST", "endpoint": "/keys/regenerate" },
            { "$": "result", "children": [
              { "$": "200", "type": "field", "write": "pubkey <- response(npub)", "then": "toast(\"New keypair generated.\")" },
              { "$": "409", "type": "toast", "message": "Key operation already in progress. Please wait.", "level": "warning" },
              { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
              { "$": "5xx", "type": "toast", "message": "Key generation failed. Hardware RNG may be unavailable.", "level": "error" }
            ]}
          ]
        },
        {
          "$": "action", "name": "export",
          "label": "Export Keys", "style": "secondary",
          "tip": "Export keypair as QR code or NOSTR bunker URI.",
          "children": [
            { "$": "icon", "file": { "$fn": "media", "args": ["export.svg"] }, "emoji": "\ud83d\udcf7", "text": "[qr]" },
            { "$": "request", "method": "GET", "endpoint": "/keys/export" },
            { "$": "result", "children": [
              { "$": "200", "type": "inline", "title": "Scan to import on another device",
                "display": { "$fn": "qr", "args": [{ "$fn": "response", "args": ["bunker_uri"] }] },
                "children": [{ "$": "display", "size": "large", "alt": "NOSTR bunker URI QR code",
                  "fallback": { "$fn": "text", "args": [{ "$fn": "response", "args": ["bunker_uri"] }] }
                }]
              },
              { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
              { "$": "5xx", "type": "toast", "message": "Export failed.", "level": "error" }
            ]}
          ]
        }
      ]
    },
    {
      "$": "action", "name": "save",
      "label": "Save Settings", "style": "primary",
      "tip": "Write all settings to persistent storage.",
      "children": [
        { "$": "icon", "file": { "$fn": "media", "args": ["check.svg"] }, "emoji": "\u2705", "text": "[save]" },
        { "$": "request", "method": "POST", "endpoint": "/settings",
          "children": [{ "$": "body",
            "frequency": { "$fn": "field", "args": ["frequency"] },
            "power": { "$fn": "field", "args": ["power"] },
            "relay": { "$fn": "field", "args": ["relay"] },
            "beacon": { "$fn": "field", "args": ["beacon"] }
          }]
        },
        { "$": "result", "children": [
          { "$": "200", "type": "toast", "message": "Settings saved.", "level": "success" },
          { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
          { "$": "5xx", "type": "toast", "message": "Could not save settings.", "level": "error" }
        ]}
      ]
    },
    {
      "$": "action", "name": "reset",
      "label": "Reset Defaults", "style": "danger",
      "tip": "Restore all settings to factory defaults.",
      "confirm": true, "confirm-label": "Reset all settings to defaults?",
      "children": [
        { "$": "icon", "file": { "$fn": "media", "args": ["reset.svg"] }, "emoji": "\ud83d\udd04", "text": "[reset]" },
        { "$": "request", "method": "POST", "endpoint": "/settings/reset" },
        { "$": "result", "children": [
          { "$": "200", "type": "redirect", "screen": "settings" },
          { "$": "4xx", "type": "toast", "message": { "$fn": "response", "args": ["error"] }, "level": "warning" },
          { "$": "5xx", "type": "toast", "message": "Reset failed.", "level": "error" }
        ]}
      ]
    }
  ]
}]
```

---

## 8. HAL Integration Points

The UI runtime interacts with `app.wasm` through the standard HAL. No new HAL functions are needed — the UI layer is a consumer of the existing API surface.

| UI behaviour | HAL mechanism |
|---|---|
| Action fires → HTTP status returned | renderer → `hal_http_request` → module processes → HTTP status code → result matcher |
| `watch` poll | renderer timer → `hal_http_request` GET → module reads from KV/mesh → JSON response |
| `bind sse` | renderer → SSE connection → module publishes via `hal_event_publish` → host bridges to SSE |
| `stream audio` | renderer → `hal_msg_send({"type":"stream.start"})` → module opens I2S / audio socket |
| `hal_msg_send` push | module sends `{"type":"ui.append",...}` → host forwards to renderer |
| State persistence | module uses `hal_kv_set` / `hal_kv_get`; renderer reads via GET /state/{key} |

### Status code conventions for `app.wasm` authors

The WASM module is responsible for returning appropriate HTTP status codes from its API endpoints. Recommended conventions:

| Code | Meaning | When to use |
|---|---|---|
| `200` | OK | Request succeeded, response body contains data |
| `201` | Created | Resource created (new message, new draft) |
| `204` | No Content | Succeeded but no response body (clear, reset) |
| `400` | Bad Request | Validation failed, malformed input |
| `401` | Unauthorised | Missing or invalid NOSTR signature |
| `404` | Not Found | Resource does not exist (deleted message, unknown key) |
| `409` | Conflict | Operation already in progress or state conflict |
| `413` | Payload Too Large | Attachment exceeds `max-size` |
| `429` | Too Many Requests | Rate limit on radio transmit |
| `500` | Internal Error | WASM logic failure |
| `503` | Service Unavailable | Hardware not ready (radio module offline, no GPS fix) |

### People rows with a picture

A `ui.people.set` item may carry `picture`, an https URL: the row shows it as
a wide thumbnail (104x78) instead of the 44 px avatar circle. For rows that
are THINGS a person has to recognise (a board, a product), not people. The
image is decoded bounded like every network image in the host.

### A members panel (`$type:"members"`)

A full-size panel to look through and manage the people of one thing: a
group, a channel, a project. Declare the field on a screen of its own:

```json
{ "$": "screen", "name": "Group", "hidden": true,
  "children": [ { "$": "field", "name": "members", "$type": "members" } ] }
```

The host draws a header, a row of buttons, a search box, filter chips and a
lazily built list. It holds no roster: a group can have hundreds of people, so
the wapp keeps the list and answers one page at a time. Open the screen with
`ui.screen.open` after sending the first page.

Wapp to host, `ui.members.set`:

| key | |
|---|---|
| `field` | the field name |
| `offset` | `0` replaces the rows; a later offset appends when it continues what the host holds |
| `rows` | this page: `[{id, title, subtitle, icon, tag}]` (`tag` is a small chip, `icon` as in the people rows) |
| `total` | how many rows match the current query and filter, so the host knows whether to ask for more |
| `title`, `subtitle` | the header (kept when a page leaves them out) |
| `actions` | buttons under the header: `[{id, label, icon, primary}]` |
| `filters` | chips: `[{id, label, count}]`, id `""` is All; shown when there are two or more |
| `reset` | `true` clears the host's query and filter, set it on the first page of an open |

Host to wapp, commands (`<field>` is the field name):

| command | fields | when |
|---|---|---|
| `<field>_page` | `<field>_query`, `<field>_filter`, `<field>_offset` | the panel opens, a query or chip changes (offset 0), or the end of the list scrolls into view |
| `<field>_tap` | `<field>_id` | a row was tapped |
| `<field>_action` | `<field>_id` (the action id) | a button was tapped |

Search is debounced (300 ms) and answered by the wapp over its whole list, so
a name on a page not yet fetched is found. Page 40 rows at a time, keep the
roster in one buffer between pages, and count with the same test that selects
the rows. Chat's Group screen (`apps/chat/main.c`, `push_members_page`) is the
reference.

### Flashing a board over USB (`hal_flash_*`, permission `device.flash`)

The host owns the cable: the serial port, the ESP ROM loader, the firmware
catalogue at `xprs.dev/firmware` and the downloaded images. A wapp that
declares `device.flash` gets five fire-and-forget verbs and one read, and
hears `core.flash` (`{"topic":"core.flash","rev":N}`) whenever anything
moved: a device plugged in or pulled, a probe answered, a download or a
write advanced, a session ended. On every event it reads `hal_flash_state`
once and redraws; it never polls.

| Verb | Does |
|---|---|
| `hal_flash_scan()` | list the USB serial devices; refresh the catalogue when stale |
| `hal_flash_probe(device)` | put the board into its loader, read chip, flash size and the firmware it runs; `device.suggested` and `device.likely` follow |
| `hal_flash_fetch(board)` | download the board's `manifest.json` and parts, sha256 recorded |
| `hal_flash_write(device, board, wipe)` | write every part at its offset, MD5-verified by the ROM; `wipe=1` erases the NVS and OTA data partitions first |
| `hal_flash_setup(device, json)` | set the board up over its console: `{"set":{nick,zone,ap,ssid,pass,wifi,nsec},"claim":bool,"install":"<board>","wipe":bool}` (XPRS.md 11.10's setup words); with `install` the firmware is written first; it restarts with them, and `setup` and `device.station` say how it came up |
| `hal_flash_cancel()` | stop the session |
| `hal_flash_state(out, cap)` | the flat state: phase, busy, message, error, supported, devices[], boards[] (with `local`), device{...}, board, part, partIndex, partCount, done, total |

Device ids are the platform's (`/dev/ttyACM1`, Android's
`/dev/bus/usb/001/004`); board ids are the catalogue's (`tdongle-s3`).
`supported` is false where there is no USB serial (the web build) and the
wapp says so instead of offering buttons. The Devices wapp is the
reference: `devices/stations.c`, the Flash, Device and Board screens.

---

## 9. Mesh Distribution

`.wapp` files propagate over the XPRS mesh as NOSTR events:

```json
{
  "kind": 32200,
  "tags": [
    ["d",       "chat.XPRS.messenger"],
    ["version", "1.0.0"],
    ["size",    "48320"],
    ["hash",    "sha256:abcdef..."],
    ["sig",     "bip340:..."]
  ],
  "content": "<base64-encoded .wapp archive>"
}
```

A node receiving kind `32200` can verify the BIP-340 signature, unpack the archive, validate `app.wasm` against the declared hash, and offer to install it — all without any prior knowledge of the app. The `.ui.json` files inside are rendered immediately; `app.wasm` is loaded into the Wasm3/Wasmer runtime on first launch.

For large packages that exceed NOSTR event size limits, the `content` field carries a magnet-style content-addressed URI and the binary is fetched separately over mesh file transfer.

---

## 10. Implementation Status

| Component | Status | Notes |
|---|---|---|
| WASM HAL + bridge | Done | Wasm3 ESP32, Wasmer desktop/CLI |
| Manifests + events + KV | Done | JSON manifests, event bus, KV backends |
| Library modules | Done | `hal_lib_call`, HTTP API server |
| `.wapp` zip format | Specified | Loader implementation pending |
| GeoUI parser (Dart) | Done | JSON-based, ~80 lines |
| CLI renderer | Done, interactive | `WappText` in the core: conversations, lists, options, actions, prompts, over SSH (`app/docs/plan-ssh.md` D4). Flag mode planned |
| Web renderer | Planned | WASM → HTML form via GeoUI |
| Flutter renderer | Planned | GeoUI → Widget tree |
| LVGL renderer | Planned | GeoUI → lv_obj tree (C, build-time) |
| `watch` / polling | Planned | Timer + HTTP GET in each renderer |
| `bind` SSE | Planned | Desktop/web only; poll fallback on ESP32 |
| `stream` audio | Planned | MediaStream web; I2S ESP32; aplay CLI |
| `stream` screen | Planned | getDisplayMedia web; skipped on ESP32 |
| Mesh distribution | Planned | NOSTR kind 32200, BIP-340 verification |
| BIP-340 signing | Planned | `tool/wasm_sign.dart` |
