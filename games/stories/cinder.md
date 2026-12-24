# Title: The Wyrm of Cinder Peak
# About: A town under a burning mountain. Fight in the wood, grow stronger, and climb the peak.
# Start: start

# Player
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
- Renown: 0

# Daily
> A new day begins in Harrowmere.
- Fights = 15
- if Rested: Fights += 3
- if Rested: say You slept in a real bed. You have strength for three more fights today.
- Rested = 0
- Skill = 1 + Level / 3
- Song = 0
- Dice = 3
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
> Harrowmere say a wyrm sleeps under the mountain, and that it sleeps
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
      _______   HARROWMERE   _______
     |  inn  |___[ well ]___| smith |
     |_______|              |_______|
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
- [Find the hermit who trades in gems](#scene-hermit) if Gems > 0 or Level >= 4
- [Climb Cinder Peak](#scene-peak) if Level >= 12

# Scene: darkwood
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
- 7% [A bent figure sits on a stump beside the path.](#scene-beggar)
- 6% [Your foot strikes something under the leaves.](#scene-cache)
- 5% [You hear water between the trees.](#scene-pond)
- 5% [The ground gives way under you!](#scene-snare)

> You leave the path. Something moves between the trees ahead.

## Choice:
- [Face it](#fight-wood) -> win:#scene-wood-won; lose:#scene-slain; flee:#scene-darkwood
- [Slip away quietly](#scene-darkwood)

# Scene: wood-won
## Do:
- Kills += 1
- if Bounty > 0: Bounty -= 1
- if Bounty == 0 and BountyPaid == 0: say You have earned the bounty of today. Claim it at the notice board.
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

> Darkness. Then the smell of herbs, and a low roof above you.
> Somebody carried you to the hut of the healer. Half of the gold you
> carried is gone: {lost} coins. What you kept in the counting house is safe.
> You will not fight again today.

## Choice:
- [Get up slowly](#scene-square)

# Scene: beggar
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

> A rotten leather bag, left by somebody who never came back for it.
> Inside are {found} gold coins.

## Choice:
- [Take them and go on](#scene-darkwood)

# Scene: pond
## Do:
- Health = MaxHealth
- Fights += 1

> A clear pond lies in a hollow, and small lights drift above it. You
> drink. Every wound closes, and you feel fresh enough for one more fight.

## Choice:
- [Go on](#scene-darkwood)

# Scene: snare
## Do:
- hurt = max(1, MaxHealth / 6)
- Health = max(1, Health - hurt)

> A pit, dug by a hunter and long forgotten. You climb out bruised.
> You lose {hurt} health.

## Choice:
- [Go on, more carefully](#scene-darkwood)

# Scene: mine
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
- if Bounty > 0: Bounty -= 1

> Something glitters in the dust where it fell. You now hold {Gems} gems.
> Health {Health} of {MaxHealth}, experience {Experience} of {Need}.

## Choice:
- [Go deeper](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine
- [Climb back to the entrance](#scene-mine)
- [Return to town](#scene-square)

# Scene: yard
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
- Skill = 1 + Level / 3
- Tried = 0
- if Level == 2: Need = 400
- if Level == 3: Need = 1100
- if Level == 4: Need = 3000
- if Level == 5: Need = 7000
- if Level == 6: Need = 14000
- if Level == 7: Need = 26000
- if Level == 8: Need = 45000
- if Level == 9: Need = 72000
- if Level == 10: Need = 110000
- if Level == 11: Need = 160000
- if Level == 12: Need = 0

> The yard is silent, and then Old Rook laughs out loud.
> "Level {Level}! Stand up straight. You have earned it."
> You are stronger: health {MaxHealth}, attack {Attack}, defense {Defense}.

## Do:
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
- [Return to the square](#scene-square)

# Scene: armour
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
- [Return to the square](#scene-square)

# Scene: healer
> The hut smells of smoke and bitter leaves. The healer asks {Level} gold
> for each point of health. Health {Health} of {MaxHealth}. You carry {Gold} gold
> and {Potions} potions.

## Choice:
- [Heal every wound ({(MaxHealth - Health) * Level} gold)](#scene-healer) if Health < MaxHealth and Gold >= (MaxHealth - Health) * Level do Gold -= (MaxHealth - Health) * Level; Health = MaxHealth
- [Heal as much as your gold allows](#scene-healer) if Health < MaxHealth and Gold < (MaxHealth - Health) * Level and Gold >= Level do heal = Gold / Level; Health += heal; Gold -= heal * Level
- [Buy a healing potion ({30 * Level} gold)](#scene-healer) if Potions < 5 and Gold >= 30 * Level do Gold -= 30 * Level; Potions += 1
- [Return to the square](#scene-square)

# Scene: bank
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
> The Crooked Lantern is warm and loud. A bard tunes a lute by the fire,
> dice rattle at the corner table, and the keeper polishes the same cup
> she was polishing yesterday. You carry {Gold} gold.

## Choice:
- [Take a room for the night ({15 * Level} gold)](#scene-inn-room) if Rested == 0 and Gold >= 15 * Level do Gold -= 15 * Level; Rested = 1
- [Listen to the bard](#scene-bard) if Song == 0 do Song = 1
- [Throw dice for {25 * Level} gold ({Dice} games left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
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
- if r == 1: say The bard sings of the first hero of Harrowmere. Your blood stirs. You can fight two more times today.
- if r == 2: Health = MaxHealth
- if r == 2: say The bard sings a slow song of home. When it ends, your wounds no longer hurt.
- if r == 3: Luck += 1
- if r == 3: say The bard sings a song about a fool who won a kingdom at dice. You feel luckier.

## Choice:
- [Applaud and turn away](#scene-inn)

# Scene: dice
## Do:
- stake = 25 * Level
- roll = random(1, 100) + Luck
- won = roll > 55
- if won: Gold += stake
- if won: say The dice fall your way. You win {stake} gold.
- if not won: Gold -= stake
- if not won: say The dice fall badly. You lose {stake} gold.

## Choice:
- [Throw again ({Dice} games left)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Leave the table](#scene-inn)

# Scene: rumour
## Do:
- r = random(1, 7)
- if r == 1: say "Gold in your purse is lost when you fall. Gold in the counting house is not."
- if r == 2: say "Raise your guard when a foe is about to finish you. A guarded blow hurts a third as much."
- if r == 3: say "A night in a real bed is worth three fights the next day."
- if r == 4: say "The things in the mine carry gems. The hermit turns gems into strength that never leaves you."
- if r == 5: say "Be kind to beggars in the wood. Luck is a real thing in these parts."
- if r == 6: say "The bounty on the board is paid once a day. It grows with your level."
- if r == 7: say "The wyrm burns hot. Nobody has beaten it without potions in the belt."

## Choice:
- [Thank her](#scene-inn)

# Scene: board
> Notices are nailed to an old oak board beside the well.

## Do:
- if Bounty > 0: say BOUNTY: the council pays for {Bounty} more beasts slain today.
- if Bounty <= 0 and BountyPaid == 0: say BOUNTY: your work is done. The council owes you {60 * Level * Level} gold.
- if BountyPaid == 1: say BOUNTY: paid for today. A new one is posted every morning.
- say You have slain {Kills} beasts in all. The wyrm has fallen to you {Renown} times.

## Choice:
- [Claim the bounty](#scene-board) if Bounty <= 0 and BountyPaid == 0 do BountyPaid = 1; Gold += 60 * Level * Level; Experience += 10 * Level * Level
- [Return to the square](#scene-square)

# Scene: hermit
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

## Choice:
- [Enter the cave](#opponent-wyrm) -> win:#scene-victory; lose:#scene-slain; flee:#scene-square
- [Go back down while you can](#scene-square)

# Scene: victory
## Do:
- Renown += 1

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

> Years pass. A new column of smoke stands over the peak. You take the
> borrowed blade from its nail and walk down to the yard, where a very
> old man on a barrel looks at you once and says: "You will do."
> What you learned stays with you: renown {Renown}.

## Choice:
- [Walk into the square](#scene-square)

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
- Label: Guard (a blow hurts a third as much, and you strike back lightly)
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
- dmg = max(1, Attack / 2 + random(0, Attack / 2) - B.Defense)
- B.Health -= dmg
- say Your shield cracks against {B.Name} for {dmg}.

# Action: vanish
- Label: Vanish with its purse, the skill of the Shade ({Skill} left today)
- If: Path == 3 and Skill > 0 and B.Gold > 0
## Do:
- Skill -= 1
- take = B.Gold / 2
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
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.

# Action: firebreath
- Who: opponent
## Do:
- if stun: say {B.Name} reels and cannot strike.
- if stun: stop
- fire = random(1, 4) == 1
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if fire: hit = hit + B.Attack / 3
- if guard: hit = max(1, hit / 3)
- Health -= hit
- if fire: say {B.Name} breathes fire! You burn for {hit}.
- if not fire: say {B.Name} strikes with a claw for {hit}.

# Opponent: wyrm
```
                 __        _
               _/  \    _(\(o
              /     \  /  _  ^^^o
             /   !   \/  ! '!!!v'
            !  !  \ _' ( \____
            ! . \ _!\   \===^\)
             \ \_!  / __!
              \!   /    \
        (\_      _/   _\ )
         \ ^^--^^ __-^ /(__
          ^^----^^    "^--v'
```
- Name: Morgrath the Ash Wyrm
- Level: 12
- Health: 1300
- Attack: 260
- Defense: 55
- Gold: 50000
- Experience: 0
- Action: firebreath
- Description: Two eyes open in the dark, each as large as a shield. "Another one," it says.

# Opponent: rat
- Name: Bramble rat
- Group: wood
- Level: 1
- Health: 12
- Attack: 7
- Defense: 0
- Gold: 26
- Experience: 10
- Description: It is the size of a dog and it is not afraid of you.

# Opponent: hound
- Name: Stray hound
- Group: wood
- Level: 1
- Health: 14
- Attack: 7
- Defense: 0
- Gold: 30
- Experience: 12
- Description: Ribs show under its coat. It has not eaten in days.

# Opponent: toad
- Name: Marsh toad
- Group: wood
- Level: 1
- Health: 16
- Attack: 7
- Defense: 0
- Gold: 34
- Experience: 14
- Description: A fat toad with a tongue like a whip.

# Opponent: wolf
- Name: Grey wolf
- Group: wood
- Level: 2
- Health: 24
- Attack: 14
- Defense: 2
- Gold: 60
- Experience: 26
- Description: It circles you slowly with its head low.

# Opponent: cutpurse
- Name: Cutpurse
- Group: wood
- Level: 2
- Health: 28
- Attack: 15
- Defense: 2
- Gold: 70
- Experience: 30
- Description: A thin man with a quick knife and a quicker smile.

# Opponent: boar
- Name: Wild boar
- Group: wood
- Level: 2
- Health: 32
- Attack: 16
- Defense: 2
- Gold: 80
- Experience: 34
- Description: It paws the ground and lowers its tusks.

# Opponent: lurker
- Name: Bog lurker
- Group: wood
- Level: 3
- Health: 42
- Attack: 25
- Defense: 4
- Gold: 128
- Experience: 60
- Description: Something wet and patient rises out of the mud.

# Opponent: bandit
- Name: Bandit
- Group: wood
- Level: 3
- Health: 50
- Attack: 26
- Defense: 4
- Gold: 150
- Experience: 70
- Description: He wants your purse and does not mind how he gets it.

# Opponent: spider
- Name: Giant spider
- Group: wood
- Level: 3
- Health: 57
- Attack: 27
- Defense: 4
- Gold: 172
- Experience: 80
- Description: Eight eyes watch you from a web as wide as a barn door.

# Opponent: deserter
- Name: Deserter
- Group: wood
- Level: 4
- Health: 68
- Attack: 37
- Defense: 7
- Gold: 255
- Experience: 128
- Description: A soldier who ran from one war and found another.

# Opponent: troll
- Name: Moss troll
- Group: wood
- Level: 4
- Health: 80
- Attack: 39
- Defense: 7
- Gold: 300
- Experience: 150
- Description: Bark and moss cover its hide. It smells of old rain.

# Opponent: owl
- Name: Dire owl
- Group: wood
- Level: 4
- Health: 92
- Attack: 41
- Defense: 7
- Gold: 345
- Experience: 172
- Description: It drops from the branches without a sound.

# Opponent: robber
- Name: Grave robber
- Group: wood
- Level: 5
- Health: 102
- Attack: 52
- Defense: 10
- Gold: 468
- Experience: 255
- Description: His sack clinks. He would rather you told nobody.

# Opponent: wight
- Name: Barrow wight
- Group: wood
- Level: 5
- Health: 120
- Attack: 55
- Defense: 10
- Gold: 550
- Experience: 300
- Description: Cold comes off it like breath off a river.

# Opponent: bear
- Name: Horned bear
- Group: wood
- Level: 5
- Health: 138
- Attack: 58
- Defense: 10
- Gold: 632
- Experience: 345
- Description: It stands up, and it keeps standing up.

# Opponent: ogre
- Name: Hill ogre
- Group: wood
- Level: 6
- Health: 144
- Attack: 69
- Defense: 14
- Gold: 808
- Experience: 468
- Description: It carries a young tree as a club.

# Opponent: crone
- Name: Hex crone
- Group: wood
- Level: 6
- Health: 170
- Attack: 73
- Defense: 14
- Gold: 950
- Experience: 550
- Description: She mutters your name, and she should not know it.

# Opponent: ironboar
- Name: Iron boar
- Group: wood
- Level: 6
- Health: 195
- Attack: 77
- Defense: 14
- Gold: 1092
- Experience: 632
- Description: Arrows have broken on that hide before.

# Opponent: hag
- Name: Marsh hag
- Group: wood
- Level: 7
- Health: 196
- Attack: 89
- Defense: 18
- Gold: 1275
- Experience: 808
- Description: Her fingers are too long and there are too many of them.

# Opponent: knight
- Name: Knight without a banner
- Group: wood
- Level: 7
- Health: 230
- Attack: 94
- Defense: 18
- Gold: 1500
- Experience: 950
- Description: Black mail, a closed helm and no word of greeting.

# Opponent: lizard
- Name: Stone lizard
- Group: wood
- Level: 7
- Health: 264
- Attack: 99
- Defense: 18
- Gold: 1725
- Experience: 1092
- Description: What looked like a boulder opens one yellow eye.

# Opponent: wraith
- Name: Wraith
- Group: wood
- Level: 8
- Health: 255
- Attack: 111
- Defense: 23
- Gold: 1955
- Experience: 1275
- Description: The trees are visible through it.

# Opponent: ettin
- Name: Ettin
- Group: wood
- Level: 8
- Health: 300
- Attack: 117
- Defense: 23
- Gold: 2300
- Experience: 1500
- Description: Its two heads argue about which of them gets to eat you.

# Opponent: alpha
- Name: Blood wolf
- Group: wood
- Level: 8
- Health: 345
- Attack: 123
- Defense: 23
- Gold: 2645
- Experience: 1725
- Description: The pack leader. The pack waits to see how it goes.

# Opponent: bonelord
- Name: Bone lord
- Group: wood
- Level: 9
- Health: 323
- Attack: 135
- Defense: 28
- Gold: 2890
- Experience: 1955
- Description: A crown of rust on a skull that still gives orders.

# Opponent: harpy
- Name: Storm harpy
- Group: wood
- Level: 9
- Health: 380
- Attack: 142
- Defense: 28
- Gold: 3400
- Experience: 2300
- Description: It screams, and the wind screams with it.

# Opponent: giant
- Name: Cave giant
- Group: wood
- Level: 9
- Health: 437
- Attack: 149
- Defense: 28
- Gold: 3910
- Experience: 2645
- Description: It ducks under branches that are far above your head.

# Opponent: stalker
- Name: Shadow stalker
- Group: wood
- Level: 10
- Health: 400
- Attack: 162
- Defense: 34
- Gold: 4165
- Experience: 2890
- Description: Your own shadow steps away from you and draws a blade.

# Opponent: whelp
- Name: Drake whelp
- Group: wood
- Level: 10
- Health: 470
- Attack: 170
- Defense: 34
- Gold: 4900
- Experience: 3400
- Description: Young, angry, and already breathing sparks.

# Opponent: champion
- Name: Cursed champion
- Group: wood
- Level: 10
- Health: 540
- Attack: 178
- Defense: 34
- Gold: 5635
- Experience: 3910
- Description: A hero of an old song who cannot lie down.

# Opponent: acolyte
- Name: Ash acolyte
- Group: wood
- Level: 11
- Health: 484
- Attack: 190
- Defense: 40
- Gold: 5780
- Experience: 4080
- Description: Grey robes, grey skin and a voice like a closing door.

# Opponent: trollking
- Name: Troll king
- Group: wood
- Level: 11
- Health: 570
- Attack: 200
- Defense: 40
- Gold: 6800
- Experience: 4800
- Description: The other trolls carry his throne. He does not need it.

# Opponent: ashwraith
- Name: Ash wraith
- Group: wood
- Level: 11
- Health: 656
- Attack: 210
- Defense: 40
- Gold: 7820
- Experience: 5520
- Description: Cinders drift where its face should be.

# Opponent: cultist
- Name: Wyrm cultist
- Group: wood
- Level: 12
- Health: 578
- Attack: 220
- Defense: 47
- Gold: 7650
- Experience: 5525
- Description: He smiles. His master on the peak has promised him your bones.

# Opponent: golem
- Name: Cinder golem
- Group: wood
- Level: 12
- Health: 680
- Attack: 232
- Defense: 47
- Gold: 9000
- Experience: 6500
- Description: Slag and embers in the shape of a man, twice your height.

# Opponent: basilisk
- Name: Elder basilisk
- Group: wood
- Level: 12
- Health: 782
- Attack: 244
- Defense: 47
- Gold: 10350
- Experience: 7475
- Description: Do not look it in the eye. You looked.

# Opponent: crawler
- Name: Tunnel crawler
- Group: mine
- Level: 4
- Health: 120
- Attack: 47
- Defense: 9
- Gold: 600
- Experience: 240
- Gems: 1
- Description: Many legs, and all of them hurry toward your lamp.

# Opponent: goblin
- Name: Deep goblin chief
- Group: mine
- Level: 5
- Health: 180
- Attack: 66
- Defense: 12
- Gold: 1100
- Experience: 480
- Gems: 1
- Description: He wears a helmet made from a cooking pot, and wears it well.

# Opponent: ghoul
- Name: Rust ghoul
- Group: mine
- Level: 6
- Health: 255
- Attack: 88
- Defense: 16
- Gold: 1900
- Experience: 880
- Gems: 1
- Description: A miner who never came back up.

# Opponent: crystal
- Name: Crystal spider
- Group: mine
- Level: 7
- Health: 345
- Attack: 113
- Defense: 20
- Gold: 3000
- Experience: 1520
- Gems: 1
- Description: Its web rings like glass when it moves.

# Opponent: digger
- Name: Blind digger
- Group: mine
- Level: 8
- Health: 450
- Attack: 140
- Defense: 25
- Gold: 4600
- Experience: 2400
- Gems: 1
- Description: It hears your heartbeat through the rock.

# Opponent: slag
- Name: Slag elemental
- Group: mine
- Level: 9
- Health: 570
- Attack: 170
- Defense: 30
- Gold: 6800
- Experience: 3680
- Gems: 1
- Description: The floor of the forge stands up.

# Opponent: horror
- Name: Vein horror
- Group: mine
- Level: 10
- Health: 705
- Attack: 204
- Defense: 36
- Gold: 9800
- Experience: 5440
- Gems: 1
- Description: It lives in the seams of ore and it hates the light.

# Opponent: wyrmling
- Name: Lode wyrmling
- Group: mine
- Level: 11
- Health: 855
- Attack: 240
- Defense: 42
- Gold: 13600
- Experience: 7680
- Gems: 1
- Description: A child of the thing on the peak, coiled around its first hoard.

# Opponent: keeper
- Name: Keeper of the deep
- Group: mine
- Level: 12
- Health: 1020
- Attack: 278
- Defense: 49
- Gold: 18000
- Experience: 10400
- Gems: 1
- Description: It was here before the mine. It will be here after.

# Opponent: master1
- Name: Wend the herd girl
- Group: master
- Level: 1
- Health: 28
- Attack: 11
- Defense: 1
- Gold: 0
- Experience: 0
- Description: She has kept wolves off the flock with a stick since she was nine.

# Opponent: master2
- Name: Corvin the miller's son
- Group: master
- Level: 2
- Health: 56
- Attack: 22
- Defense: 4
- Gold: 0
- Experience: 0
- Description: Strong as a mill wheel and nearly as fast.

# Opponent: master3
- Name: Halla Ironbraid of the town watch
- Group: master
- Level: 3
- Health: 100
- Attack: 36
- Defense: 7
- Gold: 0
- Experience: 0
- Description: She has broken up every tavern fight for ten years.

# Opponent: master4
- Name: Tam Quickstep the tumbler
- Group: master
- Level: 4
- Health: 160
- Attack: 53
- Defense: 11
- Gold: 0
- Experience: 0
- Description: You will have to hit him first.

# Opponent: master5
- Name: Sister Oriel of the hill chapel
- Group: master
- Level: 5
- Health: 240
- Attack: 74
- Defense: 15
- Gold: 0
- Experience: 0
- Description: She prays for those she knocks down.

# Opponent: master6
- Name: Garrick the caravan guard
- Group: master
- Level: 6
- Health: 340
- Attack: 97
- Defense: 20
- Gold: 0
- Experience: 0
- Description: Thirty roads, thirty scars.

# Opponent: master7
- Name: Ysolde the duellist
- Group: master
- Level: 7
- Health: 460
- Attack: 124
- Defense: 25
- Gold: 0
- Experience: 0
- Description: She has never lost with witnesses present.

# Opponent: master8
- Name: Brother Marn the old campaigner
- Group: master
- Level: 8
- Health: 600
- Attack: 154
- Defense: 31
- Gold: 0
- Experience: 0
- Description: He fought in the war your grandfather told stories about.

# Opponent: master9
- Name: Dame Ketterin the knight
- Group: master
- Level: 9
- Health: 760
- Attack: 187
- Defense: 37
- Gold: 0
- Experience: 0
- Description: Her armour has no dents, and that is not because it is new.

# Opponent: master10
- Name: Varro the silent
- Group: master
- Level: 10
- Health: 940
- Attack: 223
- Defense: 44
- Gold: 0
- Experience: 0
- Description: Nobody has heard him speak. Many have heard him strike.

# Opponent: master11
- Name: Old Rook your teacher
- Group: master
- Level: 11
- Health: 1140
- Attack: 262
- Defense: 51
- Gold: 0
- Experience: 0
- Description: He puts down his cup. He has waited for this day.
