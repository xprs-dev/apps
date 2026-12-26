# Plan: the bag, the chest and the market in Dragon

Asked for by the owner on 2026-12-26, with the decisions of the same day. **Steps 1 and
2 are built** (Games 0.10.0: the bag, 30 things, theft in the camp, nicknames; 0.11.0: the
chest with rent, the post office), and step 4 in another way (0.12.0: five wonders that only who
kills the dragon can take, one for each player); the market is not. Until it is, an unpaid chest is lost
after 14 days without a yard sale, and old weapons go back to the shop. What the owner decided is marked with (o); the rest is proposed.

## The bag: 8 things you carry (o)

- What is in the bag works: attack, defense, luck, critical blows and health are
  added up (o). The same thing twice counts once, or eight equal rings would be
  the only sensible bag.
- **It can be stolen (o).** A player who robs you in the camp and wins takes your gold, as
  today, and one thing out of your bag, by chance. Never more than one in a
  robbery. A room in the tavern keeps you safe, as today.
- A robber who loses leaves one of their own things with you, by the same chance.
- Monsters steal nothing, only people do. The man in black may be an exception.
- Weapon and armour in use are not in the bag and are not stolen.
- Potions keep their own place (5) and do not count as things.

**Critical blows** were there as perfect hits: a blow that counts double, 8 in a hundred
and one more for each point of luck. Things now add to it, and 40 is the most.

## The chest in the tavern: 30 things (o)

- Safe from robbers. What lies in it does not work (o).
- **Rent (o):** 10 x level x level gold a day: 10 at level 1, 250 at level 5, 1,000 at
  level 10. It is taken from the bank each day by itself, then from the gold you
  carry. Up to 30 days can be paid ahead, for a holiday.
- An old sword or armour goes into the chest when there is room. Today it is
  sold back for half its price without a question; that stays as a choice.

**When the rent is not paid (o):**

| Day | What happens |
|---|---|
| 1 to 7 | the chest is locked, and a line at every visit says what is owed. Paying opens it |
| 8 to 14 | yard sale: everything stands in the market for a tenth of its worth. Whoever comes first has it. The owner can still pay, and keeps what is left |
| after 14 | what nobody took is gone for ever |

The gold of the yard sale pays the debt; what is over goes to the bank account
of the owner.

## The market in the town square (o)

- Only what is in the chest can be offered, with a price of your own. It stays in the chest
  while it is for sale and cannot be used (o). It can be taken back at any time.
- Anything can be sold: rings, swords, shields, armour (o).
- What is bought goes into the bag or the chest of the buyer; with no room in
  either, no sale.
- The gold goes to the bank account of the seller, with a line to read.
- Prices from a quarter of the worth to four times; for the very rare things there is no upper
  limit. The market keeps a tenth.
- From level 3. An offer shows the callsign of the seller.
- **Sending gold** to a player at the bank: from level 3, and nobody receives more than 500 x level a day.

## The things

Each has a name, a short story that is read when it is found and when it is looked at, and a
level from which it works. How strong: a full bag of good things for a level adds
about a quarter to what weapon and armour give. More, and nobody would need a
better sword.

Four kinds: common (every few days), good (about once a week), rare (once a
month), and **one of a kind**.

| Thing | Gives | Its story in short |
|---|---|---|
| Copper ring | attack | Somebody scratched a name on the inside, and scratched it out again |
| Rope belt of Old Ben | defense | He says it saved his life. He does not say how |
| Goat bell | luck | The goat is gone. The bell still rings when something is behind you |
| Wolf tooth on a string | critical | Not from a wolf you killed. That one was bigger |
| Baker's glove | health | It smells of bread. You feel better at once |
| Tin medal | defense | For courage, it says. It was found under a bed |
| Red scarf | luck, critical | Lucia lost one like this. She does not ask for it back |
| Miner's lamp | critical | It burns without oil. The miners would not touch it |
| Black glass earring | attack, critical | You hear the sea in it. There is no sea here |
| Knight's spur | attack, defense | The other one is still on the knight |
| Hermit's button | all, a little | He gave it to you without a word, and laughed for an hour |
| Bridge toll coin | luck | It comes back into your pocket when you spend it |

About 30 to begin with, some found in one place only: the mine, the pond, the
grave, the fight with the man in black.

**One of a kind.** Only one of each exists on a station. Whoever has it is named on the
news board, and everybody can try to rob it or buy it:

| Thing | Gives | Its story in short |
|---|---|---|
| The Ring that Counts | critical 12 | It grows warmer with each fight you win. It was very warm when you found it |
| Tear of the First Dragon | defense and health | She cried once, they say. The stone is still hot |
| The Thief's Left Hand | luck 10, and nothing is stolen from this bag | A glove. You hope it is a glove |
| Crown of Nobody | attack and defense | Every king who wore it is forgotten. You have already forgotten where you found it |
| The Last Candle | once a day you stand up again after a lost fight | It has burned since the first night of the town |

A one of a kind thing that its owner does not carry into a fight for 30 days
goes back into the world, or the one who stopped playing would keep it for ever.

## Names, and talking to each other (o)

- Everywhere a player is named (the board, the news, the camp, the market, the
  long table) stands the nickname with the callsign: `Benny (X1ABCD)`; without a
  nickname the callsign alone. The nickname is the one of the XPRS profile, never
  one made up for the game: two people may use the same, so the callsign always
  stays beside it.
- From an offer, the board, a robbery or the long table: **Write to Benny**. What is written is an
  ordinary private XPRS message, sealed, from their callsign. It arrives in Chat
  on the phone too, and the other one can answer from there. The game only
  makes it easy: the line is typed in the game, and the letters between the two
  are shown there.
- The post office of Greenhill, in the town square, shows who wrote and what is new.
- The game never writes to anybody by itself, and says each time that the words go
  to a real person. One message a minute, as everywhere in the terminal.
- The long table stays the place where all players of the station talk.

## What has to be built

1. **Things in the story language:** counted, in bag or chest, by kind and chance. The state of
   a character has room for 96 numbers today, of which Dragon uses most, so things
   get a list of their own.
2. **A sale in one step, in the station.** Today each game writes the shared texts by
   itself, so two buyers at the same moment could both succeed, and a one of a
   kind ring would exist twice. The station does it as one act: take this offer if it is
   still there. A general ability for every wapp.
3. **Rent and yard sale without the owner:** worked out when anybody opens the market, so
   nothing has to run at night.
4. On a phone there are no other players: bag and chest work, the market is a trader with changing goods.

5. **The nickname and the letters** asked from the station by the wapp, with the verbs that exist
   (`hal_xprs_names`, `hal_xprs_post`, `hal_xprs_history`).

## Steps

| Step | What players get |
|---|---|
| 1 | the bag, 30 things with their stories, critical blows, theft of one thing in the camp |
| 2 | the chest with rent |
| 3 | the market, the yard sale, sending gold |
| 4 | the five that exist once |

Names come with step 1, the post office with step 2.

Each step is played through before the next, and a test plays 120 days with and without things
to see that nobody becomes too strong.

## To decide

1. May the owner of an unpaid chest still save it during the yard sale? Suggested: yes.
2. May a robber who loses also lose a thing? Suggested: yes, or robbing has no risk.
