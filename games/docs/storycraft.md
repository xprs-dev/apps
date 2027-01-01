# Storycraft: writing a game

A game is one text file in Markdown. The Games wapp reads it and plays it by
showing text and numbered choices. A story cannot do anything but calculate
with whole numbers, say a line and go to a scene, so a story from a stranger
is safe to play. `stories/guess.md` is a
short example and `stories/dragon.md` a long one.

Storycraft comes from the Nostrium and Geogram projects. This engine reads the
same parts (scenes, choices, random lines, items, opponents, actions) and
replaces the small programs of the original with plain formulas.

## The parts

Each part begins with a line `# Kind: name`.

| part | what it is |
|---|---|
| `# Title: ...`, `# About: ...` | the name of the game and one line about it |
| `# Was: name` | the file name this game had before: characters kept under it go on here |
| `# Start: name` | the first scene. Without it the first scene of the file |
| `# Player` | the values a new character begins with. `stats` shows these |
| `# Daily` | statements that run once on each new day |
| `# Restart: no` | there is no character to begin again: `restart` is refused. For short games with a day that must not be begun twice |
| `# Scene: name` | a place: text, things that happen, choices |
| `# Item: name` | something to carry |
| `# Opponent: name` | something to fight |
| `# Action: name` | a move in a fight |

