# Title: The Wyrm of Cinder Peak
# About: A town under a burning mountain. Fight in the wood, rise through twelve levels, and climb the peak to slay the dragon.
# Color: #9A3412
# Picture: media/covers/cinder.svg
# Name: Cinder Peak
# Short: Fight in the wood, rise through twelve levels and slay the dragon.
# Start: start

# Player
```
         ___
        |===|       
        |___|       
  ___  /#####\       
 | | |//#####\\      
 |(o)|/ ##### \\     
 | | |  ^^^^^  &[=======
  \_/   |#|#|         
        |_|_|         
        [ | ] 
```
- Level: 1
- Health: 20
- MaxHealth: 20
- Attack: 10
- Defense: 1
- Gold: 60
- Bank: 0
- Experience: 0
- Need: 100
- Fights: 0
- Skill: 0
- Potions: 0
- Gems: 0
- Luck: 0
- Charm: 0
- Raids: 2
- Lore: 0
- Renown: 0

# Screen
- meter Health|{Health}|{MaxHealth}
- chips {Level} Level, {Gold} Gold, {Fights} Fights left, {Potions} Potions

# Players
- Card: Level, MaxHealth, Attack, Defense, Gold, Kills, Renown, Rested, Struck
- Rank: T.Renown * 1000000 + T.Level * 10000 + T.Kills
- List: {T.Name}: level {T.Level}, {T.Kills} beasts slain, the dragon {T.Renown} times

# Daily
> A new day begins in Harrowmere.
- Fights = 15
- if Rested: Fights += 3
- if Rested: say You slept in a real bed. You have strength for three more fights today.
- Rested = 0
- Skill = 1 + Level / 5
- Song = 0
- Dice = 3
- Races = 3
- Arm = 0
- Flirted = 0
- Raids = 2
- Tried = 0
- Bounty = 3 + Level / 2
- BountyPaid = 0
- if Bank > 0: Bank += Bank / 20
- if Health < MaxHealth / 2: Health = MaxHealth / 2

# Scene: start
```
                 /\
                /  \      .
           /\  / ^^ \    /|\
          /  \/      \  / | \
     ____/            \/  |  \____
```
> Smoke has risen from Cinder Peak for three winters. The old people of
> Harrowmere say a dragon sleeps under the mountain, and that it sleeps
> badly. Cattle go missing. Then shepherds. Then a whole caravan.
>
> You came to this town with a borrowed blade and sixty coins. Old Rook,
> who trains fighters in the yard behind the smithy, looked at you once
> and said: "You will do. Which kind of fighter are you?"

