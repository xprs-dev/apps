# Plan: games with the people nearby

Status 2026-12-25: Rat Race is built (Games 0.6.1, `nearby.c` the rules,
`nearby_ui.c` the page) and lives on the branch `games-live` of apps, app and
reticulum-dart. Played as a whole game by two desktop copies over a private
LAN. NOT played over Bluetooth by two phones yet. What was measured:

| TANK2 sends, n5 listens, packets up to 222 bytes | heard directly within 5 s |
|---|---|
| app as released, any packet | 11 of 22 (20 of 22 within 2 minutes) |
| game packets with the live radio (section 5) | 8 of 13 |

So the live radio has NOT been shown to help: the samples are too small to
tell these two apart. The target of section 6 is 95 percent.

Corrected the same day: n5's Bluetooth chip never reports more than 222 bytes
of payload (0 of 1304 frames), so longer packets looked lost and an earlier
"12 of 34" was wrong. Of the 313 frames heard from TANK2 during the game 175
were Reticulum; longer XPRS packets are missing from that count, so the true
share is lower. Phones do not hear n5 send. Copies that came over Wi-Fi and a
board do not count.

## 1. The goal

Phones in the same room, on the same train or at the same campsite play
together over Bluetooth alone. No server, no internet, no account, no
pairing, no invitation. Somebody opens the game, everybody around sees it,
and whoever wants to joins with one tap.

## 2. What the radio gives, and what it does not

From app/docs/ble5.md, `Ble5.kt` and `xprs_publisher.dart`:

| Fact | What it means for a game |
|---|---|
| One packet per advertisement, 250 bytes, heard by everybody in range | One packet from the host reaches the whole table. Ideal for "same question to everybody" |
| No confirmation; a packet aired once may be missed | A game must survive a lost packet. No move may depend on every phone hearing everything |
| Our own traffic opens a 5 second sending window at once, then the next is up to 60 seconds later | A move leaves immediately. A second chance comes too late for a quick game |
| Frames take turns, 1.2 seconds each | Few packets, and never a stream of them |
| A new packet of the same type to the same address replaces the old one on air | Good: the last bet is the one that counts |
| Nearby phones repeat a packet once, after 0.2 to 1.2 seconds | People slightly out of range can still play |

So the good shape is **rounds**: one question, some seconds to answer, one
result. Fast reaction games and long turn by turn games are a bad fit.

## 3. No new words on the wire

A round is already in XPRS.md. It is a poll (section 17):

```
t:poll     f:HOST   d:RATRACE scope:local ts: until: opt:bolt,biscuit,duchess,pickle,old-tom m:Race 3. Pick your rat
t:reaction f:PLAYER d:RATRACE scope:local ts: r:<poll> vote:biscuit
t:message  f:HOST   d:RATRACE scope:local ts: r:<poll> m:<finishing order, and who won what>
```

- Signed, about 216, 151 and 161 bytes. Each fits one advertisement.
- A poll allows two to six choices. There are five rats.
- Voting again replaces the earlier vote (17.3), which is changing a bet.
- The author may publish the final figure as a signed reply (17.4).
- `scope:local` keeps it on Bluetooth and the local network: never the
  internet, never LoRa, never carried to another town. Phones on the same
  Wi-Fi can join the same table at no extra cost.
- `d:RATRACE` is an open group name, which keeps the game out of the Local
  chat room. To check in step 1: that Chat shows no such room uninvited.

## 4. Rat Race with people

1. Opening the game shows the tables heard nearby. None: one button, "Start
   a race here". That phone is the host.
2. The host airs the race. Every phone nearby that has the game open shows
   the five rats and a countdown.
3. A tap is a bet. The names of those who have bet appear as they are heard.
4. The host closes the betting and airs one result. Every phone runs the same
   race at about the same moment, drawn from that one packet.
5. Eight races make a game. A winning rat pays its points (3, 4, 5, 6 or 8).
   At the end there is a winner and a button for a new game.

Rules that make loss harmless:

- **The host decides.** Its result says which bets it heard. Nobody argues
  with what their own phone heard.
- **A lost bet costs one race, never the game.** The player reads "Your bet
  did not reach the host". Nobody is put out of the game by the radio.
- **A lost result** is caught up by the next race, whose words carry the race
  number. The points are in each result, so one result repairs the table.
- **Joining late and leaving are free.** There is no list of players.
- **The host leaves:** after a silent round the phones say so and offer to
  start a new game. Handing the table over comes later, if it is missed.
- **Countdowns start when a packet is heard**, because phone clocks differ
  offline. The host waits 25 seconds and the others can bet for 15, so that
  hearing late and being heard late cost nobody a bet.
- **Old races are ignored.** Stations hand kept packets on (a history
  answer): nothing older than the last word of that host counts, and nothing
  older than five minutes. `until:` is on the wire because polls need it.
- No bets of any size and no coins here: a typed amount has no field in a
  vote, and one tap is quicker. The daily hundred coins stay in the solo game.

A changed copy of the program could let a host cheat. For a casual game with
the people in the room that is accepted.

## 5. Where each piece goes (architecture.md, section 3)

| Piece | Layer | Told by |
|---|---|---|
| Rounds, points, who bet what | wapp (Games) | `xprs.poll`, `xprs.reaction`, `xprs.message`, subscribed only while a table is open |
| Race drawing, buttons, countdown | wapp screen | its own state; a one-shot deadline closes a round |
| Airing, signing, repeating | core, as today (`hal_xprs_send`) | nothing new |
| A more attentive radio while playing | core, for every wapp, declared in the manifest | the wapp page opening and closing |

The last row is the only likely change outside the wapp. It is built only if
the measurement in step 1 asks for it, and it has two parts:

- A packet registered while the sending window is already open does not extend
  it, so a bet sent near the end of a window is hardly aired. That is a flaw
  for all quick traffic, not only for games.
- While a page that declares it is on screen, the phone listens in the more
  attentive scan mode and repeats a fresh packet in a second window a few
  seconds later. Off again when the page closes, so it costs no battery in a
  pocket.

## 6. Steps

1. **Measure first.** Two bench phones on Bluetooth only, 100 rounds of real
   packets, private test group. Count how many arrive and how fast. Target:
   95 of 100 bets heard within 10 seconds. Decides section 5, last row, and
   the length of the countdown.
2. **The round engine** in the Games wapp, with a simulated room of 2 to 10
   phones where 10 and 30 percent of the packets are lost, people join late
   and the host leaves.
3. **The phone screen.** Games is a text log with an input box today and is
   not bundled in the app. A game with people needs buttons to tap.
4. **The real thing** on two phones with Wi-Fi and mobile data off, then with
   Wi-Fi on one of them.
5. **The other games**, on the same engine.

## 7. The next games

| Game | Fit |
|---|---|
| Rat Race | Best: one tap, everybody watches the same thing, loss is harmless |
| Higher or Lower | Good second: two buttons, last streak standing. Needs a kind rule for a lost answer |
| Guess the Number | Third: one hidden number, everybody guesses, closest wins. A poll holds six choices, so numbers would travel as replies |

## 8. Limits to state openly

- Both phones need Bluetooth 5 extended advertising. Many cheap phones lack it.
- Everybody needs XPRS with Games, and has the game open. A phone in a pocket
  is not invited: a notification for every race nearby would be a nuisance.
- Planned and tested for Android only. The Bluetooth 5 sending code read for
  this plan (`Ble5.kt`) is Android code; iPhones are not covered.
- n5 has no part in this. People over SSH keep the solo games and the board.