## A scene

    # Scene: gate
    ```
      a drawing in characters, shown as it is
    ```
    > The gate is closed. You carry {Gold} gold.

    ## Do:
    - Visits += 1
    - if Visits == 1: say A guard looks down at you.

    ## Random:
    - 20% [A cart rolls up behind you.](#scene-cart)

    ## Choice:
    - [Knock](#scene-yard)
    - [Pay the guard 5 gold](#scene-yard) if Gold >= 5 do Gold -= 5
    - [Fight the guard](#opponent-guard) -> win:#scene-yard; lose:#scene-cell; flee:#scene-gate

The lines are read from top to bottom when the character enters.

**One key for each choice.** In a terminal a choice is taken when its key is
pressed, without Enter. A page shows nine choices at most: with more of them the keys 1
to 8 are a part of the list and 9 shows the rest. Put what people need most at the top,
and offer only what makes sense now (`if`). Everything a key does stands in the menu, also
`t. Say something to the others` and `x. Look at your character` where they work: the
line under it asks for the choice and explains nothing.

**0 goes back.** Write the way back out of a scene as `-< [Go back to town](#scene-town)`:
it is a choice like the others, and the key 0 takes it too. Give every shop, list and
menu one. Where a scene has none, the menu ends with `0. Leave the game`: at once in the scene that
`# Home: town` names, and anywhere else (a fight, a moment that wants an answer) only when it is
pressed twice.

- `> text` is shown. Lines that follow each other are one paragraph, broken
  where the screen ends; an empty `>` begins the next one.
  `{Gold}` and `{Gold * 2}` show a value. `{Name}` is the
  callsign of the player and `{B.Name}` the opponent in a fight.
- `## Do:` holds statements, one per line. They run when the character comes in.
- `## Show:` holds statements that run each time the page is shown, also when somebody
  only looks again or comes back to the game: for what must always stand there (`say`),
  never for what changes a value.
- `## Random:` rolls once from 1 to 100. The lines add up: with 20% and 10% the
  first happens on 1 to 20 and the second on 21 to 30. When one happens its
  text is shown and the character goes to that scene. A line may end with
  `if CONDITION`: when the condition does not hold the line is not in the
  draw, so a chapter of the story can wait for its level and happen once.
- `## Fight:` makes the scene a fight that begins at once, with no choice to
  pick first: one line, written like a choice that leads to an opponent,
  with its `-> win:...; lose:...; flee:...`. Random lines above it are tried
  first, so a walk in the wood is either an event or a fight.
- `## Choice:` holds the numbered choices. A scene without a choice the
  character may take ends the story.

A choice is `- [text](#target) if CONDITION do STATEMENTS -> win:...; lose:...; flee:...`.
Only the text and the target are needed.

**A typed number.** Instead of choices a scene may ask for a number:

    ## Ask: Guess 1 to 100
    - [Type your number and press Enter](#scene-check)

The number is kept in the value named (`Guess`, with a capital letter, so
that the next scene still knows it) and the character goes to the scene of
the line. Each end of the range may be a formula: `## Ask: Bet 0 to Coins`.
A number outside is refused and asked again. A scene has an ask or choices,
never both, because `2` could mean either.

| target | what happens |
|---|---|
| `#scene-name` | go to that scene |
| `#item-name` | take or buy the item, and stay |
| `#opponent-name` | fight that opponent |
| `#fight-group` | fight one opponent of the group, picked by the Level of the character |
| `#end` | the story ends |

## Values

A name that begins with a capital letter is a value of the character and is
kept: `Gold`, `Level`. A name in small letters is a note for this scene or this
round of a fight and is forgotten afterwards: `dmg`. In a fight `B.Health` is a
value of the opponent. A value nobody set is 0.

Four names mean something to the engine: `Health` (a fight is lost at 0),
`MaxHealth` (shown beside it), `Gold` (pays for items) and `Level` (picks the
opponent of a group). `Day` is set by the engine.

## Words and repeats inside {}

- `{Suit: hearts|diamonds|spades|clubs}` shows the word with that number,
  the first for 1. Spaces count, one after the colon does not, so a drawing
  made of `>` lines can hold a card or a face that changes.
- `{"." * Steps}` shows a text as many times as the formula says, 80 at
  most: a bar, a track, a row of coins. `{" 1st" * (Won == 2)}` shows it only
  when the condition holds.

`stories/higher.md` and `stories/rats.md` draw with these.

## Statements

    Gold += 50
    Health = min(MaxHealth, Health + 10)
    if Gold > 100: Gold = 100
    a = 1; b = 2
    say You find {found} coins.
    go #scene-cellar
    drop

- `=`, `+=`, `-=`, `*=`, `/=` set a value.
- `if CONDITION:` runs the rest of the line only when the condition holds.
- `say` shows the rest of the line.
- `go` leaves for another scene.
- `drop` lays down every item.
- `unarm` takes every weapon and armour out of the chest, for good.
- `boon Attack 7 Attack * 3 / 100` makes a value higher for some days: the name of the
  value, the days, then a formula for how much. The number is worked out once, added now,
  and taken away by itself when the days are over, with a line that says so. Each boon has
  its own end: a later one does not make an older one last longer. `boons(Attack)` is how
  many work now and `boondays(Attack)` the days until the next one ends, so a story sets
  its own limit (`if boons(Attack) < 5`). `unboon` ends all of them at once. A boon on
  `MaxHealth` also gives and takes the health.
- `renew Stars, Days` makes the character new: every value, what is worn, the bag, the
  chest, a relic and every boon are gone, and `# Player` gives what a new character has.
  Only the values named stay, and the day.
- In an action: `end win`, `end lose`, `end flee` end the fight, and `stop`
  ends the action.

Formulas use `+ - * / %`, brackets, `== != < <= > >=`, `and`, `or`, `not`,
and `min(a, b)`, `max(a, b)`, `abs(a)`, `random(a, b)` (a whole number from a
to b). Division by zero gives 0.

## Items

    # Item: sword
    - Name: Short sword
    - Type: weapon
    - Price: 900
    - Attack: +20

Every number except `Price` is added to the value of the same name while the
item is carried. One item of each `Type` is carried: a new one replaces the
old one, which goes back for half its price.

## Things in a bag

    # Thing: goat-bell
    - Name: Goat bell
    - Kind: common
    - Level: 1
    - Price: 40
    - Luck: +1
    - Story: The goat is gone. The bell still rings when something is behind you.

Eight of them can be carried. The numbers are added while a thing is in the bag,
from the character's `Level` on, and once only where there are two of the same.
The engine does that; a story only lets things come and go:

- `find common` gives one of this kind for the level of the character, by chance and
  none that is in the bag, and says so with its story
- `gain goat-bell`, `lose goat-bell`: this one
- `steal` takes one out of the bag of the player a scene is about (`T.`), `hand`
  gives one of the character's own away. The other player is told with
  `tell lose {I.Id}; say ...` or `tell gain {I.Id}; ...`
- `throw` drops the one a choice was about, `hold` makes the one that found no room
  the one the lines are about

Each leaves `got` (1 when there was a thing). `{I.Name}`, `{I.Gives}`, `{I.Story}`,
`{I.Id}` and numbers such as `I.Level` are about the last one. `things` is how many
are in the bag, `waiting` is 1 when one found the bag full. A section `## Bag:` with
one line like a choice makes one choice for each thing:

    ## Bag:
    - [{I.Name}. {I.Gives}](#scene-bag-look)

A chest holds 30 more, which do nothing there: `store` and `fetch` move the one a
choice was about, `empty` clears it, `stored` is how many it has, and `## Chest:` is to
the chest what `## Bag:` is to the bag. After `hold`, `store` puts the one that found the bag
full into the chest, so a full bag need not cost a thing. `I.Works` is 0 for a thing in the
bag that does nothing now (the second of two, or one for a higher level): say so in the list,
because those are the ones people want to put away:

    ## Bag:
    - [Put in: {I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-stored)

Offer the chest wherever a bag is looked at, not only where the chest stands.

`## Worn:` makes a choice for each item the character wears. `I.weapon` is 1 when a thing
is an item of `- Type: weapon`, and `owned(weapon)` is how many of that type are worn or lie
in the chest, so a shop buys only what it sells:

    ## Worn:
    - [{I.Name} ({I.Price / 2} gold)](#scene-sold) if I.weapon

`scrap` in the scene it leads to takes the item off, with what it gave.

A shop can say what the character wears now. `worn(weapon)` is 1 when an item of that type
is worn, and `worn(knife)` is 1 when the item `knife` is. `{Worn.weapon}` is the name of the
worn item of that type and `{Worn.weapon.Gives}` what it gives; both are empty when there is
none:

    >+ {worn(weapon): You fight with this now: }{Worn.weapon}{worn(weapon): , }{Worn.weapon.Gives}.
    - [Knife: attack +4 ({1 + worn(knife): 80 gold|you have it})](#item-knife)

A thing of `- Kind: relic` exists once for all players of a station, and nobody holds
two. `## Take:` makes a choice for each that can be had, `claim` takes the one a choice was
about, `## Relics:` shows all of them and who holds them. Its numbers work wherever the
character goes; `- Gives:` says it in words. Who does nothing in the game for 30 days
holds it no longer. When all are held, the one of the player who is away the longest (7 days
at least) can be taken. `- Safe: +1` hides the bag from robbers. An action with
`- Who: rescue` runs when the character would lose a fight, and the fight goes on
when it gives health back.

A thing with `- Bound: 1` belongs to whoever has it. It cannot be offered in the market,
handed over or robbed, it is not in the list robbers see and not in a sale of a chest.
`{I.Bound}` tells a choice so. It can still be thrown away.

**A market.** `## Offers:` makes a choice for each thing other players sell, `## Mine:` for
one's own offers, with `{O.Price}` and `{O.Seller}`. `buy` buys the one a choice was about,
`back` takes one's own back into the chest, `offer` offers the thing of the chest a choice was
about for `Want` gold, `scrap` takes it away. Write them in the `## Do:` of the scene
the choice leads to: each leaves `got`, and `buy` also `inbag`. `selling` is how many
offers one has, 5 at most. The seller gets nine tenths into `Bank`. A chest whose rent
(`Owe`, `Ahead`) is a week behind is sold for a tenth of the prices to whoever comes. 
`## Player:` makes a choice for each other player, who is then `T.` in the scene it leads to.

## Opponents and fights

    # Opponent: wolf
    - Name: Grey wolf
    - Group: wood
    - Level: 2
    - Health: 28
    - Attack: 15
    - Defense: 2
    - Gold: 70
    - Experience: 30
    - Description: It circles you slowly.

When the character wins, every number of the opponent except `Health`,
`Attack`, `Defense` and `Level` is added to the character: here gold and
experience. Only what the opponent block itself lists is a prize: a value
made during the fight (`B.Wind = 1`, to remember between rounds that a heavy
blow is coming) is forgotten with the fight. `- Action: name` gives the
opponent a move of its own.

    # Action: strike
    - Label: Strike
    - If: Health > 0
    ## Do:
    - dmg = max(1, Attack - B.Defense)
    - B.Health -= dmg
    - say You hit {B.Name} for {dmg}.

    # Action: bite
    - Who: opponent
    ## Do:
    - Health -= max(1, B.Attack - Defense)

**Drawings.** A fenced block of characters under `# Player` is the figure of
the character, and one under an opponent is its figure. When a fight begins
the two stand side by side, feet on one line, the character on the left, with
a bar of health under them. Many opponents can share one figure: write it once
as `# Art: wolf` with a fenced block, and give each of them `- Art: wolf`.
On a screen too narrow for both, the opponent stands alone, and a drawing
wider than the screen is left out, never folded. `B.Full` is the health the
opponent began with.

Each round the player picks an action, then the opponent answers with its own
(`Who: opponent`). `If` hides an action that cannot be used now. The fight is
won when `B.Health` reaches 0 and lost when `Health` does.

## Pictures

`- photo dragon/town` in a `## View:` shows a picture: on a phone the file
`media/dragon/town.svg`, in a terminal the picture `town` of
`stories/dragon.art`, made of coloured letters. An opponent has one with
`- Photo: dragon/wolf`. A place seen a few steps ago is not drawn again in a
terminal; `look` always draws it.

**The picture for a terminal** is drawn by hand, sign by sign, in
`tools/art/dragon.txt`. `python3 tools/art/make.py dragon letters` turns it into
`stories/dragon.art`, then `tools/embed.py` puts it into the wapp. A row is its
signs, then `§`, the colour of the row and the colour of some columns:

    @wolf mirror  @y Vw
           '.   \(@) \  § w 13-15y

`mirror`: only the left half is written (20 signs), the right half is the same
in a mirror. `@y` gives a sign one colour in the whole picture. The colours are
in `tools/art/letters.py`. How to draw so that it looks right:

- Outlines first, with signs that go the way of the line: `/ \ | _ - . ' \``.
- No letters and no `# % & 8` as grey: they are read, not seen.
- A sign may stand for a thing: `(@)` an eye, `VVVV` teeth, `[]` a window.
- The inside stays nearly empty: a few `.` and `'`. The colour does the rest.
- 40 signs wide at most, plain ASCII: a phone terminal has no blocks.

**The picture for a phone** is drawn by `tools/art/dragon_places.py` and
`dragon_beasts.py` at 800 x 560; `make.py dragon` writes `media/dragon`.

A fenced drawing made by hand works as before.

**Taking its time, in a terminal.** `- pause 2.5` lets what follows wait two and
a half seconds, so a story can hold its breath. A picture that moves: `- frame`
before the first drawing, then `- pause 2.5 again` before each next one, which
then takes the place of the one before (the rat race in Dragon). Any key goes on
at once. The game is already kept when the wait begins, so nobody leaves to undo
a bet. Use it for the few moments that count: a fight where every blow waits is
soon tiring. A phone does not wait here; it has `- race` and its pictures.

## Limits

A million lines (64 million characters), as many parts as fit in them, 1,000
values of a character, 24 choices in a scene. A script takes only the memory its
own length needs. What a station keeps of one character is 16,000 characters:
about 600 values with short names. A file with a choice that leads nowhere is refused, with the line.
A line is 600 characters when its values are filled in, what stands between `{` and
`}` is at most 480 characters, and the label of a choice 200. A long list of words
goes into a `say` line, not into a label.

## Adding a game to the wapp

Put the file in `stories/`, run `python3 tools/embed.py`, and build. The test
`sh tests/native/run.sh` loads the game and lets players pick at random.

## Trying a story while writing it

    sh tools/play.sh stories/mine.md my.save

plays the file in your own terminal, with nothing installed but a C
compiler. A number picks a choice. `look` and `stats` are as on a station,
`sleep` begins the next day, `new` begins a new character. With a save file
the character is kept between runs. A mistake in the file is told with its
line before the game starts.

## Other players

On a station many people play the same story, each with a character of their
own. A story can let them see each other, fight each other and talk.

**The card.** A `# Players` block says what everybody may see of a character:

    # Players
    - Card: Level, MaxHealth, Attack, Defense, Gold, Rested, Struck
    - Rank: T.Level * 1000 + T.Gold
    - List: {T.Name}: level {T.Level}

`Card` names the values that are shown. `T.x` is such a value of another
player, the one a line is about, and `{T.Name}` is their name: on a station the
nickname of their XPRS profile with the callsign, `Benny (X1ABCD)`. `T.Away` is how
many minutes ago they last did something.

Two more lines make a board of scores: `- If: T.Best > 0` leaves out who does
not belong on it, and `- Top: 10` shows the first ten, and below them the one
who reads with their own place. `{place}` in the `List` line is the place.
Give a day a fixed number of games that count (`# Daily` sets the number
back), or whoever plays all night wins the board.

**In a scene:**

- `## Players:` lists everybody with the `List` line, the highest `Rank` first.
- `## News:` shows the latest news. A statement `news text` adds a line.
- `## Talk:` shows what players said there lately. Where a scene has it, a
  player may type `say` and a line, and the others read it.
- `## Attack:` with one line like a choice makes one choice for every other
  player for whom the condition holds:

      ## Attack:
      - [Creep up on {T.Name}](#opponent-sleeper) if T.Away >= 10 and T.Rested == 0 -> win:#scene-won; lose:#scene-lost

  The fight is against the opponent block named, with the health (their
  `MaxHealth`), attack, defense and every other value of that card. Keep
  `T.Away >= 10` or so in the condition: a player who is at the keyboard
  cannot answer a fight.

- `## Mailbox:` with one line like a choice makes one choice for each player there are
  letters with, the newest first: the name and the beginning of the last letter, on one
  line. In the scene it leads to, `## Letters:` shows the conversation with that player.
  A letter is a private XPRS message with the labels `game` and the name of the game
  (`tag:game,dragon`). Only those, and answers to them, are shown; other mail of the person never is.
  `## Write:` with one line like a choice makes one choice for each other player:
  the next line typed goes to them, sealed. The statement `write` asks for a line to
  the player the scene is about.

`- Score:` in `# Players` is a formula for the points of a character. A station adds up
the points of all games on its billboard, and what was won today.

**A hall of the best.** `# Hall: gold` is a board of ten names, with `- Name:`,
`- Score:` (a formula) and `- Letter:` for whoever is passed, where `{mine}` and
`{theirs}` are the two scores. A name stays until somebody has more:
neither time nor a score that falls takes it away. In a scene `## Hall: gold`
shows the ten and how far it is to the next place, `## Hall:` the first of every board.
`- Total: Earned = Gold + Bank` in `# Players` makes a value that grows with every
gain and never falls.

**Letters of the game.** The statement `letter text` sends a private XPRS message to
the player a scene is about, in the name of the one who plays, who is told of it.
So whoever was robbed can answer. `## Answer:` makes a choice for the one who wrote
last. A player who does not come gets five of them at most and one about the hall,
the same player three in a day; `Quiet` on the card of a player stops them.

**Who comes, and because of whom.** `count` sets `players` (all others), `heroes` (for
whom `- Active:` of `# Players` holds, in the last 7 days), `most` (the highest that ever was)
and `was` (that number before). `remember` writes down that the player a scene is about
brought this one here, `recall` makes the lines be about them again (`got`; `asked` is 1
when the question was answered before), `forget` ends it. All three count once for each person,
also after a new beginning.

**Stars and harder monsters.** Two more lines of `# Players`:

    - Star: Stars
    - Harder: Stars * 10

`Star` names the value that counts the stars of a character (it must be on the card). They
stand behind the name wherever it is shown, also in news and letters: `Benny (X1ABCD) (3*)`.
In a terminal the stars are white up to 9, blue from 10, green from 20, then yellow, orange,
red, pink and cyan from 70, so the mark never grows longer. `Harder` is a formula in
percent: every opponent that is not a player gets so much more health and attack for this
character.

**Once a day.** `meet` in the `do` of an `## Attack:` line marks the player the line is
about. `T.Met` is then 1 until the next day, also after a new login.

**The book.** `note You won against {T.Name}.` writes a line into the book of the character,
with its day. `## Book:` shows the last twenty: `Today: ...`, `Yesterday: ...`,
`3 days ago: ...`. For another player the day is named before a `|`:
`tell note {Day}|{Name} challenged you, and won.` What was left for a player with `tell`
is shown under the heading `News for you:`.

**The year of a character.** `mark 1` writes down that something was done today, and
`mark 1, 5` does it on each of the last five days. `## Year:` draws the last weeks as a
picture: a row for each day of the week, a column for each week, the newest on the right,
and the more marks a day has the brighter its sign (`.` none, `-` one, `+` two to six, `*`
seven to fourteen, `#` more), with a line under it that says so. So one mark for coming and one for each fight shows both.
`marked(30)` is on how many of the last 30 days there is a mark. 53 weeks are kept, one
character for each day, and `renew` leaves them. `{date BestDay}` writes a day as a date:
`3 December 2026`. How long a run is, the story counts itself: see `# Daily` of Dragon.

**The character sheet** (the key `x`) shows the values of `# Player`, what is worn and the bag.
The lines of a `# Sheet` block run after them, to say where more can be read.
With lines such as `- pair Health: {Health} of {MaxHealth}` or
`- if Gems > 0: pair Gems: {Gems}` in it, those are shown in place of the values of
`# Player`: give the numbers names a player understands, and keep the counters of the
story (and what is still a secret) out of sight.

**After the fight** the scenes it leads to still know the other player:

- `T.Gold -= 50` changes their card at once, for everybody who looks.
- `tell Gold -= 50; say {Name} robbed you.` leaves statements for them. They
  run for that player the next time they do something, so their real gold
  changes and they read the line. What stands in `{}` is filled in now, with
  the values of the one who writes.

A story alone on a phone has no other players: the lists are empty and no
attack is offered.

## On a phone

The same script is played on a phone by tapping, with nothing to add: words,
drawings, both healths of a fight and every choice as a button. A label with a
sentence behind it, `[Biscuit. Pays 4 times](...)` or `[Guard (a blow hurts less)](...)`,
becomes a button with a line under it. No button shows a number: that is for a terminal. Character, Say something and
Back or Leave (`x`, `t` and `0` there) are always at the bottom. On a keyboard the
keys of a terminal work all the same. All choices stand on one page, however many there are. The name of
the page is its coloured heading (`>|yellow THE FOREST`, in capitals). Since
0.19.0 this is how the app plays on the station, with the character SSH opens.
A few things make it a better screen:

- At the top of the script: `# Short:` one line for the tile, `# Name:` a short
  name for the title bar when the title is long, `# Color: #1D4ED8`,
  `# Picture: media/covers/name.svg`.
- `# Screen` says what stands on every page:
  `- chips {Gold} Gold, {Level} Level` and `- meter Health|{Health}|{MaxHealth}`.
- `## View:` in a scene, for a screen only. The drawing of that scene is then
  left to the terminal. Each line may begin with `if ...:`
  - `- title Which rat is yours?`
  - `- pic media/track.svg`, a colour after it paints `#RUNNER` in the picture
  - `- cards 7 hearts, back`
  - `- range 1 100 {Low} {High}` and `- dots {Tries} 5 Tries left`
  - `- race 6000 {Won} {Mine} #C2410C Bolt, #B45309 Biscuit`: the time it takes, who
    wins, who is mine; everything after it waits for the finish
  - for `## Ask:` `- number 50 Guess` (where it starts, the button),
    `- quick 5, 10, {Coins}` and `- zero Pick another` (a button that answers 0)
  - for `## Choice:` `- buttons 2 arrow_upward arrow_downward` (side by side, with
    icons) and `- colors #C2410C #B45309`
- `>| text` is for the terminal only (a picture made of letters), and
  `>|green text` in a colour: red, green, yellow, blue, pink, cyan, orange,
  grey. `say|green text` is the same in a list of statements. `>+ text`,
  `>- text`, `say+` and `say-` are good and bad news.
- What is asked by `## Ask:` stands above the number, without its last sentence
  when that begins with `Type 0`: there is a button for it.
- `## Year:` is drawn in squares, a column for each week.
- Words that only make sense at a keyboard (`type say ...`) go in a `>|` line.
- `shared` is 1 where many people play on one machine and 0 on a phone: use
  `if shared` for the board, the talk and everything that needs other players.