## Choice:
- [The Blade. I hit hard, and once a day I hit much harder.](#scene-square) do Path = 1; Attack += 2
- [The Warden. I stand firm, and my shield can stun a foe.](#scene-square) do Path = 2; MaxHealth += 6; Health += 6
- [The Shade. I am lucky, and I can vanish with a purse.](#scene-square) do Path = 3; Luck += 5

# Scene: square
```
                                  (  )   (
                                   )  ) (  )
                                  (  (   )
                                 _,-'``'-._
                              _,'  /\  \   `._
            +              _,'   ,'  `.  \     `._
           /|\          _,'    ,'      `.  `.     `._
     ,-.  /_|_\  ,-.  ,'  __,-'          `-.,__      `.
  __/___\_|   |_/___\____/__\____,--.________/\_________
  |  _  | | A | |  _  |  ___  |  |  |  ___  | /\ |  _  |
  |_|_|_|_|_H_|_|_|_|_|_|___|_|__|__|_|___|_|/__\|_|_|_|
```
> You stand in the town square. Level {Level}, health {Health} of {MaxHealth}, {Gold} gold.
> You can fight {Fights} more times today.

## Do:
- if Experience >= Need and Level < 12 and Tried == 0: say Old Rook nods at you from the yard. You are ready for your next master.

## Choice:
- [Walk into the Darkwood](#scene-darkwood)
- [Go down into the Sunken Mine](#scene-mine) if Level >= 4
- [Visit the training yard of Old Rook](#scene-yard)
- [The ironmonger: weapons](#scene-weapons)
- [The armourer](#scene-armour)
- [The hut of the healer](#scene-healer)
- [The counting house](#scene-bank)
- [The Crooked Lantern inn](#scene-inn)
- [Read the notice board](#scene-board)
- [Go out to the fields where fighters sleep](#scene-fields) if shared
- [Find the hermit who trades in gems](#scene-hermit) if Gems > 0 or Level >= 4
- [Climb Cinder Peak](#scene-peak) if Level >= 12

# Scene: darkwood
```
          ,@@@,                 ,@@@@,          ,@@,
        ,@@@@@@@,     ,@@@,   ,@@@@@@@@,      ,@@@@@@,
   ,@@, @@@@@@@@@   ,@@@@@@@, @@@@@@@@@@  ,@@,@@@@@@@@
  @@@@@@`@@@@@@@' , @@@@@@@@@ `@@@@@@@@' @@@@@@`@@@@@'
  `@@@@'   |||   /|\ `@@@@@@'    ||||    `@@@@'  |||
    ||     |||  /_|_\   |||      ||||      ||    |||
 ___||_____|||____|_____|||______||||______||____|||____
```
> The Darkwood begins where the last field ends. The path is narrow and
> the trees lean over it. Health {Health} of {MaxHealth}. Fights left today: {Fights}.

## Do:
- if Fights <= 0: say Your arms are heavy. You cannot fight again before tomorrow.

## Choice:
- [Look for a fight](#scene-hunt) if Fights > 0 do Fights -= 1
- [Drink a healing potion ({Potions} left)](#scene-darkwood) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
- [Return to town](#scene-square)

# Scene: hunt
## Random:
- 35% [The smell of old smoke hangs between the trees.](#scene-tale-caravan) if Tale == 0 and Level >= 2
- 35% [Somebody is crying, very quietly, close by.](#scene-tale-boy) if Tale == 1 and Level >= 4
- 35% [A grey light flickers deep in the wood, where no path leads.](#scene-tale-shrine) if Tale == 2 and Level >= 7
- 35% [The trees open on a hill you have never seen before.](#scene-tale-grave) if Tale == 3 and Level >= 10
- 3% [A bent figure sits on a stump beside the path.](#scene-beggar)
- 3% [Your foot strikes something under the leaves.](#scene-cache)
- 2% [You hear water between the trees.](#scene-pond)
- 3% [The ground gives way under you!](#scene-snare)
- 3% [A handcart stands under an oak, and a small man waves at you.](#scene-pedlar)
- 2% [A stone face, green with moss, looks out of the bank.](#scene-idol)
- 2% [Somebody groans in the bracken.](#scene-traveller) if Helped < 3
- 2% [A hooded rider waits where two paths cross.](#scene-rider) if Level >= 3

## Fight:
- [You leave the path. Something moves between the trees ahead.](#fight-wood) -> win:#scene-wood-won; lose:#scene-slain; flee:#scene-darkwood

# Scene: wood-won
## Do:
- Kills += 1
- was = Bounty
- if Bounty > 0: Bounty -= 1
- if was == 1: say You have earned the bounty of today. Claim it at the notice board.
- if Experience >= Need and Level < 12: say You have learned all this level can teach. Old Rook is waiting.

> You wipe your blade. Health {Health} of {MaxHealth}, {Gold} gold, experience {Experience} of {Need}.

## Choice:
- [Look for another fight ({Fights} left)](#scene-hunt) if Fights > 0 do Fights -= 1
- [Drink a healing potion ({Potions} left)](#scene-wood-rest) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
- [Go back to the path](#scene-darkwood)
- [Return to town](#scene-square)

# Scene: wood-rest
> The potion is bitter and warm. Health {Health} of {MaxHealth}.

## Choice:
- [Look for another fight ({Fights} left)](#scene-hunt) if Fights > 0 do Fights -= 1
- [Go back to the path](#scene-darkwood)
- [Return to town](#scene-square)

# Scene: slain
## Do:
- lost = Gold / 2
- Gold -= lost
- Health = 1
- Fights = 0

```
                   _.---._
                 .'       `.
                /   HERE    \
                |           |
                |  ALMOST   |
                |           |
                |   LIES    |
          ,  .  |           |   .  ,
       \\|//\\|/|___________|\|//\\|//
```
> Darkness. Then the smell of herbs, and a low roof above you.
> Somebody carried you to the hut of the healer. Half of the gold you
> carried is gone: {lost} coins. What you kept in the counting house is safe.
> You will not fight again today.

## Choice:
- [Get up slowly](#scene-square)

# Scene: beggar
## Do:
- Fights += 1

> An old beggar looks up. "A coin for one who has seen better days?"

## Choice:
- [Give {10 * Level} gold](#scene-beggar-thanks) if Gold >= 10 * Level do Gold -= 10 * Level; Luck += 1
- [Walk on](#scene-darkwood)

# Scene: beggar-thanks
> The beggar closes a thin hand over the coins. "Fortune remembers," he
> says. When you look back from the path the stump is empty.
> You feel luckier.

## Choice:
- [Go on](#scene-darkwood)

# Scene: cache
## Do:
- found = 40 * Level + random(0, 40 * Level)
- Gold += found
- Fights += 1

> A rotten leather bag, left by somebody who never came back for it.
> Inside are {found} gold coins.

## Choice:
- [Take them and go on](#scene-darkwood)

# Scene: pond
## Do:
- Health = MaxHealth
- Fights += 2

> A clear pond lies in a hollow, and small lights drift above it. You
> drink. Every wound closes, and you feel fresh enough for one more fight.

## Choice:
- [Go on](#scene-darkwood)

# Scene: snare
## Do:
- hurt = max(1, MaxHealth / 6)
- Health = max(1, Health - hurt)
- Fights += 1

> A pit, dug by a hunter and long forgotten. You climb out bruised.
> You lose {hurt} health.

## Choice:
- [Go on, more carefully](#scene-darkwood)

# Scene: pedlar
## Do:
- Fights += 1
- price = 18 * Level

> "Potions! Charms! Honest prices, nearly!" The pedlar opens a tray.
> "For you, a healing potion at {price} gold. The healer asks {30 * Level}."
> You carry {Gold} gold and {Potions} potions.

## Choice:
- [Buy one potion ({18 * Level} gold)](#scene-pedlar-deal) if Potions < 5 and Gold >= 18 * Level do Gold -= 18 * Level; Potions += 1
- [Buy a lucky charm ({60 * Level} gold)](#scene-pedlar-deal) if Gold >= 60 * Level do Gold -= 60 * Level; Luck += 1
- [Walk on](#scene-darkwood)

# Scene: pedlar-deal
> "A pleasure!" He bites the coin, bows, and pushes his cart away between
> the trees faster than seems possible. You carry {Gold} gold, {Potions} potions.

## Choice:
- [Go on](#scene-darkwood)

# Scene: idol
## Do:
- Fights += 1

> An old idol of the wood, older than the town. Somebody still leaves
> acorns in its lap. Its stone hands are cupped, as if waiting.

## Choice:
- [Leave {20 * Level} gold in its hands](#scene-idol-gift) if Gold >= 20 * Level do Gold -= 20 * Level
- [Take the acorns. Who would know](#scene-idol-theft)
- [Walk on](#scene-darkwood)

# Scene: idol-gift
## Do:
- r = random(1, 3)
- if r == 1: MaxHealth += 2
- if r == 1: Health += 2
- if r == 1: say A warmth goes through you, as after a good meal. You are a little tougher: health {MaxHealth}.
- if r == 2: Health = MaxHealth
- if r == 2: say Moss and quiet. When you walk on, nothing hurts.
- if r == 3: say Nothing happens. A bird laughs at you from a branch.

## Choice:
- [Go on](#scene-darkwood)

# Scene: idol-theft
## Do:
- Luck = max(0, Luck - 2)
- Gold += 5 * Level

> Under the acorns are a few small coins: {5 * Level} gold. As you walk
> away a root catches your foot, a branch whips your face, and it begins
> to rain on you alone. You feel less lucky.

## Choice:
- [Go on, quickly](#scene-darkwood)

# Scene: traveller
## Do:
- Fights += 1

> A woman in a torn travelling cloak lies against a tree with a bad
> wound in her side. "Wolves," she says. "I can pay. Not now. But I pay."

## Choice:
- [Give her one of your potions](#scene-traveller-helped) if Potions > 0 do Potions -= 1; Helped += 1
- [Carry her to the healer. It costs you two fights](#scene-traveller-helped) if Fights >= 2 do Fights -= 2; Helped += 1
- [You cannot help her now](#scene-darkwood)

# Scene: traveller-helped
## Do:
- Luck += 1
- if Helped == 1: Gold += 150 * Level
- if Helped == 1: say She is a courier of the counting house. Next morning a clerk brings you {150 * Level} gold "for services".
- if Helped == 2: MaxHealth += 5
- if Helped == 2: Health += 5
- if Helped == 2: say She is a herb woman. She shows you which leaves to chew before a fight. Health +5 for good.
- if Helped == 3: Defense += 2
- if Helped == 3: say She is the widow of a smith, and she mends the weak place in your armour as thanks. Defense +2.

> You did a good thing, and the wood seems a little kinder for it.

## Choice:
- [Go on](#scene-darkwood)

# Scene: rider
## Do:
- Fights += 1
- stake = 100 * Level

> The rider throws back the hood: a duellist, young, bored, very sure.
> "A wager. Three passes with blunted steel, {stake} gold on it.
> Or are the fighters of Harrowmere only good against rats?"

## Choice:
- [Accept the wager ({100 * Level} gold)](#fight-rival) if Gold >= 100 * Level do Gold -= 100 * Level -> win:#scene-rider-won; lose:#scene-rider-lost; flee:#scene-rider-lost
- [Decline and walk on](#scene-darkwood)

# Scene: rider-won
## Do:
- Gold += 100 * Level
- Health = max(Health, MaxHealth / 2)

> The duellist sits in the leaves, laughing. "Well. Well! Take it, you
> have earned it twice." Your stake comes back with as much again, and
> the rider salutes you and rides on.

## Choice:
- [Go on](#scene-darkwood)

# Scene: rider-lost
## Do:
- Health = max(Health, MaxHealth / 3)

> Blunted steel still hurts. The rider helps you up, takes the purse
> with your stake, and bows from the saddle. "Another day, perhaps."
> It was only a wager: you keep the rest of your gold, and your day.

## Choice:
- [Go on, sore](#scene-darkwood)

# Scene: tale-caravan
## Do:
- Fights += 1
- Tale = 1

```
          ____________
     ____/__|__|__|__/|      . '  .
    |  _   CARAVAN   ||    '  ) (  .
    |_(_)_________(_)_|     (  )  )
```
> Six wagons stand in a clearing, burnt down to the iron. This is the
> caravan the town has been waiting for since autumn. No fire from a
> torch does this: the wheel rims have run like wax.
>
> There are no bodies. There are tracks of many feet in soft boots,
> and they all lead toward the mountain.

## Choice:
- [Search the wagons for what is left](#scene-tale-caravan-loot)
- [Follow the tracks for a while](#scene-tale-caravan-tracks)

# Scene: tale-caravan-loot
## Do:
- found = 120 + random(0, 80)
- Gold += found

> Under a fallen axle you find the strongbox of the caravan master,
> cracked open by the heat. {found} gold coins, black with soot.
> Beside it lies a strip of grey cloth, torn from a robe.

## Choice:
- [Go back to the path](#scene-darkwood)

# Scene: tale-caravan-tracks
## Do:
- Lore += 1
- Luck += 1

> The tracks climb for a mile and stop at a flat stone. Somebody has
> scratched a sign in it: a ring with a flame inside. You have seen that
> sign before, chalked small on a door in Harrowmere.
> People walked away from this fire. Somebody led them.
> You understand a little more. (Lore {Lore})

## Choice:
- [Go back to the path](#scene-darkwood)

# Scene: tale-boy
## Do:
- Fights += 1

> A boy of perhaps ten sits pressed into a hollow oak. He holds a
> shepherd crook like a spear. "They took my father up the mountain,"
> he whispers. "The grey ones. They are still looking for me."
>
> Behind you a branch breaks. A man in a grey robe steps out of the
> fern with a hooked knife. He looks at the boy, then at you.

## Choice:
- [Stand between them](#opponent-ashhunter) -> win:#scene-tale-boy-won; lose:#scene-slain; flee:#scene-darkwood
- [This is not your fight. Walk away](#scene-darkwood)

# Scene: tale-boy-won
## Do:
- Tale = 2
- Lore += 1
- Defense += 3
- Kills += 1

> The boy is called Edrin. On the way back to town he tells you what he
> saw: grey robes driving cattle and people up to the cave, and singing
> to something inside it. "They feed it," he says. "They want it bigger."
>
> His uncle is the armourer. The man says nothing for a long time, then
> takes a steel collar and two plates from his own wall and rivets them
> to what you wear. Defense +3. (Lore {Lore})

## Choice:
- [Return to the square](#scene-square)

# Scene: tale-shrine
## Do:
- Fights += 1

```
               (
                )  (
            ___(____)___
           |  ASH SHRINE |
          _|_____________|_
```
> A ring of standing stones, and in it an altar heaped with warm ash.
> Scrolls lie on a bench beside it. A priest in grey kneels with his
> back to you, feeding bones to a small fire, and sings to the mountain.

## Choice:
- [Break the altar](#opponent-ashpriest) -> win:#scene-tale-shrine-won; lose:#scene-slain; flee:#scene-darkwood
- [Take a scroll quietly and leave](#scene-tale-shrine-read)

# Scene: tale-shrine-read
## Do:
- Tale = 3
- Lore += 1

> You are gone before he turns. The scroll is a hymn, but hymns tell
> the truth about their gods: "It draws the breath of the mountain, and
> the chest of it shines, and then is the burning. Blessed are they who
> kneel behind stone." Something draws breath before it burns.
> (Lore {Lore})

## Choice:
- [Go back to the path](#scene-darkwood)

# Scene: tale-shrine-won
## Do:
- Tale = 3
- Lore += 2
- Frost += 1
- Kills += 1

> The priest falls across his own altar. Among the scrolls you read how
> the wyrm draws a long breath, and its chest shines, before it burns.
> And under the bench, packed in straw, is a vial so cold that it
> smokes: water from the ice caves, kept to quiet the god if it should
> turn on its servants. You take it. (Lore {Lore}, one vial of frost water)

## Choice:
- [Go back to the path](#scene-darkwood)

# Scene: tale-grave
## Do:
- Fights += 1
- Tale = 4

> A single grave on a bare hill, and a sword driven into the earth at
> its head, rusted to the hilt. The stone says: ALDRIC, WHO WENT UP.
>
> A voice like wind in dry grass: "Another one. Tell me then, before
> you follow me. What does it do before it burns?"

## Choice:
- [It draws a long breath, and its chest shines](#scene-tale-grave-right) if Lore >= 2
- [I do not know](#scene-tale-grave-wrong)
- [It roars](#scene-tale-grave-wrong) if Lore < 2

# Scene: tale-grave-right
## Do:
- Attack += 15
- Luck += 2

> "Yes. I learned that too late." The rust runs off the old sword like
> water, and under it the steel is bright. "I cannot lift it any more.
> Take the edge of it with you." Your own weapon is suddenly lighter
> in your hand, and sharper. Attack +15.

## Choice:
- [Bow to the grave and go](#scene-darkwood)

# Scene: tale-grave-wrong
## Do:
- Lore += 2

> "Then listen, and live longer than I did. It draws a long breath, and
> its chest shines, and then it burns. When you see that, do not strike.
> Get behind your guard." The voice fades. The sword stays in the earth.
> (Lore {Lore})

## Choice:
- [Bow to the grave and go](#scene-darkwood)

# Scene: mine
```
              __________
          ___/    __    \___
         /       /  \       \
        |       |    |       |    SUNKEN MINE
        |_______|____|_______|
           ====   ====   ====
```
> The Sunken Mine was closed when the first miners did not return. The
> things below are stronger than the beasts of the wood, and some of them
> carry gems. Each descent costs the strength of two fights.
> Health {Health} of {MaxHealth}. Fights left today: {Fights}. Gems: {Gems}.

## Choice:
- [Light a lamp and go down](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine
- [Drink a healing potion ({Potions} left)](#scene-mine) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
- [Return to town](#scene-square)

# Scene: mine-won
## Do:
- Kills += 1
- was = Bounty
- if Bounty > 0: Bounty -= 1
- if was == 1: say You have earned the bounty of today. Claim it at the notice board.

> Something glitters in the dust where it fell. Gems in your pouch: {Gems}.
> Health {Health} of {MaxHealth}, experience {Experience} of {Need}.

## Choice:
- [Go deeper](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine
- [Climb back to the entrance](#scene-mine)
- [Return to town](#scene-square)

# Scene: yard
```
              O              O
         \   /|\            /|\   /
          `-- | --o      o-- | --'
             / \            / \
       ==============================
```
> Old Rook sits on an upturned barrel with a cup of something hot.
> "Experience {Experience}. You need {Need} to face the next one."

## Do:
- if Level >= 12: say "I have nothing left to teach you," he says. "Only the peak remains."
- if Level < 12 and Experience < Need: say "Not yet. Go back to the wood."
- if Level < 12 and Experience >= Need and Tried == 1: say "One challenge a day. Come back tomorrow."
- if Level < 12 and Experience >= Need and Tried == 0: say "You are ready. Step into the ring."

## Choice:
- [Step into the ring](#fight-master) if Level < 12 and Experience >= Need and Tried == 0 do Tried = 1 -> win:#scene-raised; lose:#scene-humbled; flee:#scene-yard
- [Return to the square](#scene-square)

# Scene: raised
## Do:
- Level += 1
- MaxHealth += 8 + 4 * Level
- Health = MaxHealth
- Attack += 4 + 2 * Level
- Defense += 1 + Level / 2
- Skill = 1 + Level / 5
- Tried = 0
- if Level == 2: Need = 890
- if Level == 3: Need = 3300
- if Level == 4: Need = 9600
- if Level == 5: Need = 22000
- if Level == 6: Need = 46000
- if Level == 7: Need = 86000
- if Level == 8: Need = 150000
- if Level == 9: Need = 270000
- if Level == 10: Need = 440000
- if Level == 11: Need = 690000
- if Level == 12: Need = 0

```
               \   |   /
            ---  LEVEL UP  ---
               /   |   \
```
> The yard is silent, and then Old Rook laughs out loud.
> "Level {Level}! Stand up straight. You have earned it."
> You are stronger: health {MaxHealth}, attack {Attack}, defense {Defense}.

## Do:
- news {Name} has beaten a master and stands at level {Level}.
- if Level == 4: say "The Sunken Mine is open to you now. And look for the hermit: he pays in strength for gems."
- if Level == 12: say "There is nobody left in this yard who can stand against you. Climb the peak."

## Choice:
- [Return to the square](#scene-square)

# Scene: humbled
## Do:
- Health = max(1, MaxHealth / 4)

> You lie in the dust of the ring and look at the sky.
> "Better than last time," says Old Rook. "Tomorrow, again."

## Choice:
- [Limp back to the square](#scene-square)

# Scene: weapons
```
            />________________________________
      [#####[]________________________________>
            \>
```
> Racks of iron line the walls. The ironmonger takes your old weapon back
> for half its price. You carry {Gold} gold.

## Choice:
- [Knife: attack +4 (80 gold)](#item-knife)
- [Hatchet: attack +10 (300 gold)](#item-hatchet)
- [Short sword: attack +20 (900 gold)](#item-shortsword)
- [Mace: attack +34 (2400 gold)](#item-mace)
- [Long sword: attack +52 (6000 gold)](#item-longsword)
- [War axe: attack +74 (14000 gold)](#item-waraxe)
- [Halberd: attack +100 (30000 gold)](#item-halberd)
- [Flamberge: attack +130 (60000 gold)](#item-flamberge)
- [Have your weapon honed: attack +3 for good ({400 * Level * (Honed + 1)} gold)](#scene-weapons) if Level >= 3 and Honed < Level and Gold >= 400 * Level * (Honed + 1) do Gold -= 400 * Level * (Honed + 1); Honed += 1; Attack += 3
- [Return to the square](#scene-square)

# Scene: armour
```
          _____________
         |  _________  |
         | |    +    | |
         | |   +++   | |
          \ \   +   / /
           \ \_____/ /
            \_______/
```
> The armourer measures you with one look. Old armour is taken back for
> half its price. You carry {Gold} gold.

## Choice:
- [Padded coat: defense +2 (80 gold)](#item-padded)
- [Leather: defense +5 (300 gold)](#item-leather)
- [Ring mail: defense +9 (900 gold)](#item-ringmail)
- [Scale: defense +14 (2400 gold)](#item-scale)
- [Chain: defense +20 (6000 gold)](#item-chain)
- [Plate: defense +27 (14000 gold)](#item-plate)
- [Wyrmscale: defense +35 (30000 gold)](#item-wyrmscale)
- [Rune plate: defense +44 (60000 gold)](#item-runeplate)
- [Have your armour fitted: defense +2 for good ({400 * Level * (Fitted + 1)} gold)](#scene-armour) if Level >= 3 and Fitted < Level and Gold >= 400 * Level * (Fitted + 1) do Gold -= 400 * Level * (Fitted + 1); Fitted += 1; Defense += 2
- [Return to the square](#scene-square)

# Scene: healer
```
            ( )
           (   )        .-.
            ) (        (   )
          __|_|__       `-'
         |   +   |    ~ herbs ~
         |_______|
```
> The hut smells of smoke and bitter leaves. The healer asks {Level} gold
> for each point of health. Health {Health} of {MaxHealth}. You carry {Gold} gold
> and {Potions} potions.

## Choice:
- [Heal every wound ({(MaxHealth - Health) * Level} gold)](#scene-healer) if Health < MaxHealth and Gold >= (MaxHealth - Health) * Level do Gold -= (MaxHealth - Health) * Level; Health = MaxHealth
- [Heal as much as your gold allows](#scene-healer) if Health < MaxHealth and Gold < (MaxHealth - Health) * Level and Gold >= Level do heal = Gold / Level; Health += heal; Gold -= heal * Level
- [Buy a healing potion ({30 * Level} gold)](#scene-healer) if Potions < 5 and Gold >= 30 * Level do Gold -= 30 * Level; Potions += 1
- [Return to the square](#scene-square)

# Scene: bank
```
          ___________________
         /___________________\
          ||   ||   ||   ||
          ||   ||   ||   ||
         _||___||___||___||_
        |__ COUNTING  HOUSE __|
```
> A clerk behind an iron grille keeps the ledgers of Harrowmere. Gold
> kept here is safe when you fall, and grows a little every day.
> You carry {Gold} gold. The ledger shows {Bank} gold.

## Choice:
- [Deposit all your gold](#scene-bank) if Gold > 0 do Bank += Gold; Gold = 0
- [Deposit half of your gold](#scene-bank) if Gold > 1 do half = Gold / 2; Bank += half; Gold -= half
- [Withdraw everything](#scene-bank) if Bank > 0 do Gold += Bank; Bank = 0
- [Withdraw half](#scene-bank) if Bank > 1 do half = Bank / 2; Gold += half; Bank -= half
- [Return to the square](#scene-square)

# Scene: inn
```
                   ____________________
            ______/____________________\______
           /  /  /  /  /  /  /  /  /  /  /  / \
          /__/__/__/__/__/__/__/__/__/__/__/___\
           |   ___     |  (O)  THE     ___   |
           |  |_|_|    |   |  CROOKED |_|_|  |
           |  |_|_|   _|___|_ LANTERN |_|_|  |
           |         | |   | |               |
       ~~~~|_________|_|___|_|_______________|~~~~
```
> The Crooked Lantern is warm and loud. A bard tunes a lute by the fire,
> dice rattle at the corner table, and the keeper polishes the same cup
> she was polishing yesterday. You carry {Gold} gold. Charm {Charm}.

## Choice:
- [Take a room for the night, safe from other fighters ({15 * Level} gold)](#scene-inn-room) if Rested == 0 and Gold >= 15 * Level do Gold -= 15 * Level; Rested = 1
- [Listen to the bard](#scene-bard) if Song == 0 do Song = 1
- [Throw dice for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Flirt with Mirela, who carries six tankards at once](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 1) do Love = 1; Flirted = 1
- [Flirt with Corin, the bard with the easy smile](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 2) do Love = 2; Flirted = 1
- [Bet on the rat race ({20 * Level} gold, {Races} left today)](#scene-ratpick) if Races > 0 and Gold >= 20 * Level
- [Arm wrestle Big Odo for {30 * Level} gold](#scene-arm) if Arm == 0 and Gold >= 30 * Level do Arm = 1
- [Sit at the long table and talk with the other fighters](#scene-table) if shared
- [Buy the keeper a drink and ask for rumours (2 gold)](#scene-rumour) if Gold >= 2 do Gold -= 2
- [Return to the square](#scene-square)

# Scene: inn-room
> The keeper hands you a key. A real bed, with a door that locks.
> Tomorrow you will wake with strength for three more fights.

## Choice:
- [Go back down](#scene-inn)

# Scene: bard
## Do:
- r = random(1, 3)
- if r == 1: Fights += 2
- if r == 1: say The bard sings of the first hero of Harrowmere. Your blood stirs.
- if r == 1: say You can fight two more times today.
- if r == 2: Health = MaxHealth
- if r == 2: say The bard sings a slow song of home.
- if r == 2: say When it ends, your wounds no longer hurt.
- if r == 3: Luck += 1
- if r == 3: say The bard sings of a fool who won a kingdom at dice.
- if r == 3: say You feel luckier.

## Choice:
- [Applaud and turn away](#scene-inn)

# Scene: dice
## Do:
- stake = 25 * Level
- a = random(1, 6)
- b = random(1, 6)
- c = random(1, 6)
- d = random(1, 6)
- if Luck >= 5 and a + b < 6: a = random(3, 6)
- pair = a == b
- say You shake the cup and throw {a} and {b}. The house throws {c} and {d}.
- if a + b > c + d and pair: Gold += 2 * stake
- if a + b > c + d and pair: say A pair, and the higher throw. The table groans: you win double, {2 * stake} gold.
- if a + b > c + d and not pair: Gold += stake
- if a + b > c + d and not pair: say Your throw is higher. You win {stake} gold.
- if a + b == c + d: say The same count. Nobody pays, and the keeper pours you both a drink.
- if a + b < c + d: Gold -= stake
- if a + b < c + d: say The house throws higher. You lose {stake} gold.

## Choice:
- [Throw again for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Leave the table](#scene-inn)

# Scene: flirt
```
            .-"""-.            _
           /  ^ ^  \          ( )   ~ ~
          |    >    |        __|__
           \  \_/  /        |     |)
            `-...-'         |_____|
```
## Do:
- if Love == 1: say Mirela sets down her tray when she sees you coming.
- if Love == 2: say Corin lets the last chord ring and looks up at you.
- ok = random(1, 100) <= 40 + Charm * 5 + Luck
- stage = Heart
- if not ok: r = random(1, 3)
- if not ok and r == 1: say You open your mouth and a hiccup comes out. Three tables laugh.
- if not ok and r == 2: say You are told, kindly, that it is a very busy evening.
- if not ok and r == 3: say Old Rook, at the next table, pretends very hard that he heard nothing.
- if not ok: Charm += 1
- if not ok: say You learn from it. Charm {Charm}. Try again tomorrow.
- if ok and stage == 0: say You say something about the weather and somehow it is funny.
- if ok and stage == 0: say A real laugh, and a look that stays a moment too long.
- if ok and stage == 1: say You talk until the candles are changed: a home village, and a dream of leaving it.
- if ok and stage == 2: say A walk by the river after closing. Nobody says much. On the bridge a hand finds yours.
- if ok and stage == 3: say A kiss in the doorway of the inn, quick. Then a second one that is not quick at all.
- if ok and stage == 4 and Love == 1: say Mirela ties a red ribbon round your wrist. "So the wood gives you back."
- if ok and stage == 4 and Love == 2: say Corin ties a lute string round your wrist. "So the wood gives you back."
- if ok and stage == 4 and Love == 1: news {Name} wears the red ribbon of Mirela.
- if ok and stage == 4 and Love == 2: news {Name} wears the lute string of Corin.
- if ok and stage == 4: Luck += 3
- if ok and stage == 4: say You feel very lucky indeed. Luck +3.
- if ok and stage >= 5: say The evening is yours together, and the whole inn knows better than to interrupt.
- if ok and stage >= 3: Health = MaxHealth
- if ok and stage >= 3: say Nothing hurts any more. Health {Health} of {MaxHealth}.
- if ok and stage >= 5: Fights += 2
- if ok and stage >= 5: say You could fight two more times today.
- if ok: gain = 5 * Level * (1 + min(stage, 5))
- if ok: Experience += gain
- if ok: Charm += 1
- if ok and Heart < 5: Heart += 1
- if ok: say You walk taller. Experience +{gain}, charm {Charm}.

## Choice:
- [Go back to your table](#scene-inn)

# Scene: ratpick
```
        START                               FINISH
      1 |  ~(_)8>                              |
      2 |  ~(_)8>                              |
      3 |  ~(_)8>                              |
      4 |  ~(_)8>                              |
```
> Four rats wait behind a board on the long table, and half the inn
> leans in. The stake is {20 * Level} gold. The winner pays three for one.

## Choice:
- [Whiskers, lean and nervous](#scene-ratrace) do Pick = 1; Races -= 1; Gold -= 20 * Level
- [Duchess, fat and calm](#scene-ratrace) do Pick = 2; Races -= 1; Gold -= 20 * Level
- [Bolt, who has one ear](#scene-ratrace) do Pick = 3; Races -= 1; Gold -= 20 * Level
- [Gravy, who is asleep](#scene-ratrace) do Pick = 4; Races -= 1; Gold -= 20 * Level
- [Keep your gold](#scene-inn)

# Scene: ratrace
## Do:
- first = random(1, 4)
- if Luck >= 8 and first != Pick and random(1, 4) == 1: first = Pick
- a = random(1, 3)
- b = random(1, 3)
- c = random(1, 3)
- d = random(1, 3)
- say The board is lifted!
- say START                               FINISH
- if first == 1: say 1 |==============================~(_)8> | Whiskers
- if first != 1 and a == 1: say 1 |=======================~(_)8>        | Whiskers
- if first != 1 and a == 2: say 1 |================~(_)8>               | Whiskers
- if first != 1 and a == 3: say 1 |=======~(_)8>                        | Whiskers
- if first == 2: say 2 |==============================~(_)8> | Duchess
- if first != 2 and b == 1: say 2 |=======================~(_)8>        | Duchess
- if first != 2 and b == 2: say 2 |================~(_)8>               | Duchess
- if first != 2 and b == 3: say 2 |=======~(_)8>                        | Duchess
- if first == 3: say 3 |==============================~(_)8> | Bolt
- if first != 3 and c == 1: say 3 |=======================~(_)8>        | Bolt
- if first != 3 and c == 2: say 3 |================~(_)8>               | Bolt
- if first != 3 and c == 3: say 3 |=======~(_)8>                        | Bolt
- if first == 4: say 4 |==============================~(_)8> | Gravy
- if first != 4 and d == 1: say 4 |=======================~(_)8>        | Gravy
- if first != 4 and d == 2: say 4 |================~(_)8>               | Gravy
- if first != 4 and d == 3: say 4 |=======~(_)8>                        | Gravy
- if first == Pick: Gold += 60 * Level
- if first == Pick: say Your rat is over the line first! You collect {60 * Level} gold.
- if first != Pick: say Rat number {first} wins. Yours stops to wash its face. Your stake is gone.

## Choice:
- [Another race ({Races} left today)](#scene-ratpick) if Races > 0 and Gold >= 20 * Level
- [Go back to your table](#scene-inn)

# Scene: arm
```
              __                    __
           .-'  `-.              .-'  `-.
          /  you   \____________/  Odo   \
          \________/==========()\________/
```
## Do:
- stake = 30 * Level
- mine = Attack + random(0, Attack / 2)
- his = 13 * Level + 12 + random(0, 13 * Level)
- say Big Odo, the cooper, puts an elbow like a ham on the table. The room counts to three.
- if mine > his: Gold += stake
- if mine > his: say His knuckles hit the wood. He stares at his hand, then at you, then pays: {stake} gold.
- if mine <= his: Gold -= stake
- if mine <= his: say Slowly, kindly, without any hurry at all, he puts your hand down. You pay {stake} gold.

## Choice:
- [Go back to your table](#scene-inn)

# Scene: roll
```
        ___________________________________
       /                                   \
      |     THE ROLL OF HARROWMERE          |
       \___________________________________/
```
> Every fighter who ever came to Harrowmere, the best first:

## Players:

## Choice:
- [Back to the notice board](#scene-board)
- [Return to the square](#scene-square)

# Scene: table
```
          _________________________________________
         /  o     ___        o      ___      o     \
        /________|___|_____________|___|____________\
        |  |                                     |  |
```
> The long table by the fire, where fighters boast and lie. This is what
> was said here lately:

## Talk:

> To add your own words type say and then your line. Example: say who dares the mine

## Choice:
- [Listen again](#scene-table)
- [Go back to the bar](#scene-inn)

# Scene: fields
```
                     .         *            .
          *                 .         *
                /\                  /\             .
       .       /  \     (        ) /  \
              /    \     )  /\  ( /    \
        _____/______\___(__/__\__)______\_______
```
> Fighters who paid for no room sleep out here by the hedge, each with a
> purse for a pillow. A fighter who is awake, or abed at the inn, or was
> already fallen upon today, is not for you. Nor is one far weaker than you.
> You have the nerve for {Raids} more raids today.

## Attack:
- [Creep up on {T.Name}, level {T.Level}](#opponent-sleeper) if Raids > 0 and Fights > 0 and T.Away >= 10 and T.Rested == 0 and T.Level >= Level - 1 and T.Struck != Day do Raids -= 1; Fights -= 1 -> win:#scene-raid-won; lose:#scene-raid-lost; flee:#scene-raid-fled

## Choice:
- [Look over the hedge again](#scene-fields) if shared
- [Go back to the square](#scene-square)

# Scene: raid-won
## Do:
- took = T.Gold / 2
- gain = 25 * T.Level * T.Level
- Gold += took
- Experience += gain
- T.Gold -= took
- T.Struck = Day
- tell Gold -= {took}; Struck = {Day}; Health = max(1, Health / 2); say While you slept in the fields {Name} fell on you, beat you and took {took} gold. A room at the inn would have kept you safe.
- news {Name} fell on {T.Name} in the fields and took {took} gold.
> {T.Name} goes down and stays down. You take half of the purse:
> {took} gold. Experience +{gain}. They will hear of it when they wake.

## Choice:
- [Slip away to the square](#scene-square)

# Scene: raid-lost
## Do:
- lost = Gold / 2
- Gold -= lost
- Health = 1
- Fights = 0
- T.Struck = Day
- tell Gold += {lost}; Struck = {Day}; say {Name} crept up on you while you slept in the fields. You woke in time, beat them, and kept their purse: {lost} gold.
- news {Name} crept up on {T.Name} in the fields and was beaten bloody.
> {T.Name} was not as fast asleep as it seemed. You crawl back to town
> without {lost} gold and with every bone aching. You will not fight
> again today.

## Choice:
- [Limp to the square](#scene-square)

# Scene: raid-fled
## Do:
- T.Struck = Day
- tell Struck = {Day}; say Somebody crept up on you in the fields while you slept, and ran when you stirred.
> You run. Behind you {T.Name} is already asleep again.

## Choice:
- [Back to the square](#scene-square)

# Scene: rumour
## Do:
- r = random(1, 10)
- if r == 1: say "Gold in your purse is lost when you fall. Gold in the counting house is not."
- if r == 2: say "Raise your guard when a foe is about to finish you. A guarded blow hurts a third as much."
- if r == 3: say "A night in a real bed is worth three fights the next day."
- if r == 4: say "The things in the mine carry gems. The hermit turns gems into strength that never leaves you."
- if r == 5: say "Be kind to beggars in the wood. Luck is a real thing in these parts."
- if r == 6: say "The bounty on the board is paid once a day. It grows with your level."
- if r == 7: say "The wyrm burns hot. Nobody has beaten it without potions in the belt."
- if r == 8: say "When a beast draws back for a heavy blow, do not strike. Guard, and it stumbles past you."
- if r == 9: say "Trolls and ghouls close their wounds. Save your skill for them and finish it fast."
- if r == 10: say "The caravan never came. Folk say the wood knows why, for those who hunt there long enough."

## Choice:
- [Thank her](#scene-inn)

# Scene: board
```
         _____________________
        |  WANTED   |  LOST   |
        |  ~~~~~~   |  ~~~~   |
        |  BOUNTY   |  SOLD   |
        |___________|_________|
            ||           ||
```
> Notices are nailed to an old oak board beside the well.
> The town crier has chalked the news of Harrowmere under them:

## News:

## Do:
- if Bounty > 0: say BOUNTY: the council pays for {Bounty} more beasts slain today.
- if Bounty <= 0 and BountyPaid == 0: say BOUNTY: your work is done. The council owes you {60 * Level * Level} gold.
- if BountyPaid == 1: say BOUNTY: paid for today. A new one is posted every morning.
- say You have slain {Kills} beasts in all. The wyrm has fallen to you {Renown} times.

## Choice:
- [Claim the bounty](#scene-board) if Bounty <= 0 and BountyPaid == 0 do BountyPaid = 1; Gold += 60 * Level * Level; Experience += 10 * Level * Level
- [Read the roll of fighters](#scene-roll) if shared
- [Return to the square](#scene-square)

# Scene: hermit
```
              .-""""""-.
             /   .--.   \
            |   ( oo )   |
             \   `--`   /
         _____`-.____.-`_____
```
> A hermit lives in a cave above the town. He turns each gem over in his
> fingers and nods. "Stone for strength. A fair trade."
> You hold {Gems} gems.

## Choice:
- [One gem for attack +2](#scene-hermit) if Gems >= 1 do Gems -= 1; Attack += 2
- [One gem for defense +1](#scene-hermit) if Gems >= 1 do Gems -= 1; Defense += 1
- [One gem for health +6](#scene-hermit) if Gems >= 1 do Gems -= 1; MaxHealth += 6; Health += 6
- [Three gems for luck +2](#scene-hermit) if Gems >= 3 do Gems -= 3; Luck += 2
- [Return to the square](#scene-square)

# Scene: peak
```
                       ,     \    /      ,
                      / \    )\__/(     / \
                     /   \  (_\  /_)   /   \
                ____/_____\__\@  @/___/_____\____
               |             |\../|              |
               |              \VV/               |
               |         CINDER  PEAK            |
               |_________________________________|
```
> The path ends at a cave mouth as wide as the town gate. The rock is
> warm under your boots. Inside, something very large breathes in.

## Do:
- if Lore >= 2: say You know what the scrolls say: it draws breath, its chest shines, then it burns. Guard when you see it.
- if Frost > 0: say The vial of frost water is cold against your ribs.
- if Lore < 2: say You know nothing of how it fights. The wood may still hold answers.

## Choice:
- [Enter the cave](#opponent-wyrm) -> win:#scene-victory; lose:#scene-slain; flee:#scene-square
- [Go back down while you can](#scene-square)

# Scene: victory
## Do:
- Renown += 1
- news {Name} has slain the dragon of Cinder Peak! The bells of Harrowmere ring.

```
                 .    *    .
            *     \   |   /     *
         .   ---   VICTORY   ---   .
            *     /   |   \     *
                 .    *    .
```
> The wyrm falls, and the mountain shakes, and then for the first time
> in three winters the smoke above Cinder Peak thins and is gone.
>
> Harrowmere rings every bell it has. They carry you through the square.
> Old Rook says nothing at all, which from him is the highest praise.
>
> But wyrms lay eggs. In time the smoke will rise again, and the town
> will need somebody who knows the way up.

## Choice:
- [Hang up your weapons and begin again, wiser](#scene-reborn)

# Scene: reborn
## Do:
- drop
- Level = 1
- Experience = 0
- Need = 100
- MaxHealth = 20 + 10 * Renown
- Health = MaxHealth
- Attack = 10 + 3 * Renown
- Defense = 1 + Renown
- Gold = 100
- Bank = 0
- Potions = 0
- Tried = 0
- Skill = 1
- Tale = 0
- Lore = 0
- Frost = 0
- Honed = 0
- Fitted = 0
- Helped = 0
- Heart = 0
- Love = 0

> Years pass. A new column of smoke stands over the peak. You take the
> borrowed blade from its nail and walk down to the yard, where a very
> old man on a barrel looks at you once and says: "You will do."
> What you learned stays with you: renown {Renown}.
> The wyrm that hatches now is not the one you killed. Which fighter will meet it?

## Choice:
- [Take up the blade again, as the Blade](#scene-square) do Path = 1; Attack += 2
- [Take up the shield, as the Warden](#scene-square) do Path = 2; MaxHealth += 6; Health += 6
- [Walk in the shadows this time, as the Shade](#scene-square) do Path = 3; Luck += 5

# Item: knife
- Name: Knife
- Type: weapon
- Price: 80
- Attack: +4

# Item: hatchet
- Name: Hatchet
- Type: weapon
- Price: 300
- Attack: +10

# Item: shortsword
- Name: Short sword
- Type: weapon
- Price: 900
- Attack: +20

# Item: mace
- Name: Mace
- Type: weapon
- Price: 2400
- Attack: +34

# Item: longsword
- Name: Long sword
- Type: weapon
- Price: 6000
- Attack: +52

# Item: waraxe
- Name: War axe
- Type: weapon
- Price: 14000
- Attack: +74

# Item: halberd
- Name: Halberd
- Type: weapon
- Price: 30000
- Attack: +100

# Item: flamberge
- Name: Flamberge
- Type: weapon
- Price: 60000
- Attack: +130

# Item: padded
- Name: Padded coat
- Type: armour
- Price: 80
- Defense: +2

# Item: leather
- Name: Leather armour
- Type: armour
- Price: 300
- Defense: +5

# Item: ringmail
- Name: Ring mail
- Type: armour
- Price: 900
- Defense: +9

# Item: scale
- Name: Scale armour
- Type: armour
- Price: 2400
- Defense: +14

# Item: chain
- Name: Chain armour
- Type: armour
- Price: 6000
- Defense: +20

# Item: plate
- Name: Plate armour
- Type: armour
- Price: 14000
- Defense: +27

# Item: wyrmscale
- Name: Wyrmscale armour
- Type: armour
- Price: 30000
- Defense: +35

# Item: runeplate
- Name: Rune plate
- Type: armour
- Price: 60000
- Defense: +44

# Action: strike
- Label: Strike
## Do:
- dmg = max(1, Attack / 2 + random(0, Attack / 2) - B.Defense)
- crit = random(1, 100) <= 8 + Luck
- if crit: dmg = dmg * 2
- if crit: say A perfect blow!
- B.Health -= dmg
- say You hit {B.Name} for {dmg}.

# Action: guard
- Label: Guard (a blow hurts a third as much; a heavy blow is turned aside)
## Do:
- guard = 1
- dmg = max(1, Attack / 4 - B.Defense / 2)
- B.Health -= dmg
- say You raise your guard and jab from behind it for {dmg}.

# Action: cleave
- Label: Cleaving blow, the skill of the Blade ({Skill} left today)
- If: Path == 1 and Skill > 0
## Do:
- Skill -= 1
- dmg = max(2, Attack + random(0, Attack / 2) - B.Defense)
- B.Health -= dmg
- say You put your whole weight behind the blade. {B.Name} takes {dmg}!

# Action: bash
- Label: Shield bash, the skill of the Warden ({Skill} left today)
- If: Path == 2 and Skill > 0
## Do:
- Skill -= 1
- stun = 1
- dmg = max(1, Attack / 4 + random(0, Attack / 4) - B.Defense / 2)
- B.Health -= dmg
- say Your shield cracks against {B.Name} for {dmg}.

# Action: vanish
- Label: Vanish with its purse, the skill of the Shade ({Skill} left today)
- If: Path == 3 and Skill > 0 and B.Gold > 0
## Do:
- Skill -= 1
- take = B.Gold
- Gold += take
- say A hand in the dark, a step to the side, and you are gone with {take} gold.
- end flee

# Action: potion
- Label: Drink a healing potion ({Potions} left)
- If: Potions > 0
## Do:
- Potions -= 1
- before = Health
- Health = min(MaxHealth, Health + MaxHealth / 2)
- say You drink. You recover {Health - before} health.

# Action: flee
- Label: Run away
## Do:
- away = random(1, 100) <= 55 + Luck
- if away: say You turn and run, and it does not follow.
- if away: end flee
- say You try to run, but {B.Name} blocks the way!

# Action: enemy
- Who: opponent
## Do:
- heavy = B.Wind
- B.Wind = 0
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- turned = heavy and guard
- back = max(2, Attack - B.Defense)
- if turned: B.Health -= back
- if turned: say You turn the heavy blow aside. {B.Name} stumbles, and you strike back for {back}!
- if turned: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if heavy: hit = hit * 2
- if guard: hit = max(1, hit / 3)
- Health -= hit
- if heavy: say The heavy blow of {B.Name} lands for {hit}!
- if not heavy: say {B.Name} hits you for {hit}.
- if Health > 0 and random(1, 100) <= 30: B.Wind = 1
- if B.Wind: say {B.Name} draws back for a heavy blow. Guard now, or take it.

# Action: venom
- Who: opponent
## Do:
- if B.Venom > 0: burn = max(1, MaxHealth / 14)
- if B.Venom > 0: Health -= burn
- if B.Venom > 0: say The venom burns in your blood for {burn}.
- if B.Venom > 0: B.Venom -= 1
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} bites you for {hit}.
- bitten = not guard and B.Venom == 0 and random(1, 100) <= 35
- if bitten: B.Venom = 3
- if bitten: say Its venom is in the wound. Guarding keeps the fangs away.

# Action: thief
- Who: opponent
## Do:
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- grab = B.Stole == 0 and Gold > 0 and random(1, 100) <= 30
- loot = min(Gold, 25 * Level + Gold / 5)
- if grab: Gold -= loot
- if grab: B.Gold += loot
- if grab: B.Stole = 1
- if grab: say Quick fingers! {B.Name} cuts your purse and takes {loot} gold. Win, and it is yours again.
- if grab: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.

# Action: regrow
- Who: opponent
## Do:
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.
- mend = max(1, B.Attack / 5)
- if B.Health > 0: B.Health += mend
- if B.Health > 0: say Its wounds close before your eyes: {mend} health back. Hit hard or it will outlast you.

# Action: drain
- Who: opponent
## Do:
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- if B.Health > 0: B.Health += hit / 2
- say The cold touch of {B.Name} takes {hit} from you, and it grows stronger.

# Action: fury
- Who: opponent
## Do:
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- if B.Full == 0: B.Full = B.Health + 1
- wild = B.Wild == 0 and B.Health * 2 < B.Full
- if wild: B.Wild = 1
- if wild: B.Attack += B.Attack / 5
- if wild: say {B.Name} is wounded and wild with it. Its blows fall harder now.
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.

# Action: frost
- Label: Throw the vial of frost water (it weakens any foe, once)
- If: Frost > 0
## Do:
- Frost -= 1
- B.Wind = 0
- B.Attack -= B.Attack / 5
- say The vial breaks on {B.Name}. Cold smoke pours over it, and it moves like something half asleep.

# Action: firebreath
- Who: opponent
## Do:
- shrug = stun and random(1, 2) == 1
- if shrug: say {B.Name} shakes its great head. It is too old and too large to be stunned for long.
- if shrug: stun = 0
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- fire = B.Wind
- B.Wind = 0
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if fire: hit = hit + B.Attack / 2
- if guard: hit = max(1, hit / 3)
- if fire and guard: hit = max(1, hit / 2)
- Health -= hit
- if fire and guard: say Fire fills the cave. You crouch behind your guard and burn for only {hit}.
- if fire and not guard: say {B.Name} breathes fire! You burn for {hit}.
- if not fire: say {B.Name} strikes with a claw for {hit}.
- if Health > 0 and random(1, 100) <= 30: B.Wind = 1
- if B.Wind and Lore >= 2: say Its chest swells and glows. You know this from the scrolls: fire is coming. Guard!
- if B.Wind and Lore < 2: say Its chest swells and glows.

# Art: rat
```
                  ,-.      ,-.
                 (   \____/   )
            _,.--'`           `'-.,_
        _.-'   ,                    `'-._
     ,-'  (@)        `    '    `         `.
  ==<_,      _,   '     `    '    `   '    \
  =='`-vv-~'` \  '   `     '    `    '      |
               `.    '  `     '   `    _,   /`'-.,
                 `-.,_     __,.--.,__,'  `-'   `~-
                   /_/``'~'`  /_/
```

# Art: boar
```
                    ,  ,  ,  ,  ,  ,  ,
              _,.-'/|/'|/'|/'|/'|/'|/'|`'-.,_
          ,-'`  ,                            `'.
    _,.-'`  (@)    `     '      `      '        \
  ,'   _,          '    `    '     `     '    ,  |~
 (,  ,'/|`'-.,_       `    '    `     '      /   |
  `'` / |      `\   '    `    '    `    __,-'    /
     ` `         |    __,.---.,__     ,'  |   ,-'
                 |  ,'  |      | `'-.'    |  |
                 |_/    |_/         |_/   |_/
```

# Art: bear
```
              ,-.     ,-.
             (  _`~~~'_  )
            ,'  @     @  `.
           /    ,-"""-.    \
     ,    |    (  `Y'  )    |
    /|\    \    `-vvv-'    /
   ' | `    `-._       _.-'
     |   _,.--'  `"""'  `--.,_
     `--'    ,     '     `    `'-.
      ,'   ,'   '     `    '      \
     /  ,-'|  `    '    `     ' |\  \
    (,,/   |    '    `     '    | \,,)
           |  `    __,.,__   '  |
           |    ,-'       `-.   |
          _|   /             \  |_
         (,,,_/               \_,,,)
```

# Art: toad
```
                 _,.---.,_
             ,-'`  ,-.    `'-.,_
           ,'     ( @ )    o    `'-.
     _,.-'`    o   `-'        o     `.
   ,'                   o        o    \
  (  ._                      o         |
   `-. `'--..,,__               ,      |
      `'-.,_     ``'--..,_    ,'   ,-. |
        ,-' `'-.,_        `'-'   ,'   `|
       /  ,  ,    ``'--..,__,.-'`  ,   |
      (__/|_/|_)        (___/|___/|__,'
```

# Art: rogue
```
              _,.--.,_
            ,'  ,--.  `.
           /   /    \   \
          |   | `  ' |   |
          |    \ ~~ /    |
        ,-'\    `--'    /`-.
      ,'    `-.,____,.-'    `.
     /   ,    `.    ,'    .   \
<===[]==<   |   `. ,'   |  \   \
     \   \  |     V     |   \   )
      `.  ) |     |     |    `-'
        `'  |  '  |  `  |
            |     |     |
            | '   |   ` |
           ,'     |     `.
          /_,.--._|_,.--._\
```

# Art: ghost
```
                  _,.--.,_
               ,-'        `-.
              /   ,-.  ,-.   \
             |   ( o )( o )   |
             |    `-'  `-'    |
       ,_    |      ,--.      |
     ,'  `-. \     ( () )    /
  ~-'  _    `-`.    `--'   ,'
     -' `'~-.    `-.    ,-'  \
              `.     `'`      \
           ~-.  \     '    `   `.
               ` |  '    `   '   \
                 /    `    '   `  )
               ,'  '    ,  `  ,-~'
             ~'`~-.,_,-' `~-'`
```

# Art: robe
```
     ,
    (`\  ,              _,.--.,_
     `) ) \           ,'        `.
    ( (  ,'          /   ,-~~-.   \
     `-||           |   /      \   |
       ||           |   \ `  ' /   |
       ||            \   `-..-'   /
       ||          ,-'`-.,____,.-'`-.
       ||==={)====/    \        /    \
       ||        /      \  ,,  /      \
       ||       |    |   \/  \/   |    |
       ||       |    |    |  |    |    |
       ||       |    |    |  |    |    |
       ||      ,'    |    |  |    |    `.
       ||    ,'______|____|__|____|______`.
```

# Art: witch
```
                    ,
                   /|
                  / |
                 /  |
            ____/   |____
        ,-'`             `'-.
        `'-.,__  _,.-.__,.-'`
            ,'  `    (
        ,--'  @       \
       (__,            )
          `-.  ~~   ,-'`-.
             `)   ,'      `.
       *    ,' `-'   ,  `   \
        \  /  |     '    `   \
         \/   |   '    `   '  \
         /\   |  '   `    '    \
           \  |_______________,-'
              /_/        \_\
```

# Art: bird
```
  ,_                                  _,
  \ `'-.,_      ,-.      ,-.    _,.-'` /
   \  ` ' `'-. (   `-..-'   ) ,-'` ' `/
    \ ' ` ' ` `/  (@)  (@)  \' ` ' ` /
     \ ` ' ` ' |     \/     | ' ` ' /
      `. ' ` ' \  ` ' ` '  / ` ' `,'
        `-. ' ` \ ' ` ' ` / ' `,-'
           `'-.,_\ ` ' ` /,.-'`
                  `-.  ,-'
                   _|/\|_
                  '`W  W`'
```

# Art: drake
```
                                ,/|   ,/|
                           _,.-' /_,-' /
        _,.--.,_     _,.-'`    )(     `'-.,_
    ,-'`  (@)   `'-'`  )(   )(    )(   )(   `'.
  <_,        )(   )(     )(    )(    )(   )(   `.
    `'vVvV-.,_  )(    )(    )(    )(  __,.-.,_  \
             `'-.,_ )(   __,.--.,_,-'`  |   | `'.)
                  /`'|-'`  /   |
               ,,/ ,,|   ,,/ ,,|
```

# Art: golem
```
               _,.-----.,_
             ,'  __   __  `.
            /   |##| |##|   \
            |    ``  _``    |
        ____\___   |___|  __/____
     ,-'  /  `. `-.______,-' ,'   `-.
    /    /     \   /    \   /   \    \
   /   ,'  __,-'`-/  []  \-'`-.__`.   \
  |   /`-.'       \      /       `.\   |
  |  |    |   ,-'``\____/``'-.    | |  |
  |__|    |  /     /    \     \   | |__|
 (####)   |_/     /      \     \__| (####)
          |      |        |      |
        __|______|        |______|__
       (_________]        [_________)
```

# Art: guard
```
             ___
            |===|
            |___|
           /#####\  ___
          //#####\\| | |
         // ##### \|(o)|
 =======]&  ^^^^^  | | |
            |#|#|   \_/
            |_|_|
            [ | ]
```

# Art: wolf
```
                                  ,
                    _,,.---.,_   /|   ,
      ,       _,.-'``         ``'-|  /|
     /|   ,-'`    ,     `    `    `'` |
    / `--'  ,   ,'   `   \    \    `  `\._
  ,'  ,_      `'     ,    `    |    \     `'-.,
 / o   )`'-.,    \    \   |    /     |   ,_    `'.
(_,   /      `\   |    ) /   ,'   ,  /  /  `'-.,_ )
 `"VV/`\,      \  |   / /`'-/   ,'  /  /        ``
   `^^` `'-.,_,/  /  / /   /  ,'|  |  |
              /  /  / /   /  /  |  |  |
            ,'  /,-' /  ,'  /   /  /  \
           (,,,/(,,,/  (,,,/   (,,,/`\,,)
```

# Art: skeleton
```
              .-"""""-.
             /  _   _  \
            |  (@) (@)  |
            |     ^     |
             \ |IIIII| /
        /|    `-.___.-'
       / |      _| |_
      /  |   .-'=====`-.        ____
     /   |  / ,-=====-. \     ,'    `.
    /   _|_/ / =======  \ \__/  .--.  \
   /   (___)/  =======   \___| ( () ) |
  '         \  `=====' /     \  `--'  /
             \_  | |  _/      `.____,'
               |_| |_|
               / | | \
              /  | |  \
            _/  /   \  \_
           (___/     \___)
```

# Art: spider
```
        __                          __
     _.'  `\                      /'  `._
   ,'   _   \      _.--~~--._    /   _   `.
  /   ,' `.  \   ,'  \\  //  `. /  ,' `.   \
 /   /     \  `./  (@)\\//(@)  \.'  /     \   \
'   /       `._|    ` (oo) '    |_.'       \   `
   /      __,--\   \_VVVVVV_/   /--.__      \
  '   _.-'   _.-`.  `-^^^^-'  ,'-._   `-._   `
    ,'    ,-'   /|`-.______.-'|\   `-.    `.
   /    ,'     / |   ::::::   | \     `.    \
  '    /      /  \   ::::::   /  \      \    `
      '      '    `-.______.-'    `      `
```

# Art: ogre
```
                     __/='````'=\_          
      ,-,            \ (o)/ (o) \\          
     /-_ `'-,         )  (_,    |\\          
  / ````==_ /     ,-- \ '==='`  /~~~-,        
  \/       /     /     '----`         \       
  /       /-.,, /  ,                   `-   
 /'--..,_/`-,_ /`-,/                 ,   \   
/ `````-/     (    ,,              ,/,    `,  
`'--.,_/      /   <,_`'-,-`  `'---`/`      )  
             /    |  `-,_`'-,_ .--`      .`   
            /.    )------`'-,_`>   ___.-`]    
              `--|`````````-- /   /-,_ ``)    
                 |           , `-,/`-,_`-     
                 \          /\  ,     ',_`>   
                  \/`\_/V\_/  \/\,-/\`/      
                   ( .__. )    ( ._.  )       
                   |      |    |      |       
                    \.---_|    |_---,/        
                    ooOO(_)    (_)OOoo
```

# Art: guardian
```
    _____
   /     \
  | O   O |
  |   _   |
  |  ___  |
 /|=======|\
| |       | |
|_|_______|_|
```

# Opponent: sleeper
- Name: A sleeping fighter
- Art: guard
- Health: 20
- Attack: 5
- Defense: 1
- Description: {B.Name} wakes with a hand already on the hilt.

# Opponent: wyrm
```
                              ,   ,
                             /|  /|      __
                          __/ | / |___.-'  `-.
                     _.-'`    `'           __  \
                 _.-'   ,-~-.          _.-'  `. \
             _.-'      ( (@) )      .-'        \ |
         _.-'   __      `-~-'      /            ||
     _.-'    ,-'  `'-.,_          |             ||
   ,'  ,  ,-'           ``'-.,_    \            /|
  (_,'_,-' V  V  V  V  V  v     `'-.`.        ,' /
   `'--.,_                 _,.-~'    `-.__.-'  /
          `'A--A--A--A-~'``    )   )   )     ,'
                `'-.,_       )   )   )    ,-'
                      ``'-.,_  )   )   ,-'
                             ``'-.,_,-'
```
- Name: Morgrath the Ash Wyrm
- Level: 12
- Health: 2200
- Attack: 340
- Defense: 55
- Gold: 50000
- Experience: 0
- Action: firebreath
- Description: Two eyes open in the dark, each as large as a shield. "Another one," it says.

# Opponent: ashhunter
- Name: Ash hunter
- Art: robe
- Action: thief
- Health: 130
- Attack: 50
- Defense: 6
- Gold: 300
- Experience: 260
- Description: Grey robe, hooked knife, and the calm of a man who has done this before.

# Opponent: ashpriest
- Name: Priest of the ash
- Art: robe
- Action: drain
- Health: 330
- Attack: 108
- Defense: 16
- Gold: 1500
- Experience: 1600
- Description: He rises from the altar with ash to the elbows. His eyes are the grey of it.

# Opponent: rival3
- Name: The bored duellist
- Art: guard
- Group: rival
- Level: 3
- Health: 60
- Attack: 30
- Defense: 5
- Experience: 270
- Description: The blade is blunted. The smile is not.

# Opponent: rival6
- Name: The bored duellist
- Art: guard
- Group: rival
- Level: 6
- Health: 170
- Attack: 78
- Defense: 15
- Experience: 1080
- Description: The blade is blunted. The smile is not.

# Opponent: rival9
- Name: The bored duellist
- Art: guard
- Group: rival
- Level: 9
- Health: 360
- Attack: 150
- Defense: 30
- Experience: 2430
- Description: The blade is blunted. The smile is not.

# Opponent: rival12
- Name: The bored duellist
- Art: guard
- Group: rival
- Level: 12
- Health: 620
- Attack: 250
- Defense: 48
- Experience: 4320
- Description: The blade is blunted. The smile is not.

# Opponent: rat
- Name: Bramble rat
- Art: rat
- Group: wood
- Level: 1
- Health: 16
- Attack: 8
- Defense: 0
- Gold: 26
- Experience: 10
- Description: It is the size of a dog and it is not afraid of you.

# Opponent: hound
- Name: Stray hound
- Art: wolf
- Group: wood
- Level: 1
- Health: 18
- Attack: 8
- Defense: 0
- Gold: 30
- Experience: 12
- Description: Ribs show under its coat. It has not eaten in days.

# Opponent: toad
- Name: Marsh toad
- Art: toad
- Action: venom
- Group: wood
- Level: 1
- Health: 21
- Attack: 8
- Defense: 0
- Gold: 34
- Experience: 14
- Description: A fat toad with a tongue like a whip.

# Opponent: wolf
- Name: Grey wolf
- Art: wolf
- Action: fury
- Group: wood
- Level: 2
- Health: 31
- Attack: 16
- Defense: 2
- Gold: 60
- Experience: 26
- Description: It circles you slowly with its head low.

# Opponent: cutpurse
- Name: Cutpurse
- Art: rogue
- Action: thief
- Group: wood
- Level: 2
- Health: 36
- Attack: 17
- Defense: 2
- Gold: 70
- Experience: 30
- Description: A thin man with a quick knife and a quicker smile.

# Opponent: boar
- Name: Wild boar
- Art: boar
- Action: fury
- Group: wood
- Level: 2
- Health: 42
- Attack: 18
- Defense: 2
- Gold: 80
- Experience: 34
- Description: It paws the ground and lowers its tusks.

# Opponent: lurker
- Name: Bog lurker
- Art: toad
- Group: wood
- Level: 3
- Health: 55
- Attack: 28
- Defense: 4
- Gold: 128
- Experience: 60
- Description: Something wet and patient rises out of the mud.

# Opponent: bandit
- Name: Bandit
- Art: guard
- Action: thief
- Group: wood
- Level: 3
- Health: 65
- Attack: 29
- Defense: 4
- Gold: 150
- Experience: 70
- Description: He wants your purse and does not mind how he gets it.

# Opponent: spider
- Name: Giant spider
- Art: spider
- Action: venom
- Group: wood
- Level: 3
- Health: 74
- Attack: 30
- Defense: 4
- Gold: 172
- Experience: 80
- Description: Eight eyes watch you from a web as wide as a barn door.

# Opponent: deserter
- Name: Deserter
- Art: guard
- Group: wood
- Level: 4
- Health: 88
- Attack: 41
- Defense: 7
- Gold: 255
- Experience: 128
- Description: A soldier who ran from one war and found another.

# Opponent: troll
- Name: Moss troll
- Art: ogre
- Action: regrow
- Group: wood
- Level: 4
- Health: 104
- Attack: 44
- Defense: 7
- Gold: 300
- Experience: 150
- Description: Bark and moss cover its hide. It smells of old rain.

# Opponent: owl
- Name: Dire owl
- Art: bird
- Group: wood
- Level: 4
- Health: 120
- Attack: 46
- Defense: 7
- Gold: 345
- Experience: 172
- Description: It drops from the branches without a sound.

# Opponent: robber
- Name: Grave robber
- Art: rogue
- Action: thief
- Group: wood
- Level: 5
- Health: 133
- Attack: 58
- Defense: 10
- Gold: 468
- Experience: 255
- Description: His sack clinks. He would rather you told nobody.

# Opponent: wight
- Name: Barrow wight
- Art: skeleton
- Action: drain
- Group: wood
- Level: 5
- Health: 156
- Attack: 62
- Defense: 10
- Gold: 550
- Experience: 300
- Description: Cold comes off it like breath off a river.

# Opponent: bear
- Name: Horned bear
- Art: bear
- Action: fury
- Group: wood
- Level: 5
- Health: 179
- Attack: 65
- Defense: 10
- Gold: 632
- Experience: 345
- Description: It stands up, and it keeps standing up.

# Opponent: ogre
- Name: Hill ogre
- Art: ogre
- Action: regrow
- Group: wood
- Level: 6
- Health: 187
- Attack: 77
- Defense: 14
- Gold: 808
- Experience: 468
- Description: It carries a young tree as a club.

# Opponent: crone
- Name: Hex crone
- Art: witch
- Group: wood
- Level: 6
- Health: 221
- Attack: 82
- Defense: 14
- Gold: 950
- Experience: 550
- Description: She mutters your name, and she should not know it.

# Opponent: ironboar
- Name: Iron boar
- Art: boar
- Action: fury
- Group: wood
- Level: 6
- Health: 254
- Attack: 86
- Defense: 14
- Gold: 1092
- Experience: 632
- Description: Arrows have broken on that hide before.

# Opponent: hag
- Name: Marsh hag
- Art: witch
- Group: wood
- Level: 7
- Health: 255
- Attack: 99
- Defense: 18
- Gold: 1275
- Experience: 808
- Description: Her fingers are too long and there are too many of them.

# Opponent: knight
- Name: Knight without a banner
- Art: guard
- Group: wood
- Level: 7
- Health: 299
- Attack: 106
- Defense: 18
- Gold: 1500
- Experience: 950
- Description: Black mail, a closed helm and no word of greeting.

# Opponent: lizard
- Name: Stone lizard
- Art: drake
- Action: venom
- Group: wood
- Level: 7
- Health: 343
- Attack: 111
- Defense: 18
- Gold: 1725
- Experience: 1092
- Description: What looked like a boulder opens one yellow eye.

# Opponent: wraith
- Name: Wraith
- Art: ghost
- Action: drain
- Group: wood
- Level: 8
- Health: 332
- Attack: 125
- Defense: 23
- Gold: 1955
- Experience: 1275
- Description: The trees are visible through it.

# Opponent: ettin
- Name: Ettin
- Art: ogre
- Group: wood
- Level: 8
- Health: 390
- Attack: 131
- Defense: 23
- Gold: 2300
- Experience: 1500
- Description: Its two heads argue about which of them gets to eat you.

# Opponent: alpha
- Name: Blood wolf
- Art: wolf
- Action: fury
- Group: wood
- Level: 8
- Health: 448
- Attack: 138
- Defense: 23
- Gold: 2645
- Experience: 1725
- Description: The pack leader. The pack waits to see how it goes.

# Opponent: bonelord
- Name: Bone lord
- Art: skeleton
- Action: drain
- Group: wood
- Level: 9
- Health: 420
- Attack: 151
- Defense: 28
- Gold: 2890
- Experience: 1955
- Description: A crown of rust on a skull that still gives orders.

# Opponent: harpy
- Name: Storm harpy
- Art: bird
- Group: wood
- Level: 9
- Health: 494
- Attack: 159
- Defense: 28
- Gold: 3400
- Experience: 2300
- Description: It screams, and the wind screams with it.

# Opponent: giant
- Name: Cave giant
- Art: ogre
- Group: wood
- Level: 9
- Health: 568
- Attack: 167
- Defense: 28
- Gold: 3910
- Experience: 2645
- Description: It ducks under branches that are far above your head.

# Opponent: stalker
- Name: Shadow stalker
- Art: rogue
- Group: wood
- Level: 10
- Health: 520
- Attack: 181
- Defense: 34
- Gold: 4165
- Experience: 2890
- Description: Your own shadow steps away from you and draws a blade.

# Opponent: whelp
- Name: Drake whelp
- Art: drake
- Group: wood
- Level: 10
- Health: 611
- Attack: 190
- Defense: 34
- Gold: 4900
- Experience: 3400
- Description: Young, angry, and already breathing sparks.

# Opponent: champion
- Name: Cursed champion
- Art: guard
- Group: wood
- Level: 10
- Health: 702
- Attack: 199
- Defense: 34
- Gold: 5635
- Experience: 3910
- Description: A hero of an old song who cannot lie down.

# Opponent: acolyte
- Name: Ash acolyte
- Art: robe
- Group: wood
- Level: 11
- Health: 629
- Attack: 213
- Defense: 40
- Gold: 5780
- Experience: 4080
- Description: Grey robes, grey skin and a voice like a closing door.

# Opponent: trollking
- Name: Troll king
- Art: ogre
- Action: regrow
- Group: wood
- Level: 11
- Health: 741
- Attack: 224
- Defense: 40
- Gold: 6800
- Experience: 4800
- Description: The other trolls carry his throne. He does not need it.

# Opponent: ashwraith
- Name: Ash wraith
- Art: ghost
- Action: drain
- Group: wood
- Level: 11
- Health: 853
- Attack: 235
- Defense: 40
- Gold: 7820
- Experience: 5520
- Description: Cinders drift where its face should be.

# Opponent: cultist
- Name: Wyrm cultist
- Art: robe
- Group: wood
- Level: 12
- Health: 751
- Attack: 246
- Defense: 47
- Gold: 7650
- Experience: 5525
- Description: He smiles. His master on the peak has promised him your bones.

# Opponent: golem
- Name: Cinder golem
- Art: golem
- Group: wood
- Level: 12
- Health: 884
- Attack: 260
- Defense: 47
- Gold: 9000
- Experience: 6500
- Description: Slag and embers in the shape of a man, twice your height.

# Opponent: basilisk
- Name: Elder basilisk
- Art: drake
- Action: venom
- Group: wood
- Level: 12
- Health: 1017
- Attack: 273
- Defense: 47
- Gold: 10350
- Experience: 7475
- Description: Do not look it in the eye. You looked.

# Opponent: crawler
- Name: Tunnel crawler
- Art: spider
- Action: venom
- Group: mine
- Level: 4
- Health: 156
- Attack: 53
- Defense: 9
- Gold: 600
- Experience: 240
- Gems: 1
- Description: Many legs, and all of them hurry toward your lamp.

# Opponent: goblin
- Name: Deep goblin chief
- Art: rogue
- Action: thief
- Group: mine
- Level: 5
- Health: 234
- Attack: 73
- Defense: 12
- Gold: 1100
- Experience: 480
- Gems: 1
- Description: He wears a helmet made from a cooking pot, and wears it well.

# Opponent: ghoul
- Name: Rust ghoul
- Art: skeleton
- Action: regrow
- Group: mine
- Level: 6
- Health: 332
- Attack: 99
- Defense: 16
- Gold: 1900
- Experience: 880
- Gems: 1
- Description: A miner who never came back up.

# Opponent: crystal
- Name: Crystal spider
- Art: spider
- Action: venom
- Group: mine
- Level: 7
- Health: 448
- Attack: 126
- Defense: 20
- Gold: 3000
- Experience: 1520
- Gems: 1
- Description: Its web rings like glass when it moves.

# Opponent: digger
- Name: Blind digger
- Art: golem
- Group: mine
- Level: 8
- Health: 585
- Attack: 157
- Defense: 25
- Gold: 4600
- Experience: 2400
- Gems: 1
- Description: It hears your heartbeat through the rock.

# Opponent: slag
- Name: Slag elemental
- Art: golem
- Group: mine
- Level: 9
- Health: 741
- Attack: 190
- Defense: 30
- Gold: 6800
- Experience: 3680
- Gems: 1
- Description: The floor of the forge stands up.

# Opponent: horror
- Name: Vein horror
- Art: ghost
- Action: drain
- Group: mine
- Level: 10
- Health: 916
- Attack: 228
- Defense: 36
- Gold: 9800
- Experience: 5440
- Gems: 1
- Description: It lives in the seams of ore and it hates the light.

# Opponent: wyrmling
- Name: Lode wyrmling
- Art: drake
- Group: mine
- Level: 11
- Health: 1112
- Attack: 269
- Defense: 42
- Gold: 13600
- Experience: 7680
- Gems: 1
- Description: A child of the thing on the peak, coiled around its first hoard.

# Opponent: keeper
- Name: Keeper of the deep
- Art: guardian
- Group: mine
- Level: 12
- Health: 1326
- Attack: 312
- Defense: 49
- Gold: 18000
- Experience: 10400
- Gems: 1
- Description: It was here before the mine. It will be here after.

# Opponent: master1
- Name: Wend the herd girl
- Art: guard
- Group: master
- Level: 1
- Health: 42
- Attack: 12
- Defense: 1
- Gold: 0
- Experience: 0
- Description: She has kept wolves off the flock with a stick since she was nine.

# Opponent: master2
- Name: Corvin, son of the miller
- Art: guard
- Group: master
- Level: 2
- Health: 84
- Attack: 25
- Defense: 4
- Gold: 0
- Experience: 0
- Description: Strong as a mill wheel and nearly as fast.

# Opponent: master3
- Name: Halla Ironbraid of the town watch
- Art: guard
- Group: master
- Level: 3
- Health: 150
- Attack: 40
- Defense: 7
- Gold: 0
- Experience: 0
- Description: She has broken up every tavern fight for ten years.

# Opponent: master4
- Name: Tam Quickstep the tumbler
- Art: guard
- Group: master
- Level: 4
- Health: 240
- Attack: 59
- Defense: 11
- Gold: 0
- Experience: 0
- Description: You will have to hit him first.

# Opponent: master5
- Name: Sister Oriel of the hill chapel
- Art: guard
- Group: master
- Level: 5
- Health: 360
- Attack: 83
- Defense: 15
- Gold: 0
- Experience: 0
- Description: She prays for those she knocks down.

# Opponent: master6
- Name: Garrick the caravan guard
- Art: guard
- Group: master
- Level: 6
- Health: 510
- Attack: 109
- Defense: 20
- Gold: 0
- Experience: 0
- Description: Thirty roads, thirty scars.

# Opponent: master7
- Name: Ysolde the duellist
- Art: guard
- Group: master
- Level: 7
- Health: 690
- Attack: 139
- Defense: 25
- Gold: 0
- Experience: 0
- Description: She has never lost with witnesses present.

# Opponent: master8
- Name: Brother Marn the old campaigner
- Art: guard
- Group: master
- Level: 8
- Health: 900
- Attack: 172
- Defense: 31
- Gold: 0
- Experience: 0
- Description: He fought in the war your grandfather told stories about.

# Opponent: master9
- Name: Dame Ketterin the knight
- Art: guard
- Group: master
- Level: 9
- Health: 1140
- Attack: 209
- Defense: 37
- Gold: 0
- Experience: 0
- Description: Her armour has no dents, and that is not because it is new.

# Opponent: master10
- Name: Varro the silent
- Art: guard
- Group: master
- Level: 10
- Health: 1410
- Attack: 250
- Defense: 44
- Gold: 0
- Experience: 0
- Description: Nobody has heard him speak. Many have heard him strike.

# Opponent: master11
- Name: Old Rook your teacher
- Art: guard
- Group: master
- Level: 11
- Health: 1710
- Attack: 293
- Defense: 51
- Gold: 0
- Experience: 0
- Description: He puts down his cup. He has waited for this day.
