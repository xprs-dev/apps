# Title: Dragon
# About: Fight monsters, get stronger every day, win a heart in the tavern, and kill the dragon on the mountain.
# Was: cinder
# Color: #9A3412
# Picture: media/dragon/start.svg
# Name: Dragon
# Short: Fight monsters, get stronger every day and kill the dragon.
# Start: start
# Home: square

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
- Heals: 5
- Gems: 0
- Luck: 0
- Crit: 0
- Charm: 0
- Flowers: 0
- Map: 0
- Raids: 2
- Lore: 0
- Renown: 0
- Stars: 0
- Wins: 0
- Duels: 5

# Screen
- meter Health|{Health}|{MaxHealth}
- chips {Level} Level, {Gold} Gold, {Bank} Bank, {Fights} Fights left, {Potions} Potions

# Players
- Card: Level, MaxHealth, Attack, Defense, Gold, Kills, Renown, Rested, Struck, Gift, Given, Quiet, Days, Stars, Classes, Wins
- Star: Stars
- Harder: Stars * 10
- Rank: T.Stars * 100000000 + T.Renown * 1000000 + T.Level * 10000 + T.Kills
- Score: Kills * 10 + (Level - 1) * Level * 100 + Renown * 20000
- Total: Earned = Gold + Bank
- Active: T.Days > 0 and (T.Kills >= 3 or T.Level > 1 or T.Renown > 0 or T.Stars > 0)
- List: {place}. {T.Name}: level {T.Level}, {T.Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}{", dragon killed" * (T.Renown + T.Stars > 0)}{", master of all classes" * (T.Classes >= 3)}

# Hall: stars
- Name: Star heroes
- Score: Stars
- Letter: Dragon: I passed you among the star heroes. I have {mine} stars, you have {theirs}. The hard road is waiting for you!

# Hall: classes
- Name: Classes mastered
- Score: M1 + M2 + M3
- Letter: Dragon: I passed you in the Hall of Heroes. I killed the dragon with {mine} kinds of fighter, you with {theirs}.

# Hall: arena
- Name: Most wins in the arena
- Score: Wins
- Letter: Dragon: I passed you in the Hall of Heroes. I won {mine} fights in the arena, you won {theirs}. Come and take your place back!

# Hall: points
- Name: Most points
- Score: Kills * 10 + (Level - 1) * Level * 100 + Renown * 20000
- Letter: Dragon: I passed you in the Hall of Heroes. I have {mine} points, you have {theirs}. Come and take your place back!

# Hall: fights
- Name: Most fights won
- Score: Kills
- Letter: Dragon: I passed you in the Hall of Heroes. I won {mine} fights, you won {theirs}. Come and take your place back!

# Hall: gold
- Name: Most gold earned
- Score: Earned
- Letter: Dragon: I passed you in the Hall of Heroes. I earned {mine} gold, you earned {theirs}. Come and take your place back!

# Hall: days
- Name: Most days in town
- Score: Days
- Letter: Dragon: I passed you in the Hall of Heroes. I was here on {mine} days, you on {theirs}. Come and take your place back!

# Hall: streak
- Name: Longest time without a missing day
- Score: Best
- Letter: Dragon: I passed you in the Hall of Heroes. I was here {mine} days in a row, your best is {theirs}. Come back tomorrow, and the day after!

# Hall: thief
- Name: Best thief, in stolen gold
- Score: Stolen
- Letter: Dragon: I passed you in the Hall of Heroes. I stole {mine} gold, you stole {theirs}. Come and take your place back!

# Hall: friends
- Name: Most players brought to town
- Score: Invited
- Letter: Dragon: I passed you in the Hall of Heroes. I brought {mine} players to town, you brought {theirs}. Come and take your place back!

# Daily
>|yellow * * * A new day begins * * *
- if Chest: gone = max(0, Day - Last); Owe += gone
- if Chest: rent = 10 * Level * Level; ahead = min(Owe, Ahead); Ahead -= ahead; Owe -= ahead
- if Chest: paid = min(Owe, Bank / rent); Bank -= paid * rent; Owe -= paid
- if Chest: more = min(Owe, Gold / rent); Gold -= more * rent; Owe -= more; paid += more
- if Chest and paid > 0: say The rent for your chest in the tavern was paid: {paid * rent} gold for {paid} day{"s" * (paid > 1)}.
- if Chest and Owe > 14: empty; Chest = 0; Owe = 0; Ahead = 0; say- You did not pay the rent for your chest for two weeks. Everything in it is gone.
- if Chest and Owe > 0: say- You owe the rent for your chest for {Owe} days: {Owe * rent} gold. It is locked until you pay. After 7 days your things are sold in a yard sale, and after 14 days the rest is lost.
- if Last == Day - 1: Streak += 1
- if Last != Day - 1: Streak = 1
- Last = Day
- Days = max(Days + 1, Streak)
- Fights = 15
- if Streak > 1: gift = 15 * Level * Level * min(Streak, 7); Gold += gift; say+ You are here {Streak} days in a row. The town gives you {gift} gold.
- if Streak % 7 == 0: Gems += 1; say+ A full week! You also get a gem.
- if V3: mark 1
- if V3 and Streak > Best and Best > 1: say+ You were never here so many days in a row before!
- if V3 and Streak > Best: Best = Streak; BestDay = Day
- if V3 == 0: V3 = 1; Since = Day; Older = Kills; Late = Kills + Wins > 0 or Days > 1; Best = Streak; BestDay = Day; mark 1, Streak
- if shared and (Streak == 7 or Streak == 14 or Streak == 30 or Streak == 50 or Streak % 100 == 0 or Streak == 365): news {Name} has been in town {Streak} days in a row!
- if Married or Home: Rested = 1
- if Rested: Fights += 3; say+ You slept in a real bed. You can fight 3 more times today.
- Rested = 0
- Skill = 1 + Level / 5
- Song = 0
- Dice = 3
- Races = 5
- Heals = 5
- SatDay = Day; Words = 3; Cups = 3; Lies = 1; Ate = 0; Petal = 0
- Arm = 0
- Flirted = 0
- Help = Partner * (1 + (Saga >= 29))
- Open = Met and Saga < 34 and Level >= max(1, Gate) and Trust >= 2 * Saga and (Saga != 33 or Done)
- Mood = random(1, 4)
- Raids = 2
- Duels = 5
- Tried = 0
- Chain = 0
- Job = 1 + Day % 3
- JobDone = 0
- Bounty = 3 + Level / 2
- BountyPaid = 0
- if Bank >= 20: more = min(Bank / 20, 500 * Level); Bank += more; say+ Your gold in the bank has grown by {more}.
- if Health < MaxHealth: Health = MaxHealth; say+ You slept well, and nothing hurts any more. You have full health.

# Sheet
- pair Level: {Level}
- if Path > 0: pair Fighter: {Path: Warrior|Guardian|Thief}
- pair Health: {Health} of {MaxHealth}
- pair Experience: {Experience} of {Need}
- pair Attack: {Attack}
- pair Defense: {Defense}
- if Luck > 0: pair Luck: {Luck}
- if Crit > 0: pair Perfect hits: +{Crit}
- pair Gold: {Gold}
- if Bank > 0: pair Gold in the bank: {Bank}
- if Gems > 0: pair Gems: {Gems}
- if Potions > 0: pair Potions: {Potions}
- if Flowers > 0: pair Flowers: {Flowers}
- pair Fights left today: {Fights}
- if Stars > 0: pair Stars: ({Stars}*)
- if Wins > 0: pair Wins in the arena: {Wins}
- say+ You have been here {Streak} day{"s" * (Streak != 1)} in a row. Your longest run: {max(Best, Streak)}. All your fights and your year stand in the town under "Your statistics".

# Scene: start
## View:
- photo dragon/start
> A dragon lives on the mountain above the town of Greenhill. At night it comes down and takes the sheep. Last week it took people.
>
> You are new in town. You have an old sword and 60 gold. Old Ben teaches people how to fight. He looks at you and says: "You are not strong yet. But I like your eyes. What kind of fighter are you?"

## Choice:
- [Warrior. You hit hard](#scene-arrived) do Path = 1; Attack += 2
- [Guardian. You have more health, and your shield stops enemies](#scene-arrived) do Path = 2; MaxHealth += 6; Health += 6
- [Thief. You are lucky, and you can steal gold and run](#scene-arrived) do Path = 3; Luck += 5

# Scene: arrived
## Do:
- if not shared: go #scene-square
- recall
- if asked: go #scene-square
- count
- if players == 0: go #scene-square
> A guard with a big book stands at the gate of the town. "One question before you go in," he says. "Who told you about this place? They get a gem when you reach level 3."

## Choice:
- [Nobody. I found it myself](#scene-square) do forget
- [A friend, and I tell you who](#scene-arrived-who)

# Scene: arrived-who
> The guard opens his book. "Show me the name."

## Player:
- [{T.Name}, level {T.Level}](#scene-arrived-did) if T.Days > 0 do remember; tell say+ {Name} came to town because of you. You get a gem when they reach level 3.

## Choice:
- [Nobody. I found it myself](#scene-square) do forget

# Scene: arrived-did
## Do:
- letter Dragon: I am in Greenhill now, because of you. What do I have to know?
> The guard writes it down. "Good friends are worth more than gold," he says, and opens the gate.

## Choice:
-< [Go into the town](#scene-square)

# Scene: square
## Do:
- if V2 == 0: Past = Renown; Dragons = Renown; V2 = 1
- if V3 == 0: V3 = 1; Since = Day; Older = Kills; Late = Kills + Wins > 0 or Days > 1; Best = max(1, Streak); BestDay = Day; mark 1, max(1, Streak)
- Arena = 0
- Chain = 0
- Days = max(Days, 1)
## View:
- photo dragon/town
- if Level < 12: meter Experience|{min(Experience, Need)}|{Need}
>|yellow GREENHILL
> You are in the town. Level {Level}, health {Health} of {MaxHealth}, {Gold} gold. You can fight {Fights} more times today.

## Do:
- done = min(20, Experience * 20 / max(1, Need))
- if Level < 12 and shared: say|green Next level [{"#" * done}{"-" * (20 - done)}]
- if Stars > 0: say You are on the hard road, with {Stars} star{"s" * (Stars > 1)}. Every monster is {Stars * 10}% stronger for you.
- if Experience >= Need and Level < 12 and Tried == 0: say+ You are ready for the next level! Go to Old Ben.
- if Gold >= 150 * Level * Level: say- You carry a lot of gold. If you lose a fight or somebody robs you, it is gone. Take it to the bank!
- if Fights == 0 and Rested == 0: say You are tired. Come back tomorrow for 15 new fights. Before you go: put your gold in the bank, and sleep in the tavern.
- if Fights == 0 and Rested: say You are tired. Come back tomorrow for 18 new fights.

## Choice:
- [The forest. Fight monsters for gold](#scene-darkwood)
- [The bank. Keep your gold safe ({Bank} gold there now)](#scene-bank)
- [The healer. Get your health back](#scene-healer)
- [The weapon shop. Hit harder](#scene-weapons)
- [The armour shop. Get hurt less](#scene-armour)
- [Old Ben. Win against a teacher and reach the next level](#scene-yard)
- [The tavern. Lucia, music, rat races and a safe bed](#scene-inn)

## Answer:
- [Answer the letter from {T.Name}](#scene-post-one)

## Choice:
- [Your bag. {things} of 8 things in it](#scene-bag) if Chest == 0
- [Your bag and your chest. {things} of 8 and {stored} of 30 things](#scene-bag) if Chest
- [Your statistics. {Streak} day{"s" * (Streak != 1)} in a row](#scene-stats)
- [The news board. News, best players and a job for today](#scene-board)
- [The market. Buy and sell between players](#scene-market) if shared
- [The post office. Private letters to other players](#scene-post) if shared
- [The arena. Challenge other players ({Duels} left today)](#scene-arena) if shared
- [The camp. Rob players who sleep outside](#scene-fields) if shared
- [The old mine. Strong monsters, and gems](#scene-mine) if Level >= 4
- [The wise man. He makes you stronger for gems](#scene-hermit) if Gems > 0 or Level >= 4
- [The Hall of Heroes. The best of all players](#scene-hall) if shared
- [The old gate. It opens when enough players come](#scene-gate) if shared
- [The mountain. Fight the dragon](#scene-peak) if Level >= 12 and Done == 0
- [The mountain. Three roads begin where the dragon died](#scene-after) if Done

# Scene: darkwood
## View:
- photo dragon/forest
>|green THE FOREST
> It is dark between the trees, and something is watching you. Health {Health} of {MaxHealth}. Fights left today: {Fights}.

## Do:
- if Fights <= 0: say You are too tired to fight. Come back tomorrow.

## Choice:
- [Look for a fight](#scene-hunt) if Fights > 0 do Fights -= 1
- [Drink a healing potion ({Potions} left)](#scene-darkwood-rest) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town](#scene-square)

# Scene: darkwood-rest
> The potion tastes bad, but it helps.
## Do:
- pause 1.5
- say+ You drank a healing potion. Health {Health} of {MaxHealth}. You have {Potions} left.
- pause 2
- go #scene-darkwood

# Scene: hunt
## Do:
- Where = 1
## Random:
- 35% [You smell smoke between the trees.](#scene-tale-caravan) if Tale == 0 and Level >= 2
- 35% [Somebody is crying, very close to you.](#scene-tale-boy) if Tale == 1 and Level >= 4
- 35% [You see a red light, deep in the forest.](#scene-tale-shrine) if Tale == 2 and Level >= 7
- 35% [You come to a hill that you have never seen before.](#scene-tale-grave) if Tale == 3 and Level >= 10
- 5% [Something small is following you.](#scene-dog) if Dog == 0
- 5% [An old piece of paper hangs on a tree.](#scene-map)
- 3% [An old man sits beside the path.](#scene-beggar)
- 3% [Your foot hits something under the leaves.](#scene-cache)
- 2% [You hear water.](#scene-pond)
- 3% [The ground breaks under your feet!](#scene-snare)
- 3% [A small man with a big bag waves at you.](#scene-pedlar)
- 3% [Red flowers grow beside the path.](#scene-flowers)
- 2% [You find an old stone statue.](#scene-idol)
- 2% [Somebody calls for help.](#scene-traveller) if Helped < 3
- 2% [A man in black waits on the path.](#scene-rider) if Level >= 3

## Fight:
- [Something moves in front of you!](#fight-wood) -> win:#scene-wood-won; lose:#scene-slain; flee:#scene-wood-fled

# Scene: wood-fled
## Do:
- WoodRan += 1
- mark 1
- go #scene-darkwood

# Scene: wood-won
## Do:
- WoodWon += 1
- mark 1
- roll = random(1, 1000)
- if Seen == 0: roll = 50
- if roll <= 3: find rare
- if roll > 3 and roll <= 18: find good
- if roll > 18 and roll <= 75: find common
- if roll <= 75: Seen = 1
- Kills += 1
- Chain += 1
- if Chain >= 3: bonus = 3 * Level * Level * min(Chain, 10); Gold += bonus; say+ {Chain} wins in a row! Bonus: {bonus} gold. The bonus grows until you go back to town.
- if Chain == 2: say One more win in a row and you get a bonus.
- if shared and (Chain == 1 or Kills == 3): count
- if was < 10 and most >= 10: news Ten players in one week! The first lock of the old gate is open.
- if was < 20 and most >= 20: news Twenty players in one week! The second lock of the old gate is open.
- if was < 30 and most >= 30: news Thirty players in one week! The last lock of the old gate is open.
- was = Bounty
- if Bounty > 0: Bounty -= 1
- if Job == 1 and was == 1: JobDone = 1; say+ You finished the job of today. Get your money at the news board.
- if Job == 2 and Chain == 5: JobDone = 1; say+ Five wins in a row! You finished the job of today. Get your money at the news board.
- if Experience >= Need and Level < 12: say+ You are ready for the next level. Go to Old Ben!
> Health {Health} of {MaxHealth}. You carry {Gold} gold. Experience {Experience} of {Need}.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
- [Look for the next fight ({Fights} left)](#scene-hunt) if Fights > 0 do Fights -= 1
- [Drink a healing potion ({Potions} left)](#scene-wood-rest) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town with your gold](#scene-square)

# Scene: wood-rest
> The potion tastes bad, but it helps. Health {Health} of {MaxHealth}.

## Choice:
- [Look for the next fight ({Fights} left)](#scene-hunt) if Fights > 0 do Fights -= 1
-< [Go back to town with your gold](#scene-square)

# Scene: slain
## Do:
- Fell = Day
- mark 1
- if Where == 1: WoodLost += 1
- if Where == 2: MineLost += 1
- if Where == 3: DragonLost += 1
- lost = Gold
- Gold = 0
- Health = 1
- Fights = 0
- Chain = 0
## View:
- photo dragon/grave
>- YOU LOST THE FIGHT
> Everything is black. Then you smell flowers and tea. Somebody found you and took you to the healer.
## Do:
- if lost > 0: say- All the gold you carried is gone: {lost} gold.
- if Bank > 0: say+ Your {Bank} gold in the bank is safe.
- if lost > 0 and Bank == 0: say Next time, take your gold to the bank first. Nobody can take it from there.
> You cannot fight again today. Tomorrow you will be back on your feet.

## Choice:
-< [Stand up slowly](#scene-square)

# Scene: dog
## Do:
- Fights += 1
## View:
- photo dragon/dog
> It is a young dog. It is thin, and it has a cut on one leg. It looks at you and moves its tail a little.

## Choice:
- [Share your food and take the dog with you](#scene-dog-yes) do Dog = 1
-< [Walk on](#scene-darkwood)

# Scene: dog-yes
> The dog eats everything in three seconds. Then it walks beside you as if it had always been there.
>+ You have a dog! Sometimes it bites your enemies in a fight.

## Choice:
-< [Go on together](#scene-darkwood)

# Scene: map
## Do:
- Fights += 1
- Map += 1
- if Map >= 4: go #scene-treasure
> It is a piece of a map! You can see a red cross, but the rest is missing.
>+ You have {Map} of 4 pieces. With all 4 you can find the treasure.

## Choice:
-< [Keep it and go on](#scene-darkwood)

# Scene: treasure
## Do:
- Map = 0
- found = 150 * Level * Level + random(0, 100 * Level)
- Gold += found
- Gems += 1
- find good
- news {Name} found a treasure in the forest: {found} gold!
## View:
- photo dragon/treasure
> The last piece! You put the map together, count your steps from the old tree and start to dig. Your spade hits wood.
>+ A treasure! You get {found} gold and a gem.
> Now you carry {Gold} gold. Everybody would like to have it. Think of the bank.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
- [Take it and run back to town](#scene-square)
- [Go on in the forest](#scene-darkwood)

# Scene: flowers
## Do:
- Fights += 1
- Flowers += 1
> They smell wonderful. You take one with you.
>+ You have a flower. Somebody in the tavern may like it.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: beggar
## Do:
- Fights += 1
## View:
- photo dragon/event
> "I have not eaten today," the old man says. "Do you have something for me?"

## Choice:
- [Give him {10 * Level} gold](#scene-beggar-thanks) if Gold >= 10 * Level do Gold -= 10 * Level; Luck += 1
-< [Walk on](#scene-darkwood)

# Scene: beggar-thanks
> "Thank you. Good luck will find you," he says. You look back after a few steps. There is nobody there.
>+ Luck +1. With more luck you hit harder and run away more easily.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: cache
## Do:
- found = 40 * Level + random(0, 40 * Level)
- Gold += found
- Fights += 1
> Somebody hid a bag here and never came back.
>+ You find {found} gold.

## Choice:
-< [Take it and go on](#scene-darkwood)

# Scene: pond
## Do:
- Health = MaxHealth
- Fights += 2
## View:
- photo dragon/pond
> Small lights dance over the water. You drink, and nothing hurts any more.
>+ You have full health, and you can fight one more time today.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: snare
## Do:
- hurt = max(1, MaxHealth / 6)
- Health = max(1, Health - hurt)
- Fights += 1
> You fall into a deep hole. A hunter made it, and forgot it.
>- You lose {hurt} health.

## Choice:
-< [Climb out and go on](#scene-darkwood)

# Scene: pedlar
## Do:
- Fights += 1
## View:
- photo dragon/event
> "Good prices! Almost honest!" The small man opens his bag. You have {Gold} gold and {Potions} potion{"s" * (Potions != 1)}.

## Choice:
- [Buy a healing potion ({18 * Level} gold)](#scene-pedlar-potion) if Potions < 5 and Gold >= 18 * Level do Gold -= 18 * Level; Potions += 1
- [Buy something for good luck ({60 * Level} gold)](#scene-pedlar-deal) if Gold >= 60 * Level do Gold -= 60 * Level; Luck += 1
-< [Walk on](#scene-darkwood)

# Scene: pedlar-potion
> "Thank you, my friend!" He takes your money and is gone, very fast.
## Do:
- pause 1.5
- say+ You bought a healing potion. You have {Potions} of 5 now, and {Gold} gold.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: pedlar-deal
> "Thank you, my friend!" He takes your money and is gone, very fast.
## Do:
- pause 1.5
- say+ You bought something for good luck. Your luck is {Luck} now.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: idol
## Do:
- Fights += 1
> It is very old. People still bring it gifts. There are a few coins in its stone hands.

## Choice:
- [Give it {20 * Level} gold](#scene-idol-gift) if Gold >= 20 * Level do Gold -= 20 * Level
- [Take the coins. Nobody is looking](#scene-idol-theft)
-< [Walk on](#scene-darkwood)

# Scene: idol-gift
## Do:
- r = random(1, 3)
- if r == 1: MaxHealth += 2; Health += 2; say+ You feel stronger. Your health is now {MaxHealth}, for always.
- if r == 2: Health = MaxHealth; say+ You feel warm. You have full health again.
- if r == 3: say Nothing happens. A bird is laughing at you.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: idol-theft
## Do:
- Luck = max(0, Luck - 2)
- Gold += 5 * Level
> You take {5 * Level} gold. You fall over a root, a branch hits your face, and it begins to rain. It rains only on you.
>- Luck -2.

## Choice:
-< [Go on, fast](#scene-darkwood)

# Scene: traveller
## Do:
- Fights += 1
> A woman sits against a tree. She is hurt. "Wolves," she says. "Please help me. I will not forget it."

## Choice:
- [Give her one of your potions](#scene-traveller-helped) if Potions > 0 do Potions -= 1; Helped += 1
- [Carry her to the healer (this costs you 2 fights)](#scene-traveller-helped) if Fights >= 2 do Fights -= 2; Helped += 1
- [You cannot help her now](#scene-darkwood)

# Scene: traveller-helped
## Do:
- Luck += 1
- if Helped == 1: Bank += 150 * Level; say+ She works for the bank! She puts {150 * Level} gold on your account.
- if Helped == 2: MaxHealth += 5; Health += 5; say+ She is a doctor. She shows you how to stay healthy. Health +5, for always.
- if Helped == 3: Defense += 2; say+ She makes armour. She repairs the weak place in yours. Defense +2, for always.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: rider
## Do:
- Fights += 1
> "I am looking for somebody," says the man in black. "But I have time. A fight for {100 * Level} gold? Nobody dies. If you win, you get double."

## Choice:
- [Fight him for {100 * Level} gold](#fight-rival) if Gold >= 100 * Level do Gold -= 100 * Level -> win:#scene-rider-won; lose:#scene-rider-lost; flee:#scene-rider-lost
-< [Say no and walk on](#scene-darkwood)

# Scene: rider-won
## Do:
- Gold += 200 * Level
- Health = max(Health, MaxHealth / 2)
> The man in black sits on the ground and laughs. "Very good! Take the money."
>+ You get {200 * Level} gold.
## Do:
- find common

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Go on](#scene-darkwood)

# Scene: rider-lost
## Do:
- Health = max(Health, MaxHealth / 3)
>- You lose {100 * Level} gold.
> He helps you up. "We will meet again," he says.

## Choice:
-< [Go on](#scene-darkwood)

# Scene: tale-caravan
## Do:
- Fights += 1
- Tale = 1
## View:
- photo dragon/wagon
>|yellow THE STORY, PART 1 OF 4
> You find six burnt wagons. The town has been waiting for them for weeks. The iron on the wheels has melted. Only a dragon can do this.
>
> But there are no dead people here. You see many footprints, and they all go to the mountain. Somebody took these people away.

## Choice:
- [Look for things of value in the wagons](#scene-tale-caravan-loot)
- [Follow the footprints](#scene-tale-caravan-tracks)

# Scene: tale-caravan-loot
## Do:
- found = 120 + random(0, 80)
- Gold += found
> Under a wagon you find a broken box.
>+ You find {found} gold.
> Beside it lies a piece of red cloth. It comes from the coat of a monk.

## Choice:
-< [Go back to the path](#scene-darkwood)

# Scene: tale-caravan-tracks
## Do:
- Lore += 1
- Luck += 1
> The footprints stop at a big stone. On the stone is a sign: a ring with a flame inside. You know this sign. Somebody has drawn it on a door in Greenhill!
>
> So the dragon has friends in town.
>+ You know more about the dragon now. Luck +1.

## Choice:
-< [Go back to the path](#scene-darkwood)

# Scene: tale-boy
## Do:
- Fights += 1
## View:
- photo dragon/monk
>|yellow THE STORY, PART 2 OF 4
> A boy hides in a hollow tree. "The red monks took my father up the mountain," he says. "Now they are looking for me."
>
> Then you hear steps. A monk with a red coat and a long knife comes out of the trees. He looks at the boy. Then he looks at you.

## Choice:
- [Protect the boy](#opponent-ashhunter) -> win:#scene-tale-boy-won; lose:#scene-slain; flee:#scene-wood-fled
- [Walk away](#scene-darkwood)

# Scene: tale-boy-won
## Do:
- Tale = 2
- Lore += 1
- Defense += 3
- Kills += 1
- WoodWon += 1
- mark 1
> The boy is called Leo. On the way home he tells you everything. The red monks bring animals and people to the dragon. "They want it to grow," he says.
>
> His uncle has the armour shop. He does not say much. He takes the best metal he has and makes your armour stronger.
>+ Defense +3, for always. You know more about the dragon now.

## Choice:
-< [Go back to town](#scene-square)

# Scene: tale-shrine
## Do:
- Fights += 1
## View:
- photo dragon/monk
>|yellow THE STORY, PART 3 OF 4
> You find a circle of stones with a fire in the middle. A monk sits there with his back to you and sings to the mountain. Beside him lies a book.

## Choice:
- [Attack the monk](#opponent-ashpriest) -> win:#scene-tale-shrine-won; lose:#scene-slain; flee:#scene-wood-fled
- [Steal the book and go, very quietly](#scene-tale-shrine-read)

# Scene: tale-shrine-read
## Do:
- Tale = 3
- Lore += 1
> You are gone before he turns around. In the book you read: "First the dragon breathes in. Then its chest shines. Then comes the fire. Hide behind your shield."
>+ Now you know: guard when its chest shines!

## Choice:
-< [Go back to the path](#scene-darkwood)

# Scene: tale-shrine-won
## Do:
- Tale = 3
- Lore += 2
- Frost += 1
- Kills += 1
- WoodWon += 1
- mark 1
> The monk falls. In his book you read: "First the dragon breathes in. Then its chest shines. Then comes the fire. Hide behind your shield."
>
> Under his coat you find a small bottle. It is so cold that it hurts your hand.
>+ You have a bottle of ice water. Throw it at the dragon! And guard when its chest shines.

## Choice:
-< [Go back to the path](#scene-darkwood)

# Scene: tale-grave
## Do:
- Fights += 1
- Tale = 4
## View:
- photo dragon/grave
>|yellow THE STORY, PART 4 OF 4
> There is one grave on the hill, with an old sword in the ground. On the stone you read: ADAM. HE WENT UP THE MOUNTAIN.
>
> You hear a voice in the wind. "So you want to go there too. Then tell me: what does the dragon do before the fire comes?"

## Choice:
- [It breathes in, and its chest shines](#scene-tale-grave-right) if Lore >= 2
- [I do not know](#scene-tale-grave-wrong)
- [It makes a loud noise](#scene-tale-grave-wrong) if Lore < 2

# Scene: tale-grave-right
## Do:
- Attack += 15
- Luck += 2
> "Yes," says the voice. "I learned that too late. Take my strength with you." The old sword begins to shine, and so does your weapon.
>+ Attack +15 and luck +2, for always.

## Choice:
-< [Say thank you and go](#scene-darkwood)

# Scene: tale-grave-wrong
## Do:
- Lore += 2
> "Then listen, and live longer than I did. It breathes in. Its chest shines. Then comes the fire. When you see that, do not hit. Guard!"
>+ Now you know what to do.

## Choice:
-< [Say thank you and go](#scene-darkwood)

# Scene: mine
## Do:
- Where = 2
## View:
- photo dragon/mine
>|orange THE OLD MINE
> Nobody works here any more. The monsters down there are stronger than in the forest, but some of them have gems. Each time you go down costs 2 fights. Health {Health} of {MaxHealth}. Fights left today: {Fights}. Gems: {Gems}.

## Choice:
- [Take a lamp and go down (2 fights)](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine-fled
- [Drink a healing potion ({Potions} left)](#scene-mine-rest) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town](#scene-square)

# Scene: mine-rest
> The potion tastes bad, but it helps.
## Do:
- pause 1.5
- say+ You drank a healing potion. Health {Health} of {MaxHealth}. You have {Potions} left.
- pause 2
- go #scene-mine

# Scene: mine-fled
## Do:
- MineRan += 1
- mark 1
- go #scene-mine

# Scene: mine-won
## Do:
- MineWon += 1
- mark 1
- roll = random(1, 1000)
- if Seen == 0: roll = 50
- if roll <= 8: find rare
- if roll > 8 and roll <= 43: find good
- if roll > 43 and roll <= 140: find common
- if roll <= 140: Seen = 1
- Kills += 1
- was = Bounty
- if Bounty > 0: Bounty -= 1
- if Job == 1 and was == 1: JobDone = 1; say+ You finished the job of today. Get your money at the news board.
- if Experience >= Need and Level < 12: say+ You are ready for the next level. Go to Old Ben!
> Something shines on the ground. You have {Gems} gems now. Health {Health} of {MaxHealth}, {Gold} gold, experience {Experience} of {Need}.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
- [Go deeper (2 fights)](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine-fled
- [Go up again](#scene-mine)
-< [Go back to town](#scene-square)

# Scene: yard
## View:
- photo dragon/yard
>|orange THE SCHOOL OF OLD BEN
> Old Ben sits in the sun and drinks his tea. "You have {Experience} experience," he says.

## Do:
- if Level >= 12: say "I cannot teach you more. Now go and get that dragon."
- if Level < 12 and Experience < Need: say "You need {Need} for the next level. Go and fight some more."
- if Level < 12 and Experience >= Need and Tried == 1: say "You had your chance today. Come back tomorrow."
- if Level < 12 and Experience >= Need and Tried == 0: say "You are ready! Win this fight and you reach level {Level + 1}."

## Choice:
- [Fight the teacher](#fight-master) if Level < 12 and Experience >= Need and Tried == 0 do Tried = 1 -> win:#scene-raised; lose:#scene-humbled; flee:#scene-yard
-< [Go back to town](#scene-square)

# Scene: raised
## Do:
- BenWon += 1
- mark 1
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
## View:
- photo dragon/levelup
>+ LEVEL {Level}! You are now: {Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}
> Old Ben laughs. "I knew it! Look at you!" You are stronger now: health {MaxHealth}, attack {Attack}, defense {Defense}.

## Do:
- news {Name} reached level {Level}.
- if Level == 3 and shared: recall
- if Level == 3 and shared and got: forget; tell Invited += 1; Gems += 1; Bank += 100 * Level; say+ {Name} came to town because of you, and is level 3 now. You get a gem and gold for your bank account.
- if Level == 3 and shared and got: letter Dragon: I am level 3 now! You brought me here, so you get a gem.
- seen = Met and Love > 0
- if seen: Trust += 2
- if seen and Level == 2: say {Love: Lucia|Daniel} sits on the wall of the school, and has seen it all. "A Walker," {Love: she|he} says. "Now you can walk me home. And there is a door in my cellar that I can show to a Walker."
- if seen and Level == 3: say "A Fighter!" {Love: Lucia|Daniel} shouts it over the whole square, and the baker drops a bread. "Come tonight. There is a place in my house that is nothing for people who fall down."
- if seen and Level == 4: say {Love: Lucia|Daniel} looks at you from far, with the arms crossed, and nods once, slowly. A Hunter. {Love: She|He} needed one. You will soon know why.
- if seen and Level == 5: say {Love: Lucia|Daniel} runs over the square and jumps at you, and you both fall into the dust in front of Old Ben. "A Soldier!" {Love: she|he} says. "I had a bet with Big Bob. I am rich!"
- if seen and Level == 6: say "Captain," says {Love: Lucia|Daniel}, and stands straight like a soldier. Then {Love: she|he} is serious. "A Captain can hear things that a Soldier cannot. I think that I am ready to tell you something."
- if seen and Level == 7: say "A Knight," says {Love: Lucia|Daniel}, and takes your arm in front of everybody. "Knights are for towers. Everybody knows that. I may have a tower for you."
- if seen and Level == 8: say {Love: Lucia|Daniel} stands at the gate of the school. "Champion," {Love: she|he} says. "I have waited for that word. Champions get to see the sea."
- if seen and Level == 9: say "Hero," says {Love: Lucia|Daniel} quietly. {Love: She|He} does not shout it. {Love: She|He} puts a hand flat on your chest, and leaves it there for a moment. "Old Ben says that a Hero does not fight alone. I have an idea about that."
- if seen and Level == 10: say {Love: Lucia|Daniel} waits until Old Ben has gone. "Master," {Love: she|he} says. "There is a question that I only want to hear from a Master. You know which one. Do not ask it here. I have dust in my eye."
- if seen and Level == 11: say "A Legend," says {Love: Lucia|Daniel}. "They will sing about you. I will have to listen to it every evening, with the wrong words." {Love: She|He} tries to laugh. "One more level. I can count. I wish that I could not."
- if seen and Level == 12: say {Love: Lucia|Daniel} is not at the school. {Love: She|He} stands on the roof of the tavern, and looks at the mountain, and then down at you. {Love: She|He} lifts one hand. You lift yours. There is nothing to shout.
- if seen: say+ {Love: Lucia|Daniel} is proud of you. There is something new for you at the bar.
- if Level == 2: say New: things happen in the forest now. Look for the smoke.
- if Level == 3: say New: the shops can make your weapon and your armour better.
- if Level == 4: say+ New: the old mine is open. The monsters there have gems, and the wise man makes you stronger for them.
- if Level == 5 or Level == 10: say+ New: you can use your special move one more time each day.
- if Level == 12: say+ "There is nobody left who can teach you," says Old Ben. "Go up the mountain. Kill the dragon."

## Choice:
-< [Go back to town](#scene-square)

# Scene: humbled
## Do:
- BenLost += 1
- mark 1
- Health = max(1, MaxHealth / 4)
> You lie on the ground and look at the sky. "Not bad," says Old Ben. "Buy something better in the shops and try again tomorrow."
## Do:
- seen = Met and Love > 0 and boons(Crit) == 0
- if seen: boon Crit 2 10
- if seen: say In the evening {Love: Lucia|Daniel} puts something cold on your eye. "I watched from the roof," {Love: she|he} says. "I watch all of them. This teacher is slow on the left side, after the third hit. Wait for it tomorrow."
- if seen: say+ For two days you hit the weak places more often: crit +10.

## Choice:
-< [Go back to town](#scene-square)

# Scene: weapons
## View:
- photo dragon/weapons
>|cyan THE WEAPON SHOP
> You carry {Gold} gold, and there is {Bank} in the bank. The shop pays half of the price for an old weapon.
>
>+ {worn(weapon): You fight with this now: }{Worn.weapon}{worn(weapon): , }{Worn.weapon.Gives}{1 - worn(weapon): You have only your old sword. It adds nothing to your attack}.

## Choice:
- [Sell my weapon](#scene-weapons-sell) if owned(weapon) > 0
- [Knife: attack +4 ({1 + worn(knife): 80 gold|you have it})](#item-knife) if Level < 3
- [Small axe: attack +10 ({1 + worn(hatchet): 300 gold|you have it})](#item-hatchet)
- [Short sword: attack +20 ({1 + worn(shortsword): 900 gold|you have it})](#item-shortsword)
- [Hammer: attack +34 ({1 + worn(mace): 2400 gold|you have it})](#item-mace)
- [Long sword: attack +52 ({1 + worn(longsword): 6000 gold|you have it})](#item-longsword)
- [War axe: attack +74 ({1 + worn(waraxe): 14000 gold|you have it})](#item-waraxe)
- [Big spear: attack +100 ({1 + worn(halberd): 30000 gold|you have it})](#item-halberd)
- [Fire sword: attack +130 ({1 + worn(flamberge): 60000 gold|you have it})](#item-flamberge)
- [Make my weapon sharper: attack +3, for always ({400 * Level * (Honed + 1)} gold)](#scene-weapons-honed) if Level >= 3 and Honed < Level and Gold >= 400 * Level * (Honed + 1) do Gold -= 400 * Level * (Honed + 1); Honed += 1; Attack += 3
-< [Go back to town](#scene-square)

# Scene: weapons-honed
> The stone turns, and sparks fly through the shop.
## Do:
- pause 1.5
- say+ Your weapon is sharper now. Attack +3, for always. You have {Gold} gold.
- pause 2
- go #scene-weapons

# Scene: weapons-sell
## Do:
- if owned(weapon) == 0: go #scene-weapons
> "Old things? I pay half of the price." You carry {Gold} gold. Which one do you want to sell?
## Do:
- if Chest and Owe > 0: say- Your chest in the tavern is locked until you pay the rent. What is in it cannot be sold now.

## Worn:
- [{I.Name}, in your hand ({I.Price / 2} gold)](#scene-weapons-worn) if I.weapon

## Chest:
- [{I.Name}, from your chest ({I.Price / 2} gold)](#scene-weapons-sold) if I.weapon and Owe == 0

## Choice:
-< [Go back to the shop](#scene-weapons)

# Scene: weapons-worn
> You fight with this now: {I.Name}. It gives you {I.Gives}. Without it you fight with your old sword again, until you buy another weapon.

## Choice:
- [Sell it: {I.Name} ({I.Price / 2} gold)](#scene-weapons-sold)
-< [Keep it](#scene-weapons-sell)

# Scene: weapons-sold
## Do:
- scrap
- if got: say The shopkeeper looks at it from all sides, and counts the coins on the table.
- if got: pause 1.5
- if got: Gold += I.Price / 2; say+ You sold it: {I.Name}. You got {I.Price / 2} gold and have {Gold} now.
- if not got: say- You do not have it any more.
- pause 2
- go #scene-weapons

# Scene: armour
## View:
- photo dragon/armour
>|cyan THE ARMOUR SHOP
> You carry {Gold} gold, and there is {Bank} in the bank. The shop pays half of the price for old armour.
>
>+ {worn(armour): You wear this now: }{Worn.armour}{worn(armour): , }{Worn.armour.Gives}{1 - worn(armour): You wear no armour}.

## Choice:
- [Sell my armour](#scene-armour-sell) if owned(armour) > 0
- [Thick coat: defense +2 ({1 + worn(padded): 80 gold|you have it})](#item-padded) if Level < 3
- [Leather armour: defense +5 ({1 + worn(leather): 300 gold|you have it})](#item-leather)
- [Ring armour: defense +9 ({1 + worn(ringmail): 900 gold|you have it})](#item-ringmail)
- [Iron armour: defense +14 ({1 + worn(scale): 2400 gold|you have it})](#item-scale)
- [Steel armour: defense +20 ({1 + worn(chain): 6000 gold|you have it})](#item-chain)
- [Knight armour: defense +27 ({1 + worn(plate): 14000 gold|you have it})](#item-plate)
- [Dragon armour: defense +35 ({1 + worn(wyrmscale): 30000 gold|you have it})](#item-wyrmscale)
- [Magic armour: defense +44 ({1 + worn(runeplate): 60000 gold|you have it})](#item-runeplate)
- [Make my armour fit better: defense +2, for always ({400 * Level * (Fitted + 1)} gold)](#scene-armour-fitted) if Level >= 3 and Fitted < Level and Gold >= 400 * Level * (Fitted + 1) do Gold -= 400 * Level * (Fitted + 1); Fitted += 1; Defense += 2
-< [Go back to town](#scene-square)

# Scene: armour-fitted
> A small hammer goes up and down for a while.
## Do:
- pause 1.5
- say+ Your armour fits better now. Defense +2, for always. You have {Gold} gold.
- pause 2
- go #scene-armour

# Scene: armour-sell
## Do:
- if owned(armour) == 0: go #scene-armour
> "Old things? I pay half of the price." You carry {Gold} gold. Which one do you want to sell?
## Do:
- if Chest and Owe > 0: say- Your chest in the tavern is locked until you pay the rent. What is in it cannot be sold now.

## Worn:
- [{I.Name}, you wear it ({I.Price / 2} gold)](#scene-armour-worn) if I.armour

## Chest:
- [{I.Name}, from your chest ({I.Price / 2} gold)](#scene-armour-sold) if I.armour and Owe == 0

## Choice:
-< [Go back to the shop](#scene-armour)

# Scene: armour-worn
> You wear this now: {I.Name}. It gives you {I.Gives}. Without it you have no armour until you buy another one.

## Choice:
- [Sell it: {I.Name} ({I.Price / 2} gold)](#scene-armour-sold)
-< [Keep it](#scene-armour-sell)

# Scene: armour-sold
## Do:
- scrap
- if got: say The shopkeeper looks at it from all sides, and counts the coins on the table.
- if got: pause 1.5
- if got: Gold += I.Price / 2; say+ You sold it: {I.Name}. You got {I.Price / 2} gold and have {Gold} now.
- if not got: say- You do not have it any more.
- pause 2
- go #scene-armour

# Scene: bag
## View:
- title Your bag
> You have {things} of 8 things with you. Each of them works while it is in your bag, two of the same work only once. Nobody can take them from you. Choose one to look at it.
## Show:
- if things == 0: say There is nothing in it yet. Win fights in the forest and look on the ground.
- if waiting: say- Something still waits for a place in your bag.
- if Chest == 0 and things >= 6: say Your bag is nearly full. A chest in the tavern keeps 30 more things.

## Choice:
- [Your bag is full. Choose what happens with the new thing](#scene-bagfull) if waiting
- [Your chest. Put things in or take them out ({stored} of 30)](#scene-chest) if Chest do FromBag = 1
- [Rent a chest in the tavern. It keeps 30 more things ({10 * Level * Level} gold a day)](#scene-chest-rent) if Chest == 0 do FromBag = 1

## Bag:
- [{I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-bag-look)

## Choice:
-< [Go back to town](#scene-square)

# Scene: bag-look
## View:
- title {I.Name}
>|yellow {I.Name}
> {I.Story}
>+ It gives you: {I.Gives}.
## Show:
- if Level < I.Level: say- It does nothing yet. It works from level {I.Level}.
- if Level >= I.Level and I.Works == 0: say- It does nothing now: you have two of the same, and only one of them works.
- if Chest == 0: say If you do not want to carry it and do not want to lose it: the tavern has chests for rent.
- if Chest and Owe > 0: say- Your chest is locked until you pay the rent.

## Choice:
-< [Look at the other things](#scene-bag)
- [Put it into your chest ({stored} of 30 things in it)](#scene-chest-stored) if Chest and Owe == 0 and stored < 30 do FromBag = 1
- [Throw it away, for always](#scene-bag-gone)
-< [Go back to town](#scene-square)

# Scene: bag-gone
## Do:
- throw
- if got: say You throw it away: {I.Name}. After a few steps you look back. It is gone already.
- if not got: say There is nothing to throw away.

## Choice:
- [Go on in the forest](#scene-darkwood) if Chain > 0
-< [Look at the other things](#scene-bag)
-< [Go back to town](#scene-square)

# Scene: bagfull
## Do:
- hold
- if not got: go #scene-bag
> You hold it in your hand: {I.Name} ({I.Gives}). Your bag has room for 8 things, and it is full.
## Show:
- room = Chest and Owe == 0 and stored < 30
- if room: say Your chest in the tavern has room: {stored} of 30 things are in it. The boy of the tavern carries things there for you.
- if Chest and Owe > 0: say- Your chest in the tavern is locked until you pay the rent.
- if Chest and Owe == 0 and stored >= 30: say- Your chest in the tavern is full too.
- if Chest == 0: say With a chest in the tavern you could keep 30 more things. You can rent one there.
- if not room: say What do you leave behind?

## Choice:
- [Send the new one to your chest: {I.Name}](#scene-bagfull-sent) if room do hold
- [Take it, and send something else to your chest](#scene-bagfull-chest) if room
- [Take it, and throw something else away](#scene-bagfull-throw) if room

## Bag:
- [Leave this behind: {I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-bag-gone) if not room

## Choice:
- [Leave the new one behind](#scene-bag-gone) do hold

# Scene: bagfull-chest
## Do:
- hold
- if not got: go #scene-bag
> Your new one takes its place in the bag: {I.Name} ({I.Gives}). What goes to your chest?

## Bag:
- [Send this to your chest: {I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-bagfull-sent)

## Choice:
-< [Go back](#scene-bagfull)

# Scene: bagfull-throw
## Do:
- hold
- if not got: go #scene-bag
> Your new one takes its place in the bag: {I.Name} ({I.Gives}). What do you throw away?

## Bag:
- [Leave this behind: {I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-bag-gone)

## Choice:
-< [Go back](#scene-bagfull)

# Scene: bagfull-sent
## Do:
- store
- if got: say You give it to the boy of the tavern, and he runs.
- if got: pause 1.5
- if got: say+ It is in your chest now: {I.Name}. {stored} of 30 things are in the chest, and {things} of 8 in your bag.
- if not got: say- That did not work.

## Choice:
- [Go on in the forest](#scene-darkwood) if Chain > 0
-< [Look into your bag](#scene-bag)
-< [Go back to town](#scene-square)

# Scene: healer
## View:
- photo dragon/healer
>|green THE HEALER
> Health {Health} of {MaxHealth}. One point of health costs {Level} gold. You carry {Gold} gold and {Potions} potion{"s" * (Potions != 1)}.
> The healer works for you at most five times a day. Left today: {Heals}.{" Your body needs rest now. Come back tomorrow." * (Heals == 0)}

## Choice:
- [Heal me completely ({(MaxHealth - Health) * Level} gold)](#scene-healer-healed) if Heals > 0 and Health < MaxHealth and Gold >= (MaxHealth - Health) * Level do Heals -= 1; Gold -= (MaxHealth - Health) * Level; Health = MaxHealth
- [Heal me for all my gold](#scene-healer-healed) if Heals > 0 and Health < MaxHealth and Gold < (MaxHealth - Health) * Level and Gold >= Level do Heals -= 1; heal = Gold / Level; Health += heal; Gold -= heal * Level
- [Buy a healing potion ({30 * Level} gold)](#scene-healer-potion) if Potions < 5 and Gold >= 30 * Level do Gold -= 30 * Level; Potions += 1
-< [Go back to town](#scene-square)

# Scene: healer-healed
> The healer washes your wounds and gives you something bitter to drink.
## Do:
- pause 1.5
- if Health == MaxHealth: say+ You are healed completely. Health {Health} of {MaxHealth}.
- if Health < MaxHealth: say+ You feel better. Health {Health} of {MaxHealth}.
- pause 2
- go #scene-healer

# Scene: healer-potion
> The healer fills a small bottle and closes it well.
## Do:
- pause 1.5
- say+ You bought a healing potion. You have {Potions} of 5 now, and {Gold} gold.
- pause 2
- go #scene-healer

# Scene: bank
## View:
- photo dragon/bank
>|yellow THE BANK OF GREENHILL
> Gold in the bank is safe. Nobody can rob it, and you keep it when you lose a fight. It also grows a little every day.
> You carry {Gold} gold. In the bank you have {Bank} gold.

## Choice:
- [Put all my gold in the bank ({Gold} gold)](#scene-bank-all) if Gold > 0 do Bank += Gold; Gold = 0
- [Put some gold in the bank](#scene-bank-in) if Gold > 1
- [Take some gold out](#scene-bank-out) if Bank > 1
- [Take all my gold out ({Bank} gold)](#scene-bank-none) if Bank > 0 do Gold += Bank; Bank = 0
- [Send gold to another player](#scene-send) if shared and Level >= 3 and Gold > 0
-< [Go back to town](#scene-square)

# Scene: bank-all
> The man at the bank counts your gold twice and locks it away.
## Do:
- pause 1.5
- say+ You put all your gold in the bank. You have {Bank} gold there now.
- pause 2
- go #scene-bank

# Scene: bank-none
> The man at the bank counts your gold twice. He does not like to see it go.
## Do:
- pause 1.5
- say+ You took all your gold out. You carry {Gold} gold now.
- pause 2
- go #scene-bank

# Scene: bank-in
## View:
- number {max(1, Gold / 2)} Put it in
- zero Go back
- quick {Gold / 4}, {Gold / 2}, {Gold * 3 / 4}, {Gold}
## Ask: Sum 0 to Gold
- [How much gold do you want to put in the bank? You carry {Gold}. Type 0 to go back.](#scene-bank-indid) do Gold -= Sum; Bank += Sum

# Scene: bank-out
## View:
- number {max(1, Bank / 2)} Take it out
- zero Go back
- quick {Bank / 4}, {Bank / 2}, {Bank * 3 / 4}, {Bank}
## Ask: Sum 0 to Bank
- [How much gold do you want to take out? You have {Bank} in the bank. Type 0 to go back.](#scene-bank-outdid) do Bank -= Sum; Gold += Sum

# Scene: send
> Who gets your gold? It goes to their bank account. You can only send what you carry: {Gold} gold.

## Player:
- [{T.Name}, level {T.Level}](#scene-send-sum) if T.Level >= 1

## Choice:
-< [Go back](#scene-bank)

# Scene: send-sum
## Do:
- To = T.Level
## Ask: Sum 0 to min(Gold, 500 * max(1, To))
- [How much gold do you send to {T.Name}? At most {500 * max(1, To)} at once. Type 0 to go back.](#scene-send-did) do To = 0

# Scene: send-did
## Do:
- if Sum == 0: go #scene-bank
- if T.Level == 0: Sum = 0; go #scene-bank
- if T.Gift != Day: T.Gift = Day; T.Given = 0
- room = 500 * T.Level - T.Given
- if room <= 0: Sum = 0; say- {T.Name} cannot take more gold today. Try again tomorrow.
- Sum = min(Sum, max(0, room))
- Gold -= Sum
- T.Given += Sum
- if Sum > 0: tell Bank += {Sum}; Earned -= {Sum}; Gift = {Day}; Given += {Sum}; say+ {Name} sent you {Sum} gold. It is in your bank account.
- if Sum > 0: say+ You sent {Sum} gold to {T.Name}.
- if Sum > 0: letter Dragon: I sent you {Sum} gold. It is in your bank account.
- Sum = 0

## Choice:
- [Leave a letter with it](#scene-post-one) if T.Level > 0 do write
-< [Go back to the bank](#scene-bank)

# Scene: bank-indid
## Do:
- if Sum == 0: go #scene-bank
- say The man at the bank counts your gold twice.
- pause 1.5
- say+ You put {Sum} gold in the bank. You have {Bank} gold there now.
- Sum = 0
- pause 2
- go #scene-bank

# Scene: bank-outdid
## Do:
- if Sum == 0: go #scene-bank
- say The man at the bank counts your gold twice.
- pause 1.5
- say+ You took {Sum} gold out. You carry {Gold} gold now.
- Sum = 0
- pause 2
- go #scene-bank

# Scene: inn
## View:
- photo dragon/tavern
>|orange THE TAVERN
> It is warm, loud and full of people. You carry {Gold} gold.
## Do:
- if Partner and Flirted: say {Love: Lucia|Daniel} looks at you from the bar and smiles. You have time together again tomorrow.
- if not Partner and Flirted: say {Love: Lucia|Daniel} waves at you. At the bar there is always a place for you.

## Choice:
- [Talk to Lucia. She works at the bar{", and she likes you" * (Heart >= 1)}](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 1) do Love = 1
- [Talk to Daniel. He plays the guitar{", and he likes you" * (Heart >= 1)}](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 2) do Love = 2
- [Sit at the bar with {Love: Lucia|Daniel}. Talk, play, eat](#scene-bar) if Met and Love > 0
- [Your chest upstairs. Put things in or take them out ({stored} of 30)](#scene-chest) if Chest do FromBag = 0
- [Rent a chest. It keeps the things you do not use ({10 * Level * Level} gold a day)](#scene-chest-rent) if Chest == 0 do FromBag = 0
- [Rat race. Bet on a rat ({Races} left today)](#scene-ratpick) if Races > 0
- [Dice. Play for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Arm wrestling. Try to beat Big Bob for {30 * Level} gold](#scene-arm) if Arm == 0 and Gold >= 30 * Level do Arm = 1
- [Listen to the music](#scene-bard) if Song == 0 do Song = 1
- [Sit down and talk with other players](#scene-table) if shared
- [Buy somebody a drink and ask for advice (2 gold)](#scene-rumour) if Gold >= 2 do Gold -= 2
- [Sleep here. Nobody can rob you, and you get 3 more fights tomorrow ({15 * Level} gold)](#scene-inn-room) if Rested == 0 and not Married and not Home and Gold >= 15 * Level do Gold -= 15 * Level; Rested = 1
-< [Go back to town](#scene-square)

# Scene: chest-rent
> A long room under the roof, with thirty chests and one very old woman who has the keys. "{10 * Level * Level} gold a day," she says. "I take it from your bank account every day, so you do not have to think of it. The price grows with your level."
>
> "It holds 30 things, and nobody steals from my chests. But things in a chest do not help you in a fight. And if you owe me the rent for a week, I sell your things for almost nothing. After two weeks the rest is gone."

## Show:
- if Gold < 10 * Level * Level: say- You carry only {Gold} gold. That is not enough for the first day.

## Choice:
- [Take the chest. The first day costs {10 * Level * Level} gold](#scene-chest-rented) if Gold >= 10 * Level * Level do Gold -= 10 * Level * Level; Chest = 1; Owe = 0; Ahead = 0
-< [Go back to the bar](#scene-inn) if FromBag == 0
-< [Go back to your bag](#scene-bag) if FromBag

# Scene: chest-rented
> The old woman takes your gold and gives you a small key. Your chest stands under the window, and it is empty.
## Do:
- pause 1.5
- say+ The chest is yours. You can put things in and take them out here, and also in the town under "Your bag and your chest". When your bag is full in the forest, you can send things to it.
- pause 3
- go #scene-chest

# Scene: chest
## View:
- title Your chest
>|yellow YOUR CHEST
> There are {stored} of 30 things in your chest, and {things} of 8 in your bag. Put in what you do not use. It does nothing there, and you can take it out again at any time. The rent is {10 * Level * Level} gold a day.
## Show:
- if Ahead > 0: say It is paid for {Ahead} more day{"s" * (Ahead > 1)}.
- if Owe > 0: say- It is locked. You owe the rent for {Owe} day{"s" * (Owe > 1)}: {Owe * 10 * Level * Level} gold. After 14 days everything in it is lost.
- if things == 0 and stored == 0: say You have nothing to put in yet. Win fights in the forest and look on the ground.
- if Owe == 0 and stored >= 30: say- The chest is full.
- if waiting: hold; say- There is no room in your bag for this: {I.Name} ({I.Gives}).

## Choice:
- [Put the new one into the chest: {I.Name}](#scene-chest-stored) if waiting and Owe == 0 and stored < 30 do hold
- [Put something into the chest](#scene-chest-in) if Owe == 0 and things > 0 and stored < 30
- [Take something out of the chest](#scene-chest-out) if Owe == 0 and stored > 0
- [Pay what I owe ({Owe * 10 * Level * Level} gold)](#scene-chest-paid) if Owe > 0 and Gold >= Owe * 10 * Level * Level do Gold -= Owe * 10 * Level * Level; Owe = 0
- [Pay one week ahead ({70 * Level * Level} gold)](#scene-chest-ahead) if Owe == 0 and Ahead <= 23 and Gold >= 70 * Level * Level do Gold -= 70 * Level * Level; Ahead += 7
- [Give the chest back](#scene-inn) if stored == 0 and Owe == 0 do Chest = 0; Ahead = 0
-< [Go back to the bar](#scene-inn) if FromBag == 0
-< [Go back to your bag](#scene-bag) if FromBag

# Scene: chest-in
> What do you put into the chest? {stored} of 30 things are in it, and {things} of 8 in your bag.

## Bag:
- [Put in: {I.Name}. {I.Gives}{" (does nothing now)" * (I.Works == 0)}](#scene-chest-stored)

## Choice:
-< [That is all](#scene-chest)

# Scene: chest-stored
## Do:
- w = waiting
- store
- if got: say You put it into the chest and turn the key.
- if got: pause 1
- if got: say+ It is in the chest now: {I.Name}. {stored} of 30 things are there, and {things} of 8 in your bag.
- if got and w and not waiting and things == 8: say+ The new one that had no room is in your bag now.
- if not got: say- That did not work.
- pause 2
- if things > 0 and stored < 30: go #scene-chest-in
- go #scene-chest

# Scene: chest-out
> What do you take out? {stored} of 30 things are in the chest, and {things} of 8 in your bag.
## Show:
- if things >= 8: say- Your bag is full. Put something into the chest first. A weapon or an armour you can take: you wear it at once, and the old one goes into the chest.

## Chest:
- [Take out: {I.Name}. {I.Gives}](#scene-chest-fetched)

## Choice:
-< [That is all](#scene-chest)

# Scene: chest-fetched
## Do:
- fetch
- if got: say You open the chest and take it out.
- if got: pause 1
- if got and I.weapon + I.armour == 0: say+ It is in your bag now: {I.Name} ({I.Gives}). {things} of 8 things are there.
- if got and I.weapon: say+ You fight with it now: {I.Name} ({I.Gives}).
- if got and I.armour: say+ You wear it now: {I.Name} ({I.Gives}).
- if not got: say- Your bag is full. Put something into the chest first.
- pause 2
- if stored > 0: go #scene-chest-out
- go #scene-chest

# Scene: chest-paid
> The old woman bites on every coin.
## Do:
- pause 1.5
- say+ You paid the rent. Your chest is open again, and you have {Gold} gold.
- pause 2
- go #scene-chest

# Scene: chest-ahead
> The old woman bites on every coin.
## Do:
- pause 1.5
- say+ You paid one week. It is paid for {Ahead} more days now, and you have {Gold} gold.
- pause 2
- go #scene-chest

# Scene: inn-room
> You get the key of a small, clean room. The door has a good lock.
>+ Nobody can rob you tonight. Tomorrow you can fight 3 more times.

## Choice:
-< [Good](#scene-inn)

# Scene: bard
## Do:
- r = random(1, 3)
- if r == 1: Fights += 2; say+ It is a song about a hero. You want to be one too! You can fight 2 more times today.
- if r == 2: Health = MaxHealth; say+ It is a slow song about home. When it ends, nothing hurts any more. You have full health.
- if r == 3: Luck += 1; say+ It is a funny song about a lucky man. Everybody sings, you too. Luck +1.

## Choice:
-< [Clap your hands](#scene-inn)

# Scene: dice
## Do:
- stake = 25 * Level
- a = random(1, 6)
- b = random(1, 6)
- c = random(1, 6)
- d = random(1, 6)
- if Luck >= 5 and a + b < 6: a = random(3, 6)
- pair = a == b
- say You throw {a} and {b}. The house throws {c} and {d}.
- if a + b > c + d and pair: Gold += 2 * stake; say+ You have more, and two of the same. You win double: {2 * stake} gold!
- if a + b > c + d and not pair: Gold += stake; say+ You have more. You win {stake} gold.
- if a + b == c + d: say The same number. Nobody wins.
- if a + b < c + d: Gold -= stake; say- The house has more. You lose {stake} gold.

## Choice:
- [Play again for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
-< [Go back to the bar](#scene-inn)

# Scene: arm
## Do:
- stake = 30 * Level
- mine = Attack + random(0, Attack / 2)
- his = 13 * Level + 12 + random(0, 13 * Level)
- say Big Bob puts his arm on the table. It is as thick as your leg. Everybody counts: three, two, one!
- if mine > his: Gold += stake; say+ His hand hits the table. The room goes wild! You win {stake} gold.
- if mine <= his: Gold -= stake; say- He pushes your hand down, slowly, and says sorry. You lose {stake} gold.

## Choice:
-< [Go back to the bar](#scene-inn)

# Scene: flirt
## View:
- if Love == 1: photo dragon/lucia
- if Love == 2: photo dragon/daniel
## Do:
- if Met == 0 and Love == 1: say Lucia came to Greenhill in spring, with one bag and a fast horse. She never says why. Half of the town is in love with her, and she knows it.
- if Met == 0 and Love == 2: say Daniel came to Greenhill in spring, with a guitar and a fast horse. He never says why. Half of the town is in love with him, and he knows it.
- if Met == 0 and Stars > 0: say {Love: She|He} looks at you a moment too long. "Have we met?" {Love: she|he} asks. "No. I would remember." You remember everything. You say nothing.
- Met = 1
- if Mood == 1: say Tonight {Love: she|he} is moving to the music behind the bar.
- if Mood == 2: say Tonight {Love: she|he} looks tired. There are glasses everywhere, and forty people want a drink.
- if Mood == 3: say Tonight {Love: she|he} looks at the door again and again. Something is wrong.
- if Mood == 4: say Tonight {Love: she|he} is building a house of cards. It is a slow evening.
- say What do you do?

## Choice:
- ["Come and dance with me."](#scene-answer) do Say = 1; Flirted = 1
- [Take the heavy glasses and help](#scene-answer) do Say = 2; Flirted = 1
- ["Are you all right? You can tell me."](#scene-answer) do Say = 3; Flirted = 1
- ["One game of cards. The winner may ask a question."](#scene-answer) do Say = 4; Flirted = 1
- [Give {Love: her|him} a flower ({Flowers} left)](#scene-answer) if Flowers > 0 do Flowers -= 1; Say = 5; Flirted = 1
-< [Just say hello and go back](#scene-inn)

# Scene: answer
## Do:
- good = Say == Mood or Say == 5
- lucky = not good and random(1, 100) <= 5 + Charm * 3
- if lucky: say That was not the best moment. But you make a funny face, and {Love: she|he} has to laugh.
- if good and Say == 1: say The whole room makes space for you two. You step on {Love: her|his} foot only once.
- if good and Say == 2: say You carry forty glasses and drop only one. "You can stay," says {Love: Lucia|Daniel}.
- if good and Say == 3: say {Love: She|He} looks at you for a long time. "Nobody ever asks me that," {Love: she|he} says.
- if good and Say == 4: say You lose, of course. {Love: She|He} has a card in the sleeve, and shows it to you with a smile.
- if Say == 5: say "For me?" {Love: She|He} puts the flower in {Love: her|his} hair. It stays there all evening.
- if good or lucky: go #scene-hearts
- Charm += 1
- if Say == 1 and Mood == 2: say- "Dance? My feet are killing me. But if you want to wash glasses..."
- if Say == 1 and Mood == 3: say- "Not now," {Love: she|he} says, and looks at the door again.
- if Say == 1 and Mood == 4: say- "To this slow song? We would both fall asleep."
- if Say == 2 and Mood == 1: say- You take a glass. "That is mine," says {Love: Lucia|Daniel}. "And it was full."
- if Say == 2 and Mood == 3: say- "Leave the glasses," {Love: she|he} says. You are not listening, and you both know it.
- if Say == 2 and Mood == 4: say- There are two glasses. You carry both. Everybody watches you.
- if Say == 3 and Mood == 1: say- "I was. Then you asked." {Love: She|He} goes on dancing, without you.
- if Say == 3 and Mood == 2: say- "Ask me when the glasses are clean."
- if Say == 3 and Mood == 4: say- "I am bored. Is that a problem you can solve?" You think for too long.
- if Say == 4 and Mood == 1: say- "Cards? With this music?" {Love: She|He} dances away with Big Bob.
- if Say == 4 and Mood == 2: say- "Do I look as if I have time for cards?"
- if Say == 4 and Mood == 3: say- {Love: She|He} drops the cards. "Sorry. My head is not here tonight."
- say You learn from it: charm {Charm}. Tomorrow, look first at what {Love: she|he} is doing, and then decide.

## Choice:
-< [Go back to the bar](#scene-inn)

# Scene: hearts
## Do:
- Charm += 1
- Trust += 2
- cap = 1 + (Level >= 2) + (Level >= 3) + (Level >= 4) + (Level >= 5) + (Level >= 7) + (Level >= 9) + (Level >= 10)
- up = not Married and not Home and Heart < cap
- if up: Heart += 1
- gain = 5 * Level * (1 + min(Heart, 5))
- Experience += gain
- say+ {"<3 " * min(Heart, 8)} Experience +{gain}.
- if not up: go #scene-evening
- if Heart == 1: go #scene-love1
- if Heart == 2: go #scene-love2
- if Heart == 3: go #scene-love3
- if Heart == 4: go #scene-love4
- if Heart == 5: go #scene-love5
- if Heart == 6: go #scene-love6
- if Heart == 7: go #scene-love7
- go #scene-love8

# Scene: love1
> "You are the new one," {Love: she|he} says. "The one who wants to kill the dragon. They all want to kill the dragon. Most of them do not come back for a second drink."
>
> "I will come back," you say.
>
> "Good, {Name}. Then the second one is free." So {Love: she|he} already knows your name.

## Choice:
-< [Say good night](#scene-inn)

# Scene: love2
> It is late, and the tavern is almost empty.
>
> "Where I come from, the sun shines all year," {Love: Lucia|Daniel} says. "Beaches, boats, music. And the wrong friends. We took things that were not ours, my brother and I. We were very good at it." {Love: She|He} looks at you. "Now you want to leave."
>
> You stay where you are.

## Choice:
- ["I like good stories. Tell me more."](#scene-inn) do Charm += 1
- ["Is my gold still in my pocket?"](#scene-inn) do Luck += 1

# Scene: love3
## View:
- photo dragon/roof
> "Come," {Love: she|he} says, and climbs out of a window. You did not know that one can sit on this roof. The whole town is under you, and the moon is huge.
>
> "One day I will buy a boat," {Love: she|he} says. "A small one. With two seats." Then {Love: she|he} takes your hand, and nobody says anything for a while.

## Do:
- Health = MaxHealth
- say+ You feel wonderful. Full health.

## Choice:
-< [Stay a little longer](#scene-inn)

# Scene: love4
## View:
- photo dragon/rogue
> The door opens. A man in black comes in, and {Love: Lucia|Daniel} goes white.
>
> "There you are," he says. "You owe my boss {100 * Level} gold. I have been looking for you for a year." He puts a hand on {Love: her|his} arm.

## Choice:
- ["Take your hand away." Fight him](#fight-rival) -> win:#scene-love4-won; lose:#scene-love4-lost; flee:#scene-love4-lost
- [Pay the {100 * Level} gold](#scene-love4-paid) if Gold >= 100 * Level do Gold -= 100 * Level
- [Look away](#scene-love4-away) do Heart = 2

# Scene: love4-won
## Do:
- Health = max(Health, MaxHealth / 2)
> The man in black runs out, without his hat. The whole tavern stands up and claps.
>
> {Love: Lucia|Daniel} puts the hat on your head. "It looks better on you," {Love: she|he} says, and kisses you on the cheek.
>+ Charm +2.

## Do:
- Charm += 2

## Choice:
-< [Keep the hat](#scene-inn)

# Scene: love4-paid
## Do:
- Luck += 1
> He counts the gold twice, and goes. "Nobody has ever done that for me," says {Love: Lucia|Daniel}. "I will pay you back. I mean it." And {Love: she|he} kisses you on the cheek.
>+ Luck +1.

## Choice:
-< [Say good night](#scene-inn)

# Scene: love4-lost
## Do:
- Heart = 3
- Health = max(Health, MaxHealth / 4)
> You wake up under a table. "He is gone. I hit him with a pan," says {Love: Lucia|Daniel}. "But he will come back. And you were very brave." {Love: She|He} holds something cold on your eye.

## Choice:
-< ["Next time I will win."](#scene-inn)

# Scene: love4-away
> You look into your glass. When you look up again, the man is gone, and {Love: Lucia|Daniel} does not smile at you any more. It will take some time.

## Choice:
-< [Go](#scene-inn)

# Scene: love5
## View:
- photo dragon/roof
> It rains, but you both go up to the roof. {Love: Lucia|Daniel} is wet to the bones, and laughs, and stands very close to you. You want to say something clever.

## Choice:
- [Say nothing. Kiss {Love: her|him}](#scene-love5-kiss) do Friend = 0
- ["You are the best friend I ever had."](#scene-love5-friend) do Friend = 1

# Scene: love5-friend
## Do:
- Luck += 3
- Health = MaxHealth
> {Love: Lucia|Daniel} looks at you for a moment, and then {Love: she|he} smiles, a big and honest smile. "Good," {Love: she|he} says. "Lovers come and go. I have had bad luck with them, and with their horses. But I never had a friend who stays."
>
> You shake hands on it, in the rain. Then you both fall off the roof, into the hay.
>+ You are friends now, for always. Luck +3 and full health.

## Choice:
-< [Get up, one after the other](#scene-inn)

# Scene: love5-kiss
## Do:
- Luck += 3
- Health = MaxHealth
- news {Name} and {Love: Lucia|Daniel} were seen on the roof of the tavern. Kissing!
> "Do not talk," says {Love: Lucia|Daniel}, but you were not going to. It is not a short kiss. Somebody down in the street begins to clap.
>+ Luck +3 and full health. Tomorrow the whole town will know.

## Choice:
-< [Forget the rain](#scene-inn)

# Scene: love6
## View:
- photo dragon/wagon
> "One last job," {Love: she|he} says, very quietly. "Tonight the gold of the tax man goes through the forest. The gold that he takes from poor people. One wagon, four guards, and they always stop to eat. With that we could buy a boat."
>
> {Love: Her|His} eyes shine. "So? Are you in?"

## Choice:
- [Quietly. We take it while they eat](#scene-job) do Say = 1
- [With a trick. One of us talks to them, the other one takes the gold](#scene-job) do Say = 2
- [Fast. We jump on the wagon and drive away](#scene-job) do Say = 3
- [No. We are not thieves](#scene-job-no)

# Scene: job
## Do:
- ok = random(1, 100) <= 50 + (Say == 1) * Luck + (Say == 2) * Charm * 2 + (Say == 3) * Level * 2
- if Say == 1: say You crawl under the wagon. {Love: Lucia|Daniel} opens the lock with a hair pin. It takes four seconds.
- if Say == 2: say You talk with the guards about the weather for ten minutes. They like you. Behind them, box after box disappears.
- if Say == 3: say "Now!" You jump. {Love: Lucia|Daniel} takes the horses, you take the guards, and the wagon flies through the night.
- if not ok: go #scene-job-bad
- won = 150 * Level * Level
- Gold += won
- news Somebody robbed the wagon of the tax man. The guards remember only a beautiful smile.
> Two hours later you sit in the forest, with a box between you, and you cannot stop laughing.
>+ Your half is {won} gold! Take it to the bank. Really.

## Choice:
-< [Ride home together](#scene-square)

# Scene: job-bad
## Do:
- Health = max(1, Health / 2)
>- A dog barks. Then everybody shouts. You run, and an arrow hits your arm.
> Under a bridge you wait until they are gone. You have no gold, one shoe, and {Love: Lucia|Daniel} beside you, laughing without a sound.
>
> "That was the worst job of my life," {Love: she|he} says. "And the best evening."

## Choice:
-< [Walk home, slowly](#scene-square)

# Scene: job-no
## Do:
- Defense += 2
> {Love: She|He} looks at you for a long time. Then {Love: she|he} throws the hair pin into the fire. "No," {Love: she|he} says. "We are not. Not any more."
>+ It is a good feeling to be sure of somebody. Defense +2, for always.

## Choice:
-< [Watch the fire together](#scene-inn)

# Scene: love7
## Do:
- Partner = 1
- Help = 1
- more = 3 + Level
- Attack += more
- news {Name} and {Love: Lucia|Daniel} fight side by side now.
> "I hate waiting here while you are out there," says {Love: Lucia|Daniel}. {Love: She|He} puts two knives on the bar. One is for you. "I am coming with you. Do not say no. I am better with this than you are."
>+ Attack +{more}, for always.
>+ Once a day you can call {Love: Lucia|Daniel} in a fight.

## Choice:
-< ["Then come."](#scene-inn)

# Scene: friends8
> {Love: Lucia|Daniel} takes you up the stairs, to a door that you have never seen open. Behind it there is a room with a bed, a window to the south, and a chair for the cat.
>
> "This was full of old barrels," {Love: she|he} says. "I threw them out. It took me three weeks, and Big Bob a whole day. It is yours. You do not have to pay, and you do not have to say anything. Just come home sometimes."

## Choice:
- ["Then this is my home."](#scene-friends8-home)
- ["I was wrong on the roof. It is more than that."](#scene-love5-kiss) do Friend = 0; Heart = 7

# Scene: friends8-home
## Do:
- Home = 1
- Heart = 8
- Luck += 3
- MaxHealth += 10
- Health = MaxHealth
- news {Name} has a room of their own in the tavern now. {Love: Lucia|Daniel} threw out the barrels.
> "Say it again," says {Love: Lucia|Daniel}. You say it again. Then you sit at the window, all three of you, and look to the south until it is dark.
>+ You have a home! Luck +3 and health +10, for always.
>+ You always sleep in a safe bed now, for free.

## Choice:
-< [Try the bed](#scene-inn)

# Scene: love8
## Do:
- if Friend: go #scene-friends8
> You sit on the roof again. The moon is there, the town is there, and {Love: Lucia|Daniel} is counting boats that are not there.
## Do:
- Heart = 7
- if Gold < 500 * Level: say You want to ask a very big question. But a good ring costs {500 * Level} gold, and you carry only {Gold}. Bring the gold next time.
- if Gold >= 500 * Level: say In your pocket is a ring. It costs {500 * Level} gold. Your heart beats faster than in any fight.

## Choice:
- ["Will you marry me?" ({500 * Level} gold)](#scene-wedding) if Gold >= 500 * Level do Gold -= 500 * Level
- [Say nothing, and enjoy the evening](#scene-evening)

# Scene: wedding
## Do:
- Heart = 8
- Married = 1
- Luck += 3
- MaxHealth += 10
- Health = MaxHealth
- news {Name} and {Love: Lucia|Daniel} got married! The whole town danced until morning.
## View:
- photo dragon/victory
> "You need a dragon hunter to ask that?" {Love: she|he} says, laughs, and cries a little. "Yes. Of course yes."
>
> Old Ben brings the rings. Big Bob cries the loudest. The whole town dances until morning.
>+ You are married! Luck +3 and health +10, for always.
>+ You have a home now. You always sleep in a safe bed, for free.

## Choice:
-< [Dance](#scene-inn)

# Scene: bar
## View:
- title {Love: Lucia|Daniel}
## Do:
- if SatDay != Day: SatDay = Day; Words = 3; Cups = 3; Lies = 1; Ate = 0; Petal = 0
- if Saga == 11 and Road >= 1: Saga = 12
- if Saga == 13 and Road >= 2: Saga = 14
- if Saga == 14 and Road >= 3: Saga = 15
- if Saga == 17 and Road >= 4: Saga = 18
- if Saga == 20 and Road >= 5: Saga = 21
- if Saga == 21 and Road >= 6: Saga = 22
- if Saga == 32 and Done: Saga = 33
- away = (BarDay > 0) * (Day - BarDay)
- if away >= 7 and Heart >= 2 and Cold == 0: Cold = 1; Angry = away
- BarDay = Day
- if Cold: go #scene-cold
- if Trust >= 25 and Present == 0: go #scene-present1
- if Trust >= 60 and Present == 1: go #scene-present2
- fresh = ReactDay != Day
- re = 0
- if fresh and Fell == Day: re = 1
- if fresh and re == 0 and Robbed: re = 2
- if fresh and re == 0 and away >= 3: re = 3
- if fresh and re == 0 and Done and Cheered == 0: re = 4
- if fresh and re == 0 and Wins > WinsSeen: re = 5
- if fresh and re == 0 and Dog and DogSeen == 0: re = 6
- if fresh and re == 0 and Candle + Counts + Tear + Crown + Hand > 0 and WonderSeen == 0: re = 7
- if fresh and re == 0 and Gold > 400 * Level * Level: re = 8
- if fresh and re == 0 and Level >= 12 and Done == 0 and Heart >= 3: re = 9
- if re: ReactDay = Day
- if re == 1: Health = max(Health, MaxHealth / 2); Trust += 1; say {Love: Lucia|Daniel} sees you come in, and puts down what {Love: she|he} holds. "Sit. Do not talk." A bowl of hot soup stands in front of you before you sit. "I heard it from the healer. You were lying there like a wet coat." {Love: She|He} watches you eat every spoon.
- if re == 1: say+ The soup helps. You have {Health} of {MaxHealth} health.
- if re == 2: Robbed = 0; Gold += 20 * Level; say "Somebody robbed you in the camp," says {Love: Lucia|Daniel}. It is not a question. "I know that walk. I have caused it often enough." {Love: She|He} puts some coins on the bar, from the glass with the tips. "Take it. And tell me the name. I only want to talk to them."
- if re == 2: say+ {Love: Lucia|Daniel} gives you {20 * Level} gold.
- if re == 3: say "{away} days," says {Love: Lucia|Daniel}. "The Boss sat on your chair every evening and looked at the door. It was hard to watch. I mean her. Not me."
- if re == 4 and Partner: Cheered = 1; Trust += 5; say {Love: Lucia|Daniel} puts two glasses on the bar, and fills them from the bottle that nobody may touch. "The second drink," {Love: she|he} says. "The house pays. You were not bad up there." {Love: Her|His} hands still shake a little. Yours too. You drink without a word, and it is the best glass of your life.
- if re == 4 and not Partner: Cheered = 1; Trust += 5; say {Love: Lucia|Daniel} comes around the bar. {Love: She|He} never comes around the bar. {Love: She|He} takes your face in both hands and looks at it, as if to count if everything is there. "You went up," {Love: she|he} says. "And you came down." Then {Love: she|he} holds you, and the whole tavern is polite enough to look at the ceiling.
- if re == 5: WinsSeen = Wins; Gold += 15 * Level; say "They say that you won in the arena," says {Love: Lucia|Daniel}. "I had money on you. Not much. I do not want you to get proud."
- if re == 5: say+ {Love: Lucia|Daniel} gives you your half: {15 * Level} gold.
- if re == 6: DogSeen = 1; say Your dog comes in behind you. The Boss stands up on the bar, and gets as big as a pillow. The dog sits down. For one minute nobody breathes. Then the Boss lies down again, slowly. "He can stay," says {Love: Lucia|Daniel}. "She has decided it. But he may never look at her."
- if re == 7: WonderSeen = 1; say {Love: Lucia|Daniel} looks at the thing from the mountain that you carry. {Love: She|He} does not touch it. "I have stolen from kings," {Love: she|he} says quietly. "I would not steal that. It looks at me."
- if re == 8: say "You make a noise like a money box," says {Love: Lucia|Daniel}. "{Gold} gold, in a pocket, in a town with a camp full of thieves. I was one of them. Go to the bank. I keep your chair free."
- if re == 9: say "So," says {Love: Lucia|Daniel}. "A Dragon hunter. Old Ben has nothing more for you." {Love: She|He} cleans a glass that is clean. "When?" You do not know yet. "Then drink," {Love: she|he} says. "But not too much. I want you to see when its chest shines."
- r = random(1, 6) * (re == 0)
- if r == 1 and Nick == 0: say "Sit," says {Love: Lucia|Daniel}. "The chair next to you is taken. By the cat."
- if r == 1 and Nick: say "{Nick: Boots|Captain|Trouble}! Sit," says {Love: Lucia|Daniel}. "Not there. That is the chair of the cat."
- if r == 2: say {Love: Lucia|Daniel} puts a glass in front of you before you have said a word.
- if r == 3: say "You are late," says {Love: Lucia|Daniel}. You did not know that you had to be somewhere.
- if r == 4 and Health < MaxHealth / 2: say {Love: Lucia|Daniel} looks at you. "What did you do today? Fall down the mountain?"
- if r == 4 and Health >= MaxHealth / 2: say {Love: Lucia|Daniel} looks at you. "You look good today. Did somebody wash you?"
- if r == 5: say {Love: Lucia|Daniel} is telling two farmers how {Love: she|he} once fought a shark. The shark gets bigger while you listen.
- if r == 6 and Road < 4: say {Love: Lucia|Daniel} is looking at an old picture. When {Love: she|he} sees you, {Love: she|he} puts it away and smiles.
- if r == 6 and Road >= 4: say Nico is showing the cat how to open a lock. The cat is better at it than Big Bob.
>
> Friendship [{"#" * min(10, Trust / 10)}{"-" * (10 - min(10, Trust / 10))}] {1 + min(4, Trust / 20): You hardly know each other|You like each other|Good friends|Very good friends|Nothing can come between you two}.
## Do:
- Gate = 1 + (Saga >= 2) + (Saga >= 5) + (Saga >= 8) + (Saga >= 11) + (Saga >= 14) + (Saga >= 17) + (Saga >= 20) + (Saga >= 23) + (Saga >= 26) + (Saga >= 29) + (Saga >= 32)
- Open = Saga < 34 and Level >= Gate and Trust >= 2 * Saga and RoadDay != Day and (Saga != 33 or Done)
- if Saga < 33 and Level < Gate: say {Love: Lucia|Daniel} wants to show you something. "But it is nothing for a {Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}," {Love: she|he} says. "Come back when Old Ben calls you a {Gate: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}."
- if Saga < 34 and Level >= Gate and Trust < 2 * Saga: say Something is on the mind of {Love: Lucia|Daniel}. But {Love: she|he} does not know you well enough yet. Talk, play and eat together.
- if Saga < 34 and Level >= Gate and Trust >= 2 * Saga and RoadDay == Day and (Saga != 33 or Done): say {Love: Lucia|Daniel} has more for you. Tomorrow.
- if Saga == 33 and not Done: say {Love: Lucia|Daniel} is waiting for one thing only now. It lives on the mountain.
- if Open and Saga < 9: say {Love: Lucia|Daniel} leans over the bar. "{Saga + 1: Big Bob is ill. I need two arms.|Stay until I close. Please.|Come down to the cellar. Bring a candle.|The black door is open. Come and look.|We should try one bottle. To see if it is still good.|Are you afraid of high places?|Come up to the roof tonight. Bring a coat.|The Boss did not come back for breakfast.|Tonight I teach you something sharp.}"
- if Open and Saga >= 9 and Saga < 18: say {Love: Lucia|Daniel} leans over the bar. "{Saga - 8: He was here. I am going.|Tonight we follow him to his camp.|I got a strange letter today.|I cannot sleep. Sit with me.|The bridge. Tonight. Are you coming?|Do you own nice clothes?|I never told you why I came to this town.|Put your boots on. I want to show you something.|I know where Nico is.}"
- if Open and Saga >= 18 and Saga < 26: say {Love: Lucia|Daniel} leans over the bar. "{Saga - 17: Nico remembers a line from a letter.|Come to the kitchen. Quick. We are shouting.|Close the door. Somebody wants to meet you.|Tomorrow we do not work. Tomorrow we go to the sea.|I want to go back to the sea for a day. There is a place.|Old Ben wants to see us both. With swords.|We are ready for something with teeth.|Do you hear the bell?}"
- if Open and Saga >= 27: say {Love: Lucia|Daniel} leans over the bar. "{Saga - 26: The old man at the gate knows something.|Nico has read the letter four times. Come.|Come in. The whole town is here.|Come to the school. And do not laugh.|Nico wants to see you. Alone.|Tomorrow you go up. Tonight is ours.|The cave is open. Come with us.}"
- if Open and Saga == 26: say Then {Love: she|he} goes into the kitchen, and does not come out again. A paper lies on the bar, under a glass.

## Choice:
- [Go with {Love: her|him}](#scene-saga) if Open and Saga != 26
- [Read the paper](#scene-saga) if Open and Saga == 26
- [Talk ({Words} left today)](#scene-talk) if Words > 0
- ["Did you hear anything interesting?"](#scene-heard)
- [Do something together](#scene-together)
- [Give {Love: her|him} a flower ({Flowers} left)](#scene-petal) if Petal == 0 and Flowers > 0 do Flowers -= 1; Petal = 1; Trust += 2
-< [Go back to the others](#scene-inn)

# Scene: petal
## Do:
- r = random(1, 3)
- if r == 1: say "For me? What did you break?" says {Love: Lucia|Daniel}. Then {Love: she|he} smells it for a long time.
- if r == 2: say {Love: Lucia|Daniel} puts it into a beer glass, next to the money. "Now this is a fine house," {Love: she|he} says.
- if r == 3: say The cat eats half of it. {Love: Lucia|Daniel} keeps the other half behind the ear all evening.
- say+ {Love: Lucia|Daniel} likes you a little more.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: supper
## Do:
- Health = MaxHealth
- Trust += 1
- r = random(1, 6)
- if r == 1: say There is soup. There is always soup. "Do not ask what is in it," says {Love: Lucia|Daniel}. "The cook does not know either."
- if r == 2: say Fish! {Love: Lucia|Daniel} closes {Love: her|his} eyes at the first bite, and for a moment {Love: she|he} is very far away, somewhere with sun.
- if r == 3: say You both reach for the last potato. You look at each other. The cat takes it.
- if r == 4: say "Tell me about the forest," says {Love: Lucia|Daniel}. You tell the story of a boar. In your story the boar is as big as a house. {Love: Lucia|Daniel} believes nothing and laughs at everything.
- if r == 5: say Big Bob sits down with you, eats all the bread, tells you that he is on a diet, and goes.
- if r == 6: say {Love: Lucia|Daniel} eats very fast, with one arm around the plate. "Sorry," {Love: she|he} says. "When you grow up with a brother, you learn that."
- say+ That was good. You have full health.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: present1
## Do:
- Present = 1
- gain hair-pin
> "Close your eyes and open your hand," says {Love: Lucia|Daniel}. You feel something small and thin.
>
> "This pin has opened forty doors," {Love: she|he} says. "Forty one, if you count the door of the church. I was cold, and they have good carpets. Now it is yours. It brings luck to people who do stupid things. So I thought of you at once."
>+ {Love: Lucia|Daniel} gives you a lucky hair pin. It is in your bag.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< ["I will take good care of it."](#scene-bar)

# Scene: present2
## Do:
- Present = 2
- gain sea-shell
> {Love: Lucia|Daniel} puts a shell against your ear. "Do you hear it? That is my home."
>
> You hear the sea. You also hear Big Bob, who sings, but mostly the sea.
>
> "When I ran away I could take one thing with me," says {Love: Lucia|Daniel}. "I took this. My brother took a spoon. Do not ask me why." {Love: She|He} closes your hand around the shell. "You keep it. When I look at it I get sad. When I look at you with it, I do not."
>+ {Love: Lucia|Daniel} gives you the shell from the sea. It is in your bag.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< ["Thank you. I mean it."](#scene-bar)

# Scene: talk
## Do:
- Words -= 1
- if Done and Deep == 9: Deep = 10
- if Done and (Deep == 18 or Deep == 19): Deep = 20
- cap = 1 + 2 * (Level >= 2) + (Level >= 3) + 2 * (Level >= 4) + (Level >= 5) + (Level >= 6) + (Level >= 7) + (Level >= 8) + 2 * (Level >= 9) + (Level >= 10) + (Level >= 11)
- tale = TalkDay != Day and Told < 14 and Told < cap and Trust >= 5 * Told
- ready = 1
- if Deep == 8 or Deep == 9: ready = Saga >= 16
- if Deep == 10: ready = Road >= 4
- if Deep == 11: ready = Saga >= 19
- if Deep == 13: ready = Road >= 6
- if Deep == 17: ready = Told >= 13
- deep = not tale and TalkDay != Day and Deep < 22 and Deep < 2 * (Level - 1) and Trust >= 3 * Deep and ready
- Held = TalkDay != Day and not tale and not deep and Level < 12 and (Told >= cap or Told >= 14) and Deep >= 2 * (Level - 1) and Deep < 22
- if tale: TalkDay = Day; Told += 1
- if deep: TalkDay = Day
- if tale and Told == 1: go #scene-talk1
- if tale and Told == 2: go #scene-talk2
- if tale and Told == 3: go #scene-talk3
- if tale and Told == 4: go #scene-talk4
- if tale and Told == 5: go #scene-talk5
- if tale and Told == 6: go #scene-talk6
- if tale and Told == 7: go #scene-talk7
- if tale and Told == 8: go #scene-talk8
- if tale and Told == 9: go #scene-talk9
- if tale and Told == 10: go #scene-talk10
- if tale and Told == 11: go #scene-talk11
- if tale and Told == 12: go #scene-talk12
- if tale and Told == 13: go #scene-talk13
- if tale and Told == 14: go #scene-talk14
- if deep and Deep == 0: go #scene-d1
- if deep and Deep == 1: go #scene-d2
- if deep and Deep == 2: go #scene-d3
- if deep and Deep == 3: go #scene-d4
- if deep and Deep == 4: go #scene-d5
- if deep and Deep == 5: go #scene-d6
- if deep and Deep == 6: go #scene-d7
- if deep and Deep == 7: go #scene-d8
- if deep and Deep == 8: go #scene-d9
- if deep and Deep == 9: go #scene-d10
- if deep and Deep == 10: go #scene-d11
- if deep and Deep == 11: go #scene-d12
- if deep and Deep == 12: go #scene-d13
- if deep and Deep == 13: go #scene-d14
- if deep and Deep == 14: go #scene-d15
- if deep and Deep == 15: go #scene-d16
- if deep and Deep == 16: go #scene-d17
- if deep and Deep == 17: go #scene-d18
- if deep and Deep == 18: go #scene-d19
- if deep and Deep == 19: go #scene-d20
- if deep and Deep == 20: go #scene-d21
- if deep and Deep == 21: go #scene-d22
- go #scene-chat

# Scene: chat
## Do:
- r = random(1, 14)
- if r == 1: say "Today a man asked me for a beer without foam," says {Love: Lucia|Daniel}. "I gave him water. He said it was the best beer of his life."
- if r == 2: say "Do you see the man by the window?" says {Love: Lucia|Daniel}. "He has been on his first glass since Tuesday. I think he lives here now."
- if r == 3: say {Love: Lucia|Daniel} tells you a joke about a dragon and a fire brigade. {Love: She|He} laughs so much in the middle that you never hear the end.
- if r == 4: say "If I had a gold coin for everybody who wants to kill the dragon," says {Love: Lucia|Daniel}, "I would buy the mountain and ask it for rent."
- if r == 5: say You talk about nothing for half an hour. It is the best half hour of the day.
- if r == 6: say "Look at my hand," says {Love: Lucia|Daniel}. You look at {Love: her|his} hand. Then you see your belt in the other one.
- if r == 6: Charm += 1; say+ You learn something about pockets, and about people. Charm +1.
- if r == 7: say "Old Ben was in love once," says {Love: Lucia|Daniel}. "He never told her. She married the baker. That is why he hits so hard, and why he never eats cake."
- if r == 8: say {Love: Lucia|Daniel} asks you what you would do with a million gold. You think of many clever things. "Wrong," says {Love: Lucia|Daniel}. "You would lose it in the forest, like all the other gold."
- if r == 9: say The cat walks over the bar, over your hand, over your bread, and sits down on your hat. "She likes you," says {Love: Lucia|Daniel}. "She does that only to people she can beat."
- if r == 10: say "Say something nice about my singing," says {Love: Lucia|Daniel}. You think for too long. A wet cloth hits you in the face.
- if r == 11: say You tell {Love: Lucia|Daniel} about your day. {Love: She|He} listens as if it was a play, and claps at the end.
- if r == 11: Experience += 10 * Level; say+ When you tell it, you see what you did wrong. Experience +{10 * Level}.
- if r == 12: say "Quick, look busy," says {Love: Lucia|Daniel}. The boss of the house comes in. You wash glasses for ten minutes. You do not even work here.
- if r == 12: Gold += 8 * Level; say+ The boss pays you by mistake: {8 * Level} gold.
- if r == 13: say "What do dragons do all day?" asks {Love: Lucia|Daniel}. "It sleeps, it eats a sheep, it sleeps again. I know men who live like that, and nobody climbs a mountain for them."
- if r == 14: say {Love: Lucia|Daniel} teaches you to say good evening in the language of the sea people. Later you learn from Nico what it means. It means: my nose is a boat.
- if r <= 7: Trust += 1; say+ {Love: Lucia|Daniel} likes you a little more.
- if Held: say "There is more that I want to tell you," says {Love: Lucia|Daniel}. "But some stories are not for a {Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}. Become a {Level + 1: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}, and ask me again."
- Held = 0

## Choice:
- [Go on talking ({Words} left today)](#scene-talk) if Words > 0
-< [Stay at the bar](#scene-bar)

# Scene: talk1
> "What is the worst drink in this house?" you ask.
>
> "The green one," says {Love: Lucia|Daniel} at once. "Nobody knows what is in it. Big Bob drank it in spring. For two days he talked only to chairs."
>
> {Love: She|He} puts a small green glass on the bar, and looks at you with great interest.

## Choice:
- [Drink it, all of it](#scene-talk1b) do Say = 1
- ["You first."](#scene-talk1b) do Say = 2
- [Offer it to the chair next to you](#scene-talk1b) do Say = 3

# Scene: talk1b
## Do:
- pause 1.5
- if Say == 1: Trust += 3; say Your ears are hot. Your feet are far away. You tell the chair next to you that it has beautiful legs. {Love: Lucia|Daniel} laughs so loudly that the music stops.
- if Say == 2: Trust += 2; say {Love: Lucia|Daniel} drinks it and does not even close an eye. "See? Nothing," {Love: she|he} says, to somebody standing next to you. There is nobody standing next to you.
- if Say == 3: Trust += 2; say The chair says nothing. "Clever chair," says {Love: Lucia|Daniel}. "It has been here longer than you."
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk2
> "Everybody here gets a name from me," says {Love: Lucia|Daniel}. "Big Bob was called Robert once. Nobody remembers that, not even Robert. You need one too."
>
> {Love: She|He} walks around you, as people walk around a horse. "Boots, because of the noise when you come in. Captain, because you think that you are in charge. Or Trouble, because of your face."

## Choice:
- ["Boots."](#scene-talk2b) do Nick = 1
- ["Captain."](#scene-talk2b) do Nick = 2
- ["Trouble."](#scene-talk2b) do Nick = 3

# Scene: talk2b
## Do:
- Trust += 2
- pause 1.5
- if Nick == 1: say "Boots it is!" {Love: Lucia|Daniel} shouts it through the whole room. Forty people look at your feet.
- if Nick == 2: say "Yes, Captain!" says {Love: Lucia|Daniel}, and gives you a glass to wash. "A captain is always the last one on the ship. The bar closes at two."
- if Nick == 3: say "I knew it," says {Love: Lucia|Daniel}. "Trouble always knows its name." Somebody at the back lifts a glass. You have never seen this man before.
- say+ From now on you are {Nick: Boots|Captain|Trouble}.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk3
> A grey cat with one eye sits on the bar. It takes the sausage from your plate, slowly, and looks at you the whole time.
>
> "That is the Boss," says {Love: Lucia|Daniel}. "I only work here. The house belongs to her."
>
> The Boss puts out a paw and takes the second sausage.

## Choice:
- [Push the plate to her. She can have it all](#scene-talk3b) do Say = 1
- [Look into her eye until she looks away](#scene-talk3b) do Say = 2
- [Shout: "Stop, thief!"](#scene-talk3b) do Say = 3

# Scene: talk3b
## Do:
- pause 1.5
- if Say == 1: Trust += 3; say The Boss eats everything and falls asleep on your foot. You cannot leave now. {Love: Lucia|Daniel} brings you a drink, and another one. It is a long and lovely evening.
- if Say == 2: Trust += 2; say After one minute your eyes hurt. After two minutes you are crying. "Everybody loses," says {Love: Lucia|Daniel}. "Old Ben held out for four. He does not come here on Sundays any more."
- if Say == 3: Trust += 3; say The whole room stops. The cat stops. {Love: Lucia|Daniel} has both hands in the air. Very slowly, {Love: she|he} takes them down again. "Old habit," {Love: she|he} says, and goes red.
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk4
> It rains. {Love: Lucia|Daniel} stands at the window with a glass and a cloth, and has been drying the same glass for a long time.
>
> "Where I come from it rains twice a year, and people run out into the street and dance," {Love: she|he} says. "When I was small I thought that the sea was tired in the evening. I thought that this is why it lies down."

## Choice:
- ["What was the best thing there?"](#scene-talk4b) do Say = 1
- ["Why did you leave?"](#scene-talk4b) do Say = 2
- ["I have never seen the sea."](#scene-talk4b) do Say = 3

# Scene: talk4b
## Do:
- pause 1.5
- if Say == 1: Trust += 2; say "Fish, on the beach, over a fire. A boat that we had only borrowed. And my brother, who sang so badly that the fish came to complain." {Love: Lucia|Daniel} laughs. The glass is dry now.
- if Say == 2: Trust += 1; say The cloth stops. "Ask me again when I like you more," says {Love: Lucia|Daniel}. "That is not a no. That is a not yet."
- if Say == 3: Trust += 3; say {Love: Lucia|Daniel} turns around. "Never?" {Love: She|He} looks at you as if you had said that you have never seen a door. "Then I have to show it to you. Do not die before that. Promise."
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk5
> {Love: Lucia|Daniel} puts a small picture on the bar. A boy with very big ears smiles at you. He holds a spoon.
>
> "Nico. My brother," {Love: she|he} says. "He can open every door in the world, and he cannot cook an egg. We were a good team. I talked, and he worked."
>
> "Last year one job went wrong. I ran left, he ran right. I waited three days at the place where we always met." {Love: She|He} turns the picture around. "Then I came here."

## Choice:
- ["You did nothing wrong."](#scene-talk5b) do Say = 1
- ["Then we will find him."](#scene-talk5b) do Say = 2
- [Say nothing, and fill {Love: her|his} glass](#scene-talk5b) do Say = 3

# Scene: talk5b
## Do:
- pause 1.5
- if Say == 1: Trust += 1; say "I did a hundred things wrong," says {Love: Lucia|Daniel}. "We were thieves. But thank you."
- if Say == 2: Trust += 3; say "We," says {Love: Lucia|Daniel}. {Love: She|He} says the word again, very quietly, as if it was new. "We."
- if Say == 3: Trust += 3; say {Love: Lucia|Daniel} looks at the full glass, and then at you. "You are the first one who did not say something clever," {Love: she|he} says.
- say+ {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk6
> "Now you," says {Love: Lucia|Daniel}, and sits down on the bar. "I have told you things. You have told me nothing. Why the dragon? And do not say something from a song."

## Choice:
- ["For the gold."](#scene-talk6b) do Say = 1
- ["Somebody has to do it."](#scene-talk6b) do Say = 2
- ["To be honest? I wanted you to look at me."](#scene-talk6b) do Say = 3

# Scene: talk6b
## Do:
- pause 1.5
- if Say == 1: Trust += 2; say "At last! An honest person!" shouts {Love: Lucia|Daniel}. "Do you know how many have sat there and told me about honour? They all asked about the gold after the third glass."
- if Say == 2: Trust += 2; say "That is what brave people say," says {Love: Lucia|Daniel}. "Stupid people say it too. I am still waiting to see which one you are."
- if Say == 3: Trust += 3; Charm += 1; say {Love: Lucia|Daniel} opens {Love: her|his} mouth, and closes it again. It is the first time that you see this. "Next time," {Love: she|he} says at last, "just order a beer."
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk7
> "Is that your purse?" asks {Love: Lucia|Daniel}, and points at the bar. It lies there, next to the bread.
>
> You put your hand in your pocket. Your pocket is empty.
>
> "I have had it for ten minutes," says {Love: Lucia|Daniel}, very proud. "You even said thank you."

## Choice:
- ["Teach me that!"](#scene-talk7b) do Say = 1
- [Count your gold](#scene-talk7b) do Say = 2
- ["That is not my purse."](#scene-talk7b) do Say = 3

# Scene: talk7b
## Do:
- pause 1.5
- if Say == 1: Trust += 2; Luck += 2; say "Never look at the pocket," says {Love: Lucia|Daniel}. "Look at the eyes, and ask a question. People cannot think and feel at the same time." You practise on Big Bob. He says thank you.
- if Say == 1: say+ Luck +2.
- if Say == 2: Trust += 1; Gold += 15 * Level; say It is all there. It is even more than before. "I felt bad," says {Love: Lucia|Daniel}. "Do not tell anybody."
- if Say == 2: say+ You find {15 * Level} gold more in it.
- if Say == 3: Trust += 3; say {Love: Lucia|Daniel} opens it. There is a sausage in it, and a letter to the mother of Big Bob. You look at each other. "Now we both have a problem," {Love: she|he} says.
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk8
> Thunder! The windows shake, and the lights go out for a moment. When you can see again, there is nobody behind the bar.
>
> You look over it. {Love: Lucia|Daniel} sits on the floor, under the bar, with the cat in {Love: her|his} arms.
>
> "I am looking for a spoon," says {Love: Lucia|Daniel}.

## Choice:
- [Sit down under the bar too](#scene-talk8b) do Say = 1
- ["I will help you look for it."](#scene-talk8b) do Say = 2
- ["It is only thunder."](#scene-talk8b) do Say = 3

# Scene: talk8b
## Do:
- pause 1.5
- if Say == 1: Trust += 4; say You sit there, shoulder to shoulder, until the storm is over. Nobody says anything about spoons. Three people want to order a beer, and nobody finds the waiter.
- if Say == 2: Trust += 3; say You look for the spoon for an hour. You find two coins, a tooth and a very old cheese. You both know that there is no spoon.
- if Say == 3: Trust += 1; say "And the dragon is only a lizard," says a small voice. "And you are only an idiot." But {Love: she|he} comes out.
- say+ {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk9
> The musicians are ill, and somebody has to sing. {Love: Lucia|Daniel} climbs on a table.
>
> It is a song about a sailor who loves his boat so much that he marries it. In the second verse the boat leaves him. The whole tavern sings with {Love: her|him}.
>
> Then {Love: Lucia|Daniel} points at you. "And now the third verse!"

## Choice:
- [Climb on the table and sing](#scene-talk9b) do Say = 1
- [Clap as loudly as you can](#scene-talk9b) do Say = 2
- [Drop your glass and look at Big Bob](#scene-talk9b) do Say = 3

# Scene: talk9b
## Do:
- pause 1.5
- if Say == 1: Trust += 4; say You do not know the third verse. You sing about a potato. After a moment of silence the whole house is singing about the potato. People will ask you for this song for years.
- if Say == 1: news {Name} sang a song about a potato in the tavern. People cried.
- if Say == 2: Trust += 1; say "Coward," says {Love: Lucia|Daniel} with a smile, and sings the third verse alone. The boat comes back.
- if Say == 3: Trust += 2; say Big Bob gets up, goes red and sings like an angel. Nobody knew. {Love: Lucia|Daniel} has to sit down.
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk10
> {Love: Lucia|Daniel} has drawn a boat on the back of a bill. It has one sail, two chairs, and a small bed for the cat.
>
> "It needs a name," {Love: she|he} says. "Without a name no harbour lets you in. I have three, and I cannot choose. The Second Drink. The Tired Sea. Or The Potato." {Love: She|He} looks at you. "You say it, and that is what it will be called."

## Choice:
- ["The Second Drink."](#scene-talk10b) do Boat = 1
- ["The Tired Sea."](#scene-talk10b) do Boat = 2
- ["The Potato."](#scene-talk10b) do Boat = 3

# Scene: talk10b
## Do:
- Trust += 3
- pause 1.5
- if Boat == 1: say "Because the first one is for the money, and the second one is for friends," says {Love: Lucia|Daniel}, and writes it on the boat.
- if Boat == 2: say "Because it lies down in the evening," says {Love: Lucia|Daniel}. You did not forget. {Love: She|He} writes it on the boat very carefully.
- if Boat == 3: say "I was hoping that you would not say that," says {Love: Lucia|Daniel}. "I was also hoping that you would." {Love: She|He} writes it on the boat, in very large letters.
- say+ The boat has a name now: The {Boat: Second Drink|Tired Sea|Potato}.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk11
> {Love: Lucia|Daniel} does not say hello today. A glass lands in front of you, hard.
>
> "I heard how you came out of the forest," {Love: she|he} says. "People come in here and tell me how somebody died, and then I have to bring them beer! I have to ask them if they want something to eat with it!"

## Choice:
- ["You are right. I am sorry."](#scene-talk11b) do Say = 1
- ["I am a hero. That is my job."](#scene-talk11b) do Say = 2
- ["You were worried about me!"](#scene-talk11b) do Say = 3

# Scene: talk11b
## Do:
- pause 1.5
- if Say == 1: Trust += 3; Potions = max(Potions, min(5, Potions + 1)); say {Love: Lucia|Daniel} says nothing for a while. Then {Love: she|he} takes a small bottle out of {Love: her|his} pocket and pushes it over the bar. "Drink it before you need it. Not after."
- if Say == 1: say+ You have {Potions} of 5 healing potions now.
- if Say == 2: Trust += 1; say "The heroes hang on the wall at Old Ben," says {Love: Lucia|Daniel}. "Go and look at the pictures. They all have a black frame."
- if Say == 3: Trust += 2; say {Love: Lucia|Daniel} goes red up to the ears. "I was worried about your bill," {Love: she|he} says. You always pay at once. You both know that.
- say+ {Love: Lucia|Daniel} cares about you.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk12
> "You asked me once why I left," says {Love: Lucia|Daniel}. You are the last two people in the room.
>
> "Our last job was a rich man. It was easy. Nico opened the door, and in the room behind it there was no gold. There were names. A long, long list of people who had to pay him, and how much, and what would happen to their children."
>
> "We burned it," says {Love: Lucia|Daniel}. "The whole list. That is what they want from me. Not the gold. They want me to be sorry."

## Choice:
- ["Are you sorry?"](#scene-talk12b) do Say = 1
- ["You are not a thief. You are a hero."](#scene-talk12b) do Say = 2
- [Lift your glass to Nico](#scene-talk12b) do Say = 3

# Scene: talk12b
## Do:
- pause 1.5
- if Say == 1: Trust += 3; say "Every night I wake up and ask myself that," says {Love: Lucia|Daniel}. "And every night I think: it burned so beautifully."
- if Say == 2: Trust += 2; say "Do not say that so loudly," says {Love: Lucia|Daniel}. "I have a bad name to lose." But {Love: she|he} stands a little straighter for the rest of the evening.
- if Say == 3: Trust += 3; say "To Nico," says {Love: Lucia|Daniel}. "And to matches." You drink the green one. It does not get better.
- say+ {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk13
> "I have made a list," says {Love: Lucia|Daniel}. "Things that are wrong with you. I had some time."
>
> {Love: She|He} unrolls a long paper. It reaches the floor. "One: you hold your sword like a broom. Two: you talk to your food. Three: you always leave the door open."

## Choice:
- ["Is there also a list of good things?"](#scene-talk13b) do Say = 1
- ["May I add something? I snore."](#scene-talk13b) do Say = 2
- [Take out your own list about {Love: her|him}](#scene-talk13b) do Say = 3

# Scene: talk13b
## Do:
- pause 1.5
- if Say == 1: Trust += 3; say "Of course," says {Love: Lucia|Daniel}, and turns the paper around. On the back there is only one line. It says: always comes back.
- if Say == 2: Trust += 2; say "Number nine," says {Love: Lucia|Daniel}. "I heard it through the wall. Big Bob thought that the dragon was here."
- if Say == 3: Trust += 4; say You read it out: "Cheats. Steals. Sings. Hides under bars. Perfect." It is quiet for a moment. "You forgot good looking," says {Love: Lucia|Daniel}, and has something in {Love: her|his} eye.
- if Say == 1 or Say == 3: Attack += 2; say+ You feel ten feet tall. Attack +2, for always.
- if Say == 2: MaxHealth += 5; Health += 5; say+ You have not laughed like this for a long time. Health +5, for always.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: talk14
> "I want to ask you something serious," says {Love: Lucia|Daniel}. "One day you will go up that mountain. I know that I cannot stop you. I have tried it with soup, and with jokes."
>
> "So tell me what you want from me on that day."

## Choice:
- ["Keep my chair free."](#scene-talk14b) do Say = 1
- ["Come with me."](#scene-talk14b) do Say = 2
- ["Tell people that I was taller."](#scene-talk14b) do Say = 3

# Scene: talk14b
## Do:
- Trust += 4
- Luck += 2
- Defense += 2
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} takes a knife and cuts something into the wood of your chair. It says: taken. The Boss looks at it, and for the first time she sits down somewhere else.
- if Say == 2: say "I thought you would never ask," says {Love: Lucia|Daniel}. {Love: She|He} has a bag behind the bar. It is already packed. It has been packed for weeks.
- if Say == 3: say "Two metres," says {Love: Lucia|Daniel}. "Two metres twenty, with a beard of fire." {Love: She|He} laughs, and then {Love: she|he} holds your arm for a while and does not laugh.
- say+ Whatever happens up there, somebody is waiting for you. Luck +2 and defense +2, for always.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: heard
## Do:
- Tip = Tip % 9 + 1
- if Tip == 1 and Gold > 100 * Level: say "I heard that somebody walks around with {Gold} gold in the pocket," says {Love: Lucia|Daniel}. "Oh. That is you. The bank is thirty steps from here."
- if Tip == 1 and Gold <= 100 * Level: say "I heard that gold in the bank grows a little every night," says {Love: Lucia|Daniel}. "Mine never did. But mine was never mine."
- if Tip == 2 and Potions < 2: say "You have {Potions} healing potions," says {Love: Lucia|Daniel}. "I can hear that when you walk. Go to the healer before you go into the forest."
- if Tip == 2 and Potions >= 2: say "In the forest there is a small man with a big bag," says {Love: Lucia|Daniel}. "His potions are cheaper than those of the healer. And they work. I was surprised too."
- if Tip == 3: say "Somebody tears old maps into pieces and loses them in the forest," says {Love: Lucia|Daniel}. "Four pieces are one map. You have {Map}. Do not throw them away."
- if Tip == 4 and Lore < 2: say "There are people in the forest who know how the dragon fights," says {Love: Lucia|Daniel}. "A monk, a boy, somebody in a grave. Listen to them before you go up. It is cheaper than dying."
- if Tip == 4 and Lore >= 2: say "First it breathes in, then its chest shines, then comes the fire," says {Love: Lucia|Daniel}. "You told me that yourself. Guard when it shines! Say it again. Guard when it shines."
- if Tip == 5 and Level < 4: say "Do not go down into the old mine yet," says {Love: Lucia|Daniel}. "They open the gate only for level 4, and I know why."
- if Tip == 5 and Level >= 4: say "There are gems in the old mine," says {Love: Lucia|Daniel}. "And the wise man makes you stronger for them. He says that he does not need gems. He has a whole room full of them."
- if Tip == 6: say "Watch my hands when we play with the cups," says {Love: Lucia|Daniel}. "No. Watch my face. No! I said nothing. Forget it."
- if Tip == 7 and Level >= 3: say "The shops can make your weapon sharper, once for each level," says {Love: Lucia|Daniel}. "And they buy old things now. Sell what you do not use. A sword under the bed kills only feet."
- if Tip == 7 and Level < 3: say "Every morning there is a new job on the news board," says {Love: Lucia|Daniel}. "Take it. It is good money, and it is mostly not about rats."
- if Tip == 8: say "Do not sleep in the camp with gold in your pocket," says {Love: Lucia|Daniel}. "I know how easy it is. Do not ask me how I know."
- if Tip == 9: say "I heard that you are very good looking," says {Love: Lucia|Daniel}. "I heard it from the cat, and she has only one eye."
- new = Day >= Spot + 2
- if new and Spots % 4 == 0: say Then {Love: she|he} comes closer. "And there is something else. Somebody throws gold into the old well behind the healer. Nobody knows why. You should go and look."
- if new and Spots % 4 == 1: say Then {Love: she|he} comes closer. "And there is something else. A man at the mill sells real dragon eggs. Real ones, he says. You should go and look."
- if new and Spots % 4 == 2: say Then {Love: she|he} comes closer. "And there is something else. A crow lives in the dead tree by the river. She steals everything that shines. You should go and look."
- if new and Spots % 4 == 3: say Then {Love: she|he} comes closer. "And there is something else. The baker throws a whole cake out of his window every night. With great force. You should go and look."

## Choice:
- [Go and look](#scene-spot) if Day >= Spot + 2 do Spot = Day; Spots += 1
- ["Did you hear anything else?"](#scene-heard)
-< [Stay at the bar](#scene-bar)

# Scene: spot
## Do:
- where = 1 + (Spots - 1) % 4
- if where == 1: go #scene-spot1
- if where == 2: go #scene-spot2
- if where == 3: go #scene-spot3
- go #scene-spot4

# Scene: spot1
> The old well is dark and deep. You wait behind a tree. After an hour the tax man comes, looks around, and throws a small bag into it. "Forgive me," he says to the well, and goes home.
>
> You look down. Something shines there.

## Choice:
- [Climb down](#scene-spot1b) do Say = 1
- [Call into the well with a deep voice: "More!"](#scene-spot1b) do Say = 2

# Scene: spot1b
## Do:
- pause 1.5
- if Say == 1: Gold += 60 * Level; say It is wet and cold, and a frog sits on your head. But there are three bags.
- if Say == 1: say+ You find {60 * Level} gold.
- if Say == 2: more = random(20, 140) * Level; Gold += more; say The tax man was not gone yet. You hear a scream. Then you hear another bag, and feet that run very fast.
- if Say == 2: say+ With the second bag it makes {more} gold.
- Trust += 1

## Choice:
-< [Tell {Love: Lucia|Daniel} about it](#scene-bar)
- [Go to the town](#scene-square)

# Scene: spot2
> "Real dragon eggs!" shouts the man at the mill. "Only {12 * Level} gold!" The eggs are brown and have small eyes. They look very much like potatoes. One of them has begun to grow a leaf.

## Choice:
- [Buy one, because he looks hungry ({12 * Level} gold)](#scene-spot2b) if Gold >= 12 * Level do Gold -= 12 * Level; Say = 1
- ["Those are potatoes!" Tell everybody](#scene-spot2b) do Say = 2
- ["I kill dragons. Where did you find them?"](#scene-spot2b) do Say = 3

# Scene: spot2b
## Do:
- pause 1.5
- if Say == 1: Gems += 1; say In the evening {Love: Lucia|Daniel} cuts your dragon egg into pieces for the soup. The knife stops. There is something hard inside.
- if Say == 1: say+ You find a gem in the potato! You have {Gems} now.
- if Say == 2: Gold += 35 * Level; say The people laugh, then they get angry, and then they want their money back. The man gives you a part of it, so that you stop talking.
- if Say == 2: say+ You get {35 * Level} gold.
- if Say == 3: Experience += 25 * Level; say The man goes white. He tells you everything he knows about dragons. He knows a lot. He was a cook on the mountain once, and he ran very fast.
- if Say == 3: say+ Experience +{25 * Level}.
- Trust += 1

## Choice:
-< [Tell {Love: Lucia|Daniel} about it](#scene-bar)
- [Go to the town](#scene-square)

# Scene: spot3
> The crow sits on the dead tree and looks at your buttons. Her nest is full. You can see spoons, rings, and half of a trumpet.

## Choice:
- [Show her a coin, and swap it for something](#scene-spot3b) do Say = 1
- [Climb up while she looks at the coin](#scene-spot3b) do Say = 2

# Scene: spot3b
## Do:
- ok = Say == 1 or random(1, 100) <= 45 + Luck * 2
- pause 1.5
- if Say == 1: say She takes the coin, bites it, and thinks. Then she throws something at your head. It seems that this is how crows do business.
- if Say == 2 and ok: say You put your hand into the nest. She does not see you. You feel like {Love: Lucia|Daniel}. It is a good feeling, and a little bit wrong.
- if ok: find common
- if ok and got: say+ You have something new: {I.Name}. {I.Gives}.
- if ok and not got: Gold += 30 * Level; say+ It is a purse with {30 * Level} gold.
- if not ok: Health = max(1, Health - MaxHealth / 5); say- She sees you. She has friends. You run all the way back to the town with your arms over your head.
- Trust += 1

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Tell {Love: Lucia|Daniel} about it](#scene-bar)
- [Go to the town](#scene-square)

# Scene: spot4
> It is late. You stand under the window of the baker. You hear him shout: "Not good enough! Never good enough!" Then a cake flies through the night. It is a very good cake.

## Choice:
- [Catch it with your mouth](#scene-spot4b) do Say = 1
- [Catch it with your shield and take it to {Love: Lucia|Daniel}](#scene-spot4b) do Say = 2
- [Knock, and tell him that it is wonderful](#scene-spot4b) do Say = 3

# Scene: spot4b
## Do:
- pause 1.5
- if Say == 1: Health = MaxHealth; Fights += 2; say You catch most of it. It is the best cake of your life, and some of it is also in your ears.
- if Say == 1: say+ Full health, and you can fight 2 more times today.
- if Say == 2: Trust += 3; say {Love: Lucia|Daniel} eats it with both hands, and does not speak for ten minutes. That is a new record.
- if Say == 2: say+ {Love: Lucia|Daniel} likes you a lot more now.
- if Say == 3: MaxHealth += 3; Health += 3; say The baker opens the door and cries on your shoulder. "Nobody ever told me," he says. You have to try all of them. There are twelve.
- if Say == 3: say+ You are stronger now, and wider. Health +3, for always.

## Choice:
-< [Go back to the bar](#scene-bar)
- [Go to the town](#scene-square)

# Scene: cups
## Do:
- Gold -= 20 * Level
- Coin = random(1, 3)
- Sign = random(1, 6)
- eyes = Coin
- if Sign >= 5: eyes = Coin % 3 + 1
> {Love: Lucia|Daniel} puts a coin under one of three cups. Then {Love: her|his} hands move, faster and faster. You see six cups. Then you see nine. Then there are three again.
>
>|yellow    ___     ___     ___
>|yellow   /   \   /   \   /   \
>|yellow  /_____\ /_____\ /_____\
>|yellow     1       2       3
>
## Do:
- if Sign == 1: say {Love: Lucia|Daniel} bites {Love: her|his} lip, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- if Sign == 2: say {Love: Lucia|Daniel} is suddenly very quiet, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- if Sign == 3: say {Love: Lucia|Daniel} stops smiling, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- if Sign == 4: say {Love: Lucia|Daniel} drops the cloth, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- if Sign == 5: say {Love: Lucia|Daniel} sings a little song, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- if Sign == 6: say {Love: Lucia|Daniel} smiles like an angel, and looks at the cup {eyes: on the left|in the middle|on the right} for a moment.
- say Where is the coin?

## Choice:
- [The cup on the left](#scene-cupsb) do Say = 1
- [The cup in the middle](#scene-cupsb) do Say = 2
- [The cup on the right](#scene-cupsb) do Say = 3

# Scene: cupsb
## Do:
- say {Love: Lucia|Daniel} lifts the cup very slowly.
- pause 1.5
- if Say == Coin: Gold += 40 * Level; say+ The coin! You win {20 * Level} gold.
- r = random(1, 3)
- if Say == Coin and r == 1: say "Beginner!" says {Love: Lucia|Daniel}. You have never seen anybody lose with so much joy.
- if Say == Coin and r == 2: say "You looked at my face. That is cheating," says {Love: Lucia|Daniel}, who has a fourth cup in the sleeve.
- if Say == Coin and r == 3: say "Take it," says {Love: Lucia|Daniel}. "I took it from you this morning."
- if Say != Coin: say- Nothing. The coin was {Coin: on the left|in the middle|on the right}. You lose {20 * Level} gold.
- if Say != Coin and Sign == 5: say "I always sing when I lie," says {Love: Lucia|Daniel}. "Oh. Now I have said it."
- if Say != Coin and Sign == 6: say "Never trust an angel," says {Love: Lucia|Daniel}.
- if Say != Coin and Sign < 5: say "I even looked at it!" says {Love: Lucia|Daniel}. "People never believe an honest face."

## Choice:
- [Play again for {20 * Level} gold ({Cups} left today)](#scene-cups) if Cups > 0 and Gold >= 20 * Level do Cups -= 1
-< [Stay at the bar](#scene-bar)

# Scene: lies
## Do:
- Set = Set % 14 + 1
> "Two true things and one lie," says {Love: Lucia|Daniel}. "Find the lie, and I pay. If you do not, you wash the glasses."
## Do:
- if Set == 1: say First: "I stole a horse once, and gave it back, because it looked at me so sadly."
- if Set == 1: say Second: "I can swim under a boat and come up on the other side."
- if Set == 1: say Third: "I have never broken a glass in this house."
- if Set == 2: say First: "The chairs in this house were a present from a queen."
- if Set == 2: say Second: "I have beaten Big Bob at arm wrestling."
- if Set == 2: say Third: "I once slept for a week in the bed of a mayor, and he never knew."
- if Set == 3: say First: "I can say good evening in nine languages."
- if Set == 3: say Second: "My brother is a wonderful cook."
- if Set == 3: say Third: "The cat has bitten the tax man. Twice."
- if Set == 4: say First: "I count my steps when I am afraid."
- if Set == 4: say Second: "I have read every book in this town."
- if Set == 4: say Third: "I like thunder."
- if Set == 5: say First: "Old Ben can dance."
- if Set == 5: say Second: "I know what is in the green drink."
- if Set == 5: say Third: "Big Bob cries at every wedding, also when he does not know the people."
- if Set == 6: say First: "I was born here in Greenhill."
- if Set == 6: say Second: "I was once paid to steal my own hat."
- if Set == 6: say Third: "The healer is afraid of blood."
- if Set == 7: say First: "I keep every flower that somebody gives me."
- if Set == 7: say Second: "I once sold the same boat to three people."
- if Set == 7: say Third: "I did not notice when you first came in."
- if Set == 8: say First: "I have ridden on a pig, in front of a bishop."
- if Set == 8: say Second: "I know the first name of the tax man."
- if Set == 8: say Third: "I am afraid of nothing that has fewer than four legs."
- if Set == 9: say First: "I can open the lock of the church before you have said amen."
- if Set == 9: say Second: "I once ate eleven eggs for a bet."
- if Set == 9: say Third: "I learned to read from the signs over shop doors."
- if Set == 10: say First: "The Boss has more money than I have."
- if Set == 10: say Second: "I have never been in prison."
- if Set == 10: say Third: "I can whistle with four fingers."
- if Set == 11: say First: "I was married once, for one afternoon."
- if Set == 11: say Second: "I can tell the hour by the smell of the bakery."
- if Set == 11: say Third: "My horse is called Horse."
- if Set == 12: say First: "The healer got the idea for his red bottles from me."
- if Set == 12: say Second: "I sleep with a knife under the pillow."
- if Set == 12: say Third: "I have read the letter that Big Bob wrote to his mother."
- if Set == 13: say First: "Old Ben once asked me to dance."
- if Set == 13: say Second: "I cry at weddings of people that I do not know."
- if Set == 13: say Third: "I can walk on my hands."
- if Set == 14: say First: "I know how many steps it is from this bar to your chair."
- if Set == 14: say Second: "I have a second name, and nobody here knows it."
- if Set == 14: say Third: "I never think about you when you are in the forest."

## Choice:
- [The first one is the lie](#scene-liesb) do Say = 1
- [The second one is the lie](#scene-liesb) do Say = 2
- [The third one is the lie](#scene-liesb) do Say = 3

# Scene: liesb
## Do:
- lie = 3 * (Set == 1) + (Set == 2) + 2 * (Set == 3) + 3 * (Set == 4) + 2 * (Set == 5) + (Set == 6) + 3 * (Set == 7) + 3 * (Set == 8) + 2 * (Set == 9) + 2 * (Set == 10) + (Set == 11) + (Set == 12) + (Set == 13) + 3 * (Set == 14)
- pause 1.5
- if Set == 1: say It was the third one. "I break one every day," says {Love: Lucia|Daniel}. "I hide them in the garden. In a hundred years somebody will find them and write a book."
- if Set == 2: say It was the first one. "They are from the prison," says {Love: Lucia|Daniel}. "That is why they are so hard. And Big Bob was asleep when I beat him. It still counts."
- if Set == 3: say It was the second one. "Nico once burned water," says {Love: Lucia|Daniel}. "I was there. It had a smell."
- if Set == 4: say It was the third one. "I hate thunder. You knew that," says {Love: Lucia|Daniel}. "And there are only four books in this town. One of them is about cows."
- if Set == 5: say It was the second one. "Nobody knows," says {Love: Lucia|Daniel}. "I have asked the green drink itself. That was after the third glass."
- if Set == 6: say It was the first one. "The healer always closes his eyes," says {Love: Lucia|Daniel}. "Think about that the next time."
- if Set == 7: say It was the third one. "You fell over the cat, said sorry to her, and then to the door," says {Love: Lucia|Daniel}. "I noticed."
- if Set == 8: say It was the third one. "Chickens," says {Love: Lucia|Daniel}. "Two legs. They look at you from the side. And the tax man is called Hubert. He cried when I said it."
- if Set == 9: say It was the second one. "Nico ate them," says {Love: Lucia|Daniel}. "I only held the money. He was green for two days, and we were rich for one."
- if Set == 10: say It was the second one. "Twice," says {Love: Lucia|Daniel}. "Both times the door was open before breakfast. They were very polite about it. And the Boss has a box under the stairs. Do not look for it."
- if Set == 11: say It was the first one. "It was a whole day," says {Love: Lucia|Daniel}. "He was a very nice man. We needed his house until the evening."
- if Set == 12: say It was the first one. "I do not give ideas away. I sell them," says {Love: Lucia|Daniel}. "And the letter of Big Bob is beautiful. I will never tell you what is in it."
- if Set == 13: say It was the first one. "I asked him," says {Love: Lucia|Daniel}. "He said that his knees are older than my mother. Then he danced, a little. Do not tell him that I told you."
- if Set == 14: say It was the third one. "Nine steps," says {Love: Lucia|Daniel}. "And the name is Esperanza. I told you a secret to make you forget the third one. Did it work?"
- if Say == lie: Gold += 30 * Level; Trust += 2; say+ You found the lie! You win {30 * Level} gold, and {Love: Lucia|Daniel} likes you more.
- if Say != lie: Trust += 1; say- You believed it. You wash the glasses, and {Love: Lucia|Daniel} tells you more lies while you do it.

## Choice:
-< [Stay at the bar](#scene-bar)

# Scene: road
## Do:
- if Road == 0: go #scene-road1
- if Road == 1: go #scene-road2
- if Road == 2: go #scene-road3
- if Road == 3: go #scene-road4
- if Road == 4: go #scene-road5
- go #scene-road6

# Scene: road1
> {Love: Lucia|Daniel} puts a dirty piece of paper in front of you. There is no name on it. "Read it," {Love: she|he} says. "I think that somebody is crazy."
>
>|yellow    Eggs are still terrible.
>|yellow    Bring rope. I do get excited.
>
> "Who writes a thing like that?" asks {Love: Lucia|Daniel}. "And who gets excited about rope?"
## View:
- title Eggs are still terrible. Bring rope. I do get excited.

## Choice:
- ["It is about the kitchen here."](#scene-road1b) do Say = 1
- ["Read only the first letter of every word."](#scene-road1b) do Say = 2
- ["Somebody wants to climb down into the well."](#scene-road1b) do Say = 3

# Scene: road1b
## Do:
- pause 1.5
- if Say == 1: say "Our eggs are fine," says {Love: Lucia|Daniel}. "It is the soup that is terrible." You read it again. Something about the first letters is strange.
- if Say == 3: say "Then he would write about a well," says {Love: Lucia|Daniel}. You read it again. Something about the first letters is strange.
- if Say != 2: go #scene-road1
- RoadDay = Day
- Road = 1
- Trust += 3
- Experience += 30 * Level
- say {Love: Lucia|Daniel} reads with one finger. "E. A. S. T." It gets very quiet. "East bridge." {Love: She|He} holds the paper with both hands. "Eggs. Nobody else writes about eggs. He is alive! Nico is alive!"
- say+ You found the secret of the letter. Experience +{30 * Level}.
> Then {Love: Lucia|Daniel} kisses the paper, the cat, and Big Bob, who does not know what is happening. "Tomorrow," {Love: she|he} says to you. "The bridge. You and me."

## Choice:
-< ["You and me."](#scene-bar)

# Scene: road2
> Midnight. The old east bridge stands in the fog, and {Love: Lucia|Daniel} counts the steps very quietly. "I am not afraid," {Love: she|he} says. "I just like numbers."
>
> There is nobody on the bridge. But under it, on a stone in the water, stands a small box. And on the box sits something large, with teeth.

## Choice:
- [Go down and fight for the box](#fight-wood) -> win:#scene-road2-won; lose:#scene-road2-lost; flee:#scene-road2-lost
- [Throw it your bread, very far](#scene-road2-bread)

# Scene: road2-bread
## Do:
- ok = random(1, 100) <= 40 + Luck * 2
- pause 1.5
- if ok: say The thing looks at the bread. It looks at you. It takes a moment to choose, and you are not proud of how long that moment is. Then it jumps after the bread.
- if ok: go #scene-road2-won
- say- It catches the bread without looking, and eats it. Now it is hungry.

## Choice:
- [Now you have to fight](#fight-wood) -> win:#scene-road2-won; lose:#scene-road2-lost; flee:#scene-road2-lost

# Scene: road2-lost
## Do:
- Health = max(Health, MaxHealth / 4)
- RoadDay = Day
> {Love: Lucia|Daniel} pulls you out of the water by one foot. "The box is still there," {Love: she|he} says. "And so are you. Both are good news. We try it again tomorrow."

## Choice:
-< [Go home, very wet](#scene-bar)

# Scene: road2-won
## Do:
- RoadDay = Day
- Road = 2
- Trust += 3
- Gold += 50 * Level
> {Love: Lucia|Daniel} opens the box with two fingers. In it there are some coins, half of a map, and a spoon.
>
> "He always takes the spoon," says {Love: Lucia|Daniel}, and laughs, and cries, and cannot do both at the same time. On the back of the map there is a line: The other half is in the house of the tax man. Sorry. I had to run.
>+ Your part of the coins: {50 * Level} gold.

## Choice:
-< [Go home together](#scene-bar)

# Scene: road3
> The tax man gives a big party tonight. The other half of the map hangs in his bedroom, in a golden frame. He thinks that it is art.
>
> "We need a reason to be there," says {Love: Lucia|Daniel}, and opens a trunk full of old clothes. "What are you today?"

## Choice:
- [A cook](#scene-road3b) do Say = 1
- [A musician](#scene-road3b) do Say = 2
- [The tax man himself](#scene-road3b) do Say = 3

# Scene: road3b
## Do:
- ok = random(1, 100) <= 45 + (Say == 1) * Level * 2 + (Say == 2) * Charm * 2 + (Say == 3) * Luck * 2 + Miss * 20
- if Say == 1: say They give you a white hat and three hundred onions. You cry for two hours. {Love: Lucia|Daniel} goes upstairs with a plate, and nobody asks a person with a plate.
- if Say == 2: say They give you a trumpet. You have never held a trumpet. You blow into it with all your heart.
- if Say == 3: say You put a pillow under your shirt and look at everybody as if they owed you money. It works at once. Two people pay you.
- pause 2
- if not ok: go #scene-road3-bad
- if Say == 2: say The people think that it is modern music. They dance! Nobody looks at the stairs.
- if Say == 3: say Then the real tax man comes around the corner. You look at each other for a long time. "I should drink less," he says, and goes to bed in the kitchen.
- RoadDay = Day
- Road = 3
- Miss = 0
- Trust += 3
- Charm += 2
- Gold += 80 * Level
- news There was a party at the house of the tax man. He now has a golden frame with nothing in it.
> {Love: Lucia|Daniel} comes down the stairs with half a map in one shoe and a big silver plate under {Love: her|his} coat. "What?" {Love: she|he} says. "It was lonely."
>+ You have the whole map. Your part of the plate: {80 * Level} gold. Charm +2.

## Choice:
-< [Walk out through the front door](#scene-bar)

# Scene: road3-bad
## Do:
- RoadDay = Day
- Miss += 1
- if Say == 1: say- "This soup," says the tax man, "is the best soup I ever had. Never leave my kitchen!" They lock the door, to be sure. You have to climb out through the window.
- if Say == 2: say- The dogs begin to sing. Then the glasses break, one after the other. They ask you to leave. The dogs come too.
- if Say == 3: say- "Father!" says a small girl, and holds your leg. "You are thin today!" Everybody turns around.
> "Next time we need better clothes," says {Love: Lucia|Daniel} behind a bush. "But I know now where the bedroom is. It will be easier."

## Choice:
-< [Run](#scene-bar)

# Scene: road4
## View:
- photo dragon/rogue
> The map leads you to an old tower in the hills. There is light in the highest window, and somebody up there is singing. It sounds like a goat with a cold.
>
> "That is him," says {Love: Lucia|Daniel}, and has tears in {Love: her|his} eyes. "Oh, he is so bad."
>
> The man in black stands in front of the door.

## Choice:
- [Fight him, and make it loud](#fight-rival) -> win:#scene-road4-in; lose:#scene-road4-lost; flee:#scene-road4-lost
- [Climb up at the back, while {Love: Lucia|Daniel} talks to him](#scene-road4-climb)

# Scene: road4-climb
## Do:
- ok = random(1, 100) <= 45 + Luck * 2 + Miss * 20
- say "Excuse me," you hear {Love: Lucia|Daniel} say. "Is this the way to the sea?" You climb. The wall is wet, and older than your grandmother.
- pause 2
- if ok: go #scene-road4-in
- Miss += 1
- RoadDay = Day
- Health = max(1, Health / 2)
- say- A stone comes loose, and then you come loose too. You land in a bush, and the bush has opinions about that. {Love: Lucia|Daniel} pulls you away before he sees you.

## Choice:
-< ["Tomorrow. I will wear gloves."](#scene-bar)

# Scene: road4-lost
## Do:
- RoadDay = Day
- Health = max(Health, MaxHealth / 4)
> You wake up on a horse, the wrong way around. "He is strong," says {Love: Lucia|Daniel}. "But he is slow in the evening, and his left knee hurts. I looked. Tomorrow we come back."

## Choice:
-< [Hold on to the horse](#scene-bar)

# Scene: road4-in
## Do:
- Health = max(Health, MaxHealth / 4)
- RoadDay = Day
- Road = 4
- Miss = 0
- Trust += 4
- more = 80 * Level
- Experience += more
> You reach the highest room. A thin man with very big ears sits on the bed. The door behind him is open. All the doors are open.
>
> "Nico!" shouts {Love: Lucia|Daniel}. "You could just walk out!"
>
> "I know," says Nico. "But every morning they brought me eggs."
>
> For a moment nobody speaks. Then {Love: Lucia|Daniel} hits him with a pillow, eleven times, and after that {Love: she|he} does not let go of him any more.
>+ You brought Nico back! Experience +{more}.

## Choice:
-< [Ride home, three people on one horse](#scene-bar)

# Scene: road5
> The door is closed, and the curtains too. Nico stands in the kitchen of the tavern, with a pan and a very serious face.
>
> "I want to thank you," he says. "I made you an egg."
>
> The egg is black. It is also blue. {Love: Lucia|Daniel} stands behind him and shakes {Love: her|his} head, very fast.

## Choice:
- [Eat it](#scene-road5b) do Say = 1
- [Give it to the Boss under the table](#scene-road5b) do Say = 2
- ["It is too beautiful to eat."](#scene-road5b) do Say = 3

# Scene: road5b
## Do:
- pause 1.5
- if Say == 1: MaxHealth += 5; Health = MaxHealth; say You eat it. All of it. Your soul leaves your body, looks around, and comes back. After this egg nothing can hurt you any more. Health +5, for always.
- if Say == 2: Luck += 2; say The Boss smells it, and leaves the house. She comes back after two days. She looks at you differently now, like one soldier looks at another. Luck +2.
- if Say == 3: Charm += 3; say Nico has to sit down. "Nobody ever said that about my eggs." He puts it in a frame. It still hangs over the bar. Charm +3.
- RoadDay = Day
- Road = 5
- Trust += 4
- gain nico-key
> Then he gives you a small key. "It opens nothing," says Nico. "That is the point. When people see a key they show you what is locked."
>+ You have the key of Nico. It is in your bag.
> "And the man in black?" you ask. {Love: Lucia|Daniel} smiles. "I wrote him a letter. I told him that we burned the list, but that I can remember every word of it. He moved away yesterday. Very far away."

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Drink to that](#scene-bar)

# Scene: road6
## View:
- photo dragon/sea
> For two days you ride south. Then {Love: Lucia|Daniel} stops the horse and puts a hand over your eyes. "Ten more steps," {Love: she|he} says. "I count."
>
> You smell salt. You hear something very big that breathes, in and out, in and out. Then {Love: Lucia|Daniel} takes the hand away.
>
> It has no end. Nobody told you that. You stand there with an open mouth, and {Love: Lucia|Daniel} does not look at the sea at all. {Love: She|He} looks at you.

## Choice:
- ["It is lying down."](#scene-road6b) do Say = 1
- [Run into the water with your boots on](#scene-road6b) do Say = 2
- [Say nothing for a very long time](#scene-road6b) do Say = 3

# Scene: road6b
## Do:
- if Boat == 0: Boat = 1
- pause 1.5
- if Say == 1: say "Because it is tired," says {Love: Lucia|Daniel}. You both know the words. You do not need more of them.
- if Say == 2: say The sea takes one boot, and does not give it back. {Love: Lucia|Daniel} laughs so much that {Love: she|he} falls in too. The Boss watches from the horse, and is ashamed of you both.
- if Say == 3: say The sun goes down. It gets cold. Nobody wants to be the first one to move.
- pause 2
> A small boat lies on the sand, old and blue, with one sail and two chairs. On the side somebody has painted a name, in new white letters: The {Boat: Second Drink|Tired Sea|Potato}.
>
> "I bought it," says {Love: Lucia|Daniel}. "With money! I even have a paper!" {Love: She|He} shows you the paper to everybody on the beach. "It stays here for us. For when the dragon is dead. For when we are old. For next summer. But first we go home, {Nick: Boots|Captain|Trouble}. Somebody has to keep an eye on you."
## Do:
- Road = 6
- RoadDay = Day
- Trust += 5
- MaxHealth += 15
- Health = MaxHealth
- Luck += 3
- news {Name} and {Love: Lucia|Daniel} went to the sea. They came back with one boot and a boat.
- say+ You have seen the sea. Health +15 and luck +3, for always.

## Choice:
-< [Go home](#scene-bar)

# Scene: saga
## Do:
- if Saga == 0: go #scene-s1
- if Saga == 1: go #scene-s2
- if Saga == 2: go #scene-s3
- if Saga == 3: go #scene-s4
- if Saga == 4: go #scene-s5
- if Saga == 5: go #scene-s6
- if Saga == 6: go #scene-s7
- if Saga == 7: go #scene-s8
- if Saga == 8: go #scene-s9
- if Saga == 9: go #scene-s10
- if Saga == 10: go #scene-s11
- if Saga == 12: go #scene-s13
- if Saga == 15: go #scene-s16
- if Saga == 16: go #scene-s17
- if Saga == 18: go #scene-s19
- if Saga == 19: go #scene-s20
- if Saga == 22: go #scene-s23
- if Saga == 23: go #scene-s24
- if Saga == 24: go #scene-s25
- if Saga == 25: go #scene-s26
- if Saga == 26: go #scene-s27
- if Saga == 27: go #scene-s28
- if Saga == 28: go #scene-s29
- if Saga == 29: go #scene-s30
- if Saga == 30: go #scene-s31
- if Saga == 31: go #scene-s32
- if Saga == 32: go #scene-s33
- if Saga == 33: go #scene-s34
- go #scene-road

# Scene: cold
## View:
- title {Love: Lucia|Daniel}
> {Love: Lucia|Daniel} sees you come in. {Love: She|He} does not wave. {Love: She|He} takes a glass that is already clean, and cleans it.
>
> "{Angry} days," {Love: she|he} says to the glass. "I counted the people who came through that door. Do you know how many? I do. None of them was you."

## Choice:
- ["You are right. I should have sent a word."](#scene-cold-b) do Say = 1
- [Put a flower on the bar and say nothing ({Flowers} left)](#scene-cold-b) if Flowers > 0 do Flowers -= 1; Say = 2
- ["I was busy. There is a dragon, you know."](#scene-cold-b) do Say = 3
- [Take a cloth and clean glasses beside {Love: her|him}, as long as it takes](#scene-cold-b) do Say = 4

# Scene: cold-b
## Do:
- pause 1.5
- if Say == 1: Cold = 0; Trust += 2; say "A word," says {Love: Lucia|Daniel}. "One word. A boy with a paper. A bird! People have sent me birds." {Love: She|He} breathes out. "Sit down. You look thin. You are not allowed to look thin when I am angry with you."
- if Say == 2: Cold = 0; Trust += 3; say {Love: Lucia|Daniel} looks at the flower for a long time. "That is not fair," {Love: she|he} says. "I had a whole speech. It had three parts." {Love: She|He} puts the flower in a glass. "The second part was very good."
- if Say == 4: Cold = 0; Trust += 4; say You clean forty glasses, side by side, and nobody speaks. At glass number forty one {Love: her|his} shoulder is against yours. "The Boss was worried," says {Love: Lucia|Daniel}. "Not me. The Boss."
- if Say == 3: Trust = max(0, Trust - 2); say- "The dragon has been there for a hundred years," says {Love: Lucia|Daniel}. "It has time. I do not." {Love: She|He} goes to the other end of the bar, and stays there. Try again tomorrow, with other words.
- if Cold == 0: say+ You have made up. {Love: Lucia|Daniel} is glad that you are back.

## Choice:
- [Sit down at the bar](#scene-bar) if Cold == 0
-< [Go back to the others](#scene-inn)

# Scene: s1
> "You!" says {Love: Lucia|Daniel}. "You have two arms. I need both of them."
>
> Big Bob lies on a bench with a wet cloth on his face. He drank the green one again. The beer is finished, forty people are thirsty, and the full barrel stands down in the cellar.
>
> You go down the stairs with a candle. The barrel is as tall as your chest. Something sits on it and looks at you with red eyes.

## Choice:
- [Fight for the barrel](#fight-wood) -> win:#scene-s1-won; lose:#scene-s1-lost; flee:#scene-s1-lost
- [Go back up and say that the cellar is full](#scene-s1-lost)

# Scene: s1-lost
## Do:
- Health = max(Health, MaxHealth / 4)
- RoadDay = Day
> You come up the stairs faster than you went down. Forty people look at you. "No beer?" says somebody. It gets very quiet.
>
> {Love: Lucia|Daniel} gives everybody a glass of water and a smile, and nobody dares to say a word. "Tomorrow," {Love: she|he} says to you. "And tomorrow you take a bigger candle."

## Choice:
-< [Drink your water](#scene-bar)

# Scene: s1-won
> The cellar is yours. Now there is only the barrel, the stairs, and you.

## Choice:
- [Carry it on your back](#scene-s1b) do Say = 1
- [Roll it up the stairs, one step after the other](#scene-s1b) do Say = 2
- [Call {Love: Lucia|Daniel}. Two people, one barrel](#scene-s1b) do Say = 3

# Scene: s1b
## Do:
- Saga = 1
- RoadDay = Day
- Trust += 3
- Potions = min(5, Potions + 1)
- pause 1.5
- if Say == 1: say You carry it. Your legs say no at every step, and you do not listen. At the top the whole tavern claps, and you cannot stand up straight until the next morning.
- if Say == 2: say It takes a long time. On step nine it rolls back down, with you behind it. On the second try you are both wiser, you and the barrel.
- if Say == 3: say {Love: She|He} takes one side and you take the other. On the stairs your faces are very close. "Do not drop it on my foot," says {Love: Lucia|Daniel}. "I need it for dancing." You do not drop it.
> {Love: Lucia|Daniel} opens the barrel with one hit, and the first glass is for you. Then {Love: she|he} puts a small bottle next to it. "And this is from me. Not from the house. Drink it when something bites you."
>+ {Love: Lucia|Daniel} gives you a healing potion. You have {Potions} of 5.

## Choice:
-< [Drink to Big Bob](#scene-bar)

# Scene: s2
> "Stay until I close," says {Love: Lucia|Daniel}. "Please." It is the first time that you hear this word from {Love: her|him}.
>
> At midnight only one guest is left: a grey man with a burned coat, who drinks without tasting it. "He went up the mountain in spring," says {Love: Lucia|Daniel} quietly. "With five others. He came down alone. He comes here every night, and I have never asked him."
>
> {Love: She|He} takes a bottle and two glasses, and sits down at his table. You stand behind {Love: her|him}.

## Choice:
- [Sit down too, and listen](#scene-s2b) do Say = 1
- [Ask him yourself: "What is it like up there?"](#scene-s2b) do Say = 2
- [Stay where you are, with a hand on your weapon](#scene-s2b) do Say = 3

# Scene: s2b
## Do:
- pause 1.5
- if Say == 1: say The man talks for an hour. About the heat that comes out of the ground. About the smell. About a sound like a very big cat that is asleep. You both listen and say nothing.
- if Say == 2: say "Like standing in an oven that hates you," says the man. Then he talks for an hour, and looks only at his glass.
- if Say == 3: say The man looks at your hand, and laughs without joy. "Keep that," he says. "It is good against rats." Then he talks for an hour.
> When he has finished, {Love: Lucia|Daniel} asks only one thing. "In the cave. On the walls. Did you see a sign? A small fish, cut into the stone?"
>
> The man thinks for a long time. "I did not look at the walls," he says. He puts a coin on the table and goes out into the dark.
>
> {Love: Lucia|Daniel} locks the door behind him. {Love: She|He} does not explain the fish. "Promise me one thing," {Love: she|he} says. "Whatever you do out there: you come back here for the second drink. Every time."

## Choice:
- ["I promise."](#scene-s2c) do Say = 1
- ["I promise nothing. But I am thirsty very often."](#scene-s2c) do Say = 2
- ["Only if you tell me about the fish one day."](#scene-s2c) do Say = 3

# Scene: s2c
## Do:
- Saga = 2
- RoadDay = Day
- Trust += 3
- MaxHealth += 3
- Health += 3
- pause 1.5
- if Say == 1: say "People promise me things all the time," says {Love: Lucia|Daniel}. "Mostly money." {Love: She|He} looks at you. "This one I will remember."
- if Say == 2: say {Love: Lucia|Daniel} tries not to laugh, and loses. "Good," {Love: she|he} says. "A thirsty hero. At last one that I can use."
- if Say == 3: say "One day," says {Love: Lucia|Daniel}. "When you are more than a Beginner. I do not tell my secrets to people who may be dead on Friday."
>+ Somebody is waiting for you now. That makes a person harder to kill. Health +3, for always.
> "Now go home," says {Love: Lucia|Daniel}. "And become a Walker soon. There is a door in my cellar that I want to show you. But not to a Beginner."

## Choice:
-< [Say good night](#scene-bar)

# Scene: s3
> {Love: Lucia|Daniel} takes you down to the cellar, past the barrels, to the darkest corner. There is a door. It is black with age, and it has a lock as big as a hand.
>
> "Nobody in this house has the key," {Love: she|he} says. "The boss says that it was lost before his father was born. I have looked at this lock every day since spring." {Love: She|He} takes a pin out of {Love: her|his} hair. "Today I open it. No. Today you open it. I show you how."
>
> Inside the lock there are three small pins. You have to push them in the right order. {Love: Lucia|Daniel} puts {Love: her|his} ear against the door. "Push one. I listen."
## Do:
- Coin = random(1, 3)
- Sign = 0

## Choice:
- [Push the pin on the left](#scene-s3b) do Say = 1
- [Push the pin in the middle](#scene-s3b) do Say = 2
- [Push the pin on the right](#scene-s3b) do Say = 3

# Scene: s3b
## Do:
- Sign += 1
- pause 1
- if Say == Coin: go #scene-s3c
- if Say < Coin: say- Nothing. "Too far to the left," says {Love: Lucia|Daniel}. "The one that sings is more to the right. A lock is like a guest: it tells you what it wants, if you are quiet."
- if Say > Coin: say- Nothing. "Too far to the right," says {Love: Lucia|Daniel}. "The one that sings is more to the left. A lock is like a guest: it tells you what it wants, if you are quiet."

## Choice:
- [Push the pin on the left](#scene-s3b) if Say != 1 do Say = 1
- [Push the pin in the middle](#scene-s3b) if Say != 2 do Say = 2
- [Push the pin on the right](#scene-s3b) if Say != 3 do Say = 3

# Scene: s3c
## Do:
- Saga = 3
- RoadDay = Day
- Trust += 3
- Luck += 1
- if Sign == 1: Luck += 1
> Click. Then a second click, deep in the door, and a third one. The lock falls open in your hand.
## Do:
- if Sign == 1: say "The first time!" says {Love: Lucia|Daniel}. "That took me a year, when I was nine." {Love: She|He} looks at you in a new way. "I do not know if I like that."
- if Sign > 1: say "The {Sign: first|second|third} time," says {Love: Lucia|Daniel}. "Not bad. My brother needed a week for his first lock. He was six, but still."
- say+ You have learned how a lock thinks. Luck +{1 + (Sign == 1)}, for always.
> The door moves. Behind it, it is dark, and it smells of dust and old wine. {Love: Lucia|Daniel} takes the candle out of your hand.
>
> "Tomorrow," {Love: she|he} says. "The candle is almost finished, and I do not go into a dark room with somebody I have known for such a short time." {Love: She|He} smiles. "Tomorrow I will have known you one day longer."

## Choice:
-< [Go back up](#scene-bar)

# Scene: s4
> Behind the black door there is a long, low room. There are bottles, grey with dust. But {Love: Lucia|Daniel} does not look at the bottles.
>
> The whole back wall is full of names, written with coal, one under the other. Hundreds of them. Almost all have a line through them.
>
> "I have heard of this wall," says {Love: Lucia|Daniel} very quietly. "Everybody who went up the mountain drank here first, and wrote a name. The barman made a line when they did not come back." {Love: She|He} goes along the wall with the candle and reads every name. {Love: She|He} is looking for one of them. You can see it.

## Choice:
- [Hold the candle for {Love: her|him}, and ask nothing](#scene-s4b) do Say = 1
- ["Whose name are you looking for?"](#scene-s4b) do Say = 2
- [Count the names without a line](#scene-s4b) do Say = 3

# Scene: s4b
## Do:
- pause 1.5
- if Say == 1: Trust += 2; say You hold the light. It takes a long time. Once {Love: her|his} finger stops at a name, and goes on. At the end of the wall {Love: she|he} stands still. "Not here," {Love: she|he} says. "Thank you for not asking."
- if Say == 2: say "Somebody who had bad handwriting," says {Love: Lucia|Daniel}, and tries to smile. "Not now. Ask me when you are stronger." {Love: She|He} reads to the end of the wall. "Not here."
- if Say == 3: say You count. There are four hundred and twelve names. Seven have no line. "Seven," you say. {Love: Lucia|Daniel} looks at you. "Seven came back and never killed it. So nobody has ever done it." {Love: She|He} reads to the end of the wall. "Not here."
> Then {Love: she|he} finds a piece of coal on the floor and holds it out to you. "It is a custom. You do not have to."

## Choice:
- [Write your name on the wall](#scene-s4c) do Say = 1
- ["I write it when I come back down."](#scene-s4c) do Say = 2
- [Write {Love: her|his} name beside the place for yours](#scene-s4c) do Say = 3

# Scene: s4c
## Do:
- Saga = 4
- RoadDay = Day
- Trust += 3
- more = 40 * Level
- Experience += more
- pause 1.5
- if Say == 1: say You write it, large, where there is still room. {Love: Lucia|Daniel} watches every letter. "If anybody ever makes a line through that," {Love: she|he} says, "I will break his fingers. I am only saying."
- if Say == 2: say "That is against the custom," says {Love: Lucia|Daniel}. Then {Love: she|he} thinks about it. "No. That is the first clever thing that anybody has done in this room." {Love: She|He} puts the coal into your pocket. "Keep it for that day."
- if Say == 3: Trust += 2; say {Love: Lucia|Daniel} reads it, and then reads it again. "I am not going up there," {Love: she|he} says. You say nothing. "I am not," {Love: she|he} says again, with less voice. {Love: She|He} does not wipe it away.
>+ Four hundred people stood where you stand. You learn something from every name. Experience +{more}.
> On the stairs {Love: Lucia|Daniel} stops. "The boss must never know that the door is open. There is wine down there that is older than the town." {Love: She|He} thinks. "We should try one bottle. To see if it is still good. Tomorrow."

## Choice:
-< [Close the black door](#scene-bar)

# Scene: s5
> The wine is still good. It is very good. You sit on the floor of the secret room with one candle and one bottle, and {Love: Lucia|Daniel} tells you how to steal a horse (you have to become its friend first).
>
> Then there are steps on the stairs. Heavy steps. The boss of the house!
>
> "The barrel!" says {Love: Lucia|Daniel} without a sound. In the corner stands a big empty barrel. One barrel.

## Choice:
- [Both into the barrel. Quick!](#scene-s5b) do Say = 1
- [Push {Love: her|him} into the barrel, and stand in front of it](#scene-s5b) do Say = 2
- [Blow out the candle and do not move](#scene-s5b) do Say = 3

# Scene: s5b
## Do:
- Saga = 5
- RoadDay = Day
- Trust += 4
- Defense += 1
- pause 1.5
- if Say == 1: say It is a barrel for one. You are two. Your knee is in {Love: her|his} back, and {Love: her|his} hair is in your mouth, and you both shake because you must not laugh. The boss walks around for a year. Then he takes a bottle, says "nobody will know", and goes.
- if Say == 2: say The boss comes in with a lamp and sees you. Only you. "I was looking for the toilet," you say. He looks at the bottle. He looks at you. "It is good, is it not?" he says. "I come here every Tuesday. Do not tell {Love: Lucia|Daniel}." The barrel behind you makes a small noise.
- if Say == 3: say It is black as a grave. The boss comes in, walks into the wall, says a bad word, takes a bottle in the dark and goes. He had no lamp. He does this in secret too! When the steps are gone, a hand finds your hand, and holds it a little longer than it has to.
>+ You have learned to be very quiet when it counts. Defense +1, for always.
> "You are a good partner in crime," says {Love: Lucia|Daniel}, and takes a spider out of {Love: her|his} hair. "For a Walker. Come back when Old Ben calls you a Fighter. Then I show you the best place in this house. It is not in the cellar."

## Choice:
-< [Go up, one after the other](#scene-bar)

# Scene: s6
> A storm has thrown half of the roof into the street. {Love: Lucia|Daniel} stands in the yard with a ladder, a box of tiles and a hammer.
>
> "The boss wants to wait for the roofer," {Love: she|he} says. "The roofer comes in three weeks. My bed is under the hole." {Love: She|He} gives you the box. "Are you afraid of high places? Say the truth. I can see it anyway."

## Choice:
- ["No." Go up first](#scene-s6b) do Say = 1
- ["A little." Hold the ladder, then come after {Love: her|him}](#scene-s6b) do Say = 2
- ["Yes." Tie a rope around both of you](#scene-s6b) do Say = 3

# Scene: s6b
## Do:
- Saga = 6
- RoadDay = Day
- Trust += 3
- Defense += 1
- pause 1.5
- if Say == 1: say You go up like a hero, and at the top you look down. That was a mistake. {Love: Lucia|Daniel} comes up behind you and puts a hand on your back. "Look at the tiles," {Love: she|he} says. "The street is not going away. It will be there when we are finished."
- if Say == 2: say {Love: Lucia|Daniel} runs up the ladder as if it was a stair, and then walks along the top of the roof with both hands in the pockets. You come after {Love: her|him} on your knees. "Good," {Love: she|he} says. "Knees are fine. I began on my belly."
- if Say == 3: say "A rope!" says {Love: Lucia|Daniel}. "The first honest person on this roof." {Love: She|He} ties it with a knot that you have never seen. "If you fall, I fall too. So do not fall. I have plans."
> You work until the evening. {Love: She|He} shows you how to stand: the weight low, the feet wide, never against the wind. When the last tile is in its place, you can walk on a roof.
>+ Who can stand on a wet roof can stand in a fight. Defense +1, for always.
> "Do not go down yet," says {Love: Lucia|Daniel}. "Tomorrow, when it is dark, I show you why I wanted the room under the roof. Bring a coat."

## Choice:
-< [Climb down, slowly](#scene-bar)

# Scene: s7
## View:
- photo dragon/roof
> Night. You sit on the new tiles, and {Love: Lucia|Daniel} points to the north. There is the mountain, black against the stars. Near the top there is a small red light.
>
> "Smoke with fire under it," {Love: she|he} says. "It is at home tonight." {Love: She|He} takes a small book out of {Love: her|his} coat and makes a sign in it. The book is full of such signs, page after page.
>
> "Every night since spring. When it is at home. When it flies, and which way. When it comes back, and how slowly." {Love: She|He} closes the book. "After it has eaten, it sleeps for three days. Nobody in this town knows that. They only know how to run."

## Choice:
- ["Why do you do this?"](#scene-s7b) do Say = 1
- ["This book is worth more than a sword."](#scene-s7b) do Say = 2
- ["May I write the sign tonight?"](#scene-s7b) do Say = 3

# Scene: s7b
## Do:
- Saga = 7
- RoadDay = Day
- Trust += 3
- more = 60 * Level
- Experience += more
- pause 1.5
- if Say == 1: say "Somebody has to," says {Love: Lucia|Daniel}. It is not the whole answer, and {Love: she|he} knows that you know. "Ask me again when you have fought something that can kill you. Then you will understand the answer."
- if Say == 2: say "It is," says {Love: Lucia|Daniel}. "And I show it to you. Think about what that means, while I think about why I do it."
- if Say == 3: Trust += 2; say {Love: She|He} gives you the book and the pencil. You make the sign: a small flame, for at home. Your hand shakes a little. "Now it is our book," says {Love: Lucia|Daniel}, and looks at the mountain, not at you.
>+ You read the book until the candle is gone. Now you know when the dragon sleeps, and that it can be tired. Experience +{more}.
> Under you the town goes to sleep, light after light. On the church tower something small and grey walks along the edge of the roof. "The Boss," says {Love: Lucia|Daniel}. "She goes up there to look down on us. She always comes back for breakfast."

## Choice:
-< [Stay until the red light goes out](#scene-bar)

# Scene: s8
> The Boss did not come back for breakfast.
>
> {Love: Lucia|Daniel} has not served a single beer today. {Love: She|He} stands in the square and looks up. High on the church tower, on a stone that is as wide as a hand, sits a grey cat with one eye. She does not cry. She only looks at the town as if it was all your fault.
>
> "She went up in the storm, and a stone broke away behind her," says {Love: Lucia|Daniel}. "The priest says that it is the will of God. I told the priest what I think of that. We have to go up."

## Choice:
- [Climb the tower with a sausage in your teeth](#scene-s8b) do Say = 1
- [Climb up, sit down near her, and wait until she comes](#scene-s8b) do Say = 2
- [Call from the window under her: "Boss! Please. The guests are waiting."](#scene-s8b) do Say = 3

# Scene: s8b
## Do:
- ok = Say == 2 or random(1, 100) <= 55 + Luck * 2 + Miss * 25
- say {Love: Lucia|Daniel} goes up the wall beside you, and shows you every stone before you take it. Half of the town stands in the square. Somebody sells nuts.
- pause 2
- if not ok: go #scene-s8-bad
- if Say == 1: say She smells the sausage. She thinks. She walks over your arm, over your head and down your back, with the sausage, and waits for you at the bottom.
- if Say == 2: say You sit on the cold stone and look at the town, like she does. It takes an hour. Then something warm climbs on your knees, turns around three times, and stays. You carry her down inside your coat.
- if Say == 3: say She looks at you. Nobody has ever said please to her. She gets up, walks down a wall that no cat can walk down, and goes into the tavern without looking back.
- Saga = 8
- RoadDay = Day
- Miss = 0
- Trust += 4
- gain cat-whisker
- news {Name} brought the Boss down from the church tower. The priest says that it was the will of God.
> In the evening the Boss sits on the bar and washes herself. Then she comes over, looks at you with her one eye, and leaves something on your hand. A long white whisker.
>
> "She has never done that," says {Love: Lucia|Daniel}. "Not for me. Not for anybody." {Love: She|He} is a little jealous, and very proud.
>+ The Boss gives you one of her whiskers. It is in your bag.
> "A Fighter who climbs for a cat," says {Love: Lucia|Daniel}. "Become a Hunter. I may need one. Somebody has been asking about me in the villages."

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Scratch the Boss behind the ear. Carefully](#scene-bar)

# Scene: s8-bad
## Do:
- RoadDay = Day
- Miss += 1
- Health = max(1, Health - MaxHealth / 5)
- if Say == 1: say- Near the top you have to breathe, and for that you open your mouth. The sausage falls for a long time. A dog in the square has the best day of its life. The Boss looks at you, and turns her back.
- if Say == 3: say- The Boss looks down at you. Then she looks away. She has heard better speeches. You lean out a little more, and the window lets you go. A cart full of hay stands under it, thank God.
> "Tomorrow," says {Love: Lucia|Daniel}, and pulls hay out of your collar. "She will not fall. She is too proud. But tomorrow we try it another way."

## Choice:
-< [Go and lie down](#scene-bar)

# Scene: s9
> After closing time {Love: Lucia|Daniel} hangs the lid of a barrel on the wall, and draws a face on it with coal. It has small eyes and a black hat.
>
> "Somebody is asking questions about me," {Love: she|he} says. "A man in black. I have run from him for a year. I am tired of running." {Love: She|He} puts six knives on the bar. "I can throw these. Tonight I teach you. And you teach me what Old Ben teaches you. That is the deal."
>
> You take the first knife. It is lighter than you thought.

## Choice:
- [Throw with all your strength](#scene-s9b) do Say = 1
- [Breathe out first, then throw](#scene-s9b) do Say = 2
- [Close one eye and aim for a long time](#scene-s9b) do Say = 3

# Scene: s9b
## Do:
- pause 1.5
- if Say == 1: say The knife goes through the lid, through the wall, and into the kitchen. Somebody screams. It is only the cook. "Strong," says {Love: Lucia|Daniel}. "And now once more, as if you wanted to hit something."
- if Say == 2: say The knife stays in the lid, in the left eye. {Love: Lucia|Daniel} says nothing for a moment. "Who told you about the breath?" Nobody did. "Then you are dangerous," {Love: she|he} says, and gives you the next one.
- if Say == 3: say You aim until your arm shakes. The knife hits the hat. "The hat is innocent," says {Love: Lucia|Daniel}. "Do not think. Your hand knows where the face is. Your head only gets in the way."
> You throw until two in the morning. {Love: She|He} stands behind you and moves your arm, your shoulder, your feet. Then it is your turn, and you show {Love: her|him} how to stand when somebody hits back. {Love: She|He} learns faster than you did.
## Do:
- Saga = 9
- RoadDay = Day
- Trust += 3
- Attack += 2
- say+ You can throw a knife now, and you know where to aim. Attack +2, for always.
- say+ New at the bar: you can train with {Love: Lucia|Daniel}, once for each level that you reach.

## Choice:
-< [Pull the knives out of the wall](#scene-bar)

# Scene: s10
> There is nobody behind the bar. On the wood lies a black glove, alone, like a letter.
>
> You find {Love: Lucia|Daniel} upstairs. {Love: Her|His} bag is on the bed, and {Love: she|he} throws things into it without looking. "He was here. He left that for me to find. That is how they do it. First the glove, then the man."
>
> {Love: She|He} closes the bag. "The horse is fast. By tomorrow I can be in another country. I am good at this. I have done it four times."

## Choice:
- ["Then go. I will carry the bag to the horse."](#scene-s10b) do Say = 1
- ["Stay. This time you are not alone."](#scene-s10b) do Say = 2
- [Take the bag, and sit down on it](#scene-s10b) do Say = 3

# Scene: s10b
## Do:
- Saga = 10
- RoadDay = Day
- Trust += 5
- pause 1.5
- if Say == 1: say {Love: She|He} stops. "You would let me go?" You nod. It is the hardest nod of your life. {Love: Lucia|Daniel} sits down on the bed. "Nobody ever let me go. They always wanted to keep me, or to catch me." {Love: She|He} opens the bag again. "Then I can stay. That is strange. I do not understand it myself."
- if Say == 2: say "Four times I was alone," says {Love: Lucia|Daniel}. {Love: She|He} looks at you for a long time, as one looks at a bridge before one walks on it. Then {Love: she|he} takes the first thing out of the bag again. It is a hair brush. Then the second.
- if Say == 3: say "Get off my bag." You do not get off the bag. "I can lift you," says {Love: Lucia|Daniel}. {Love: She|He} tries. {Love: She|He} cannot. Then you both sit on the bag, and {Love: she|he} laughs, and it sounds a little like crying. "You are heavy, and you are stupid," {Love: she|he} says. "Fine. I stay."
>+ {Love: Lucia|Daniel} trusts you a lot more now.
> {Love: She|He} throws the black glove into the fire. "But if I stay, I want to know who sends him. Tomorrow night we follow him to his camp. Quietly. I do the quiet part."

## Choice:
-< [Help to unpack](#scene-bar)

# Scene: s11
> The man in black has his camp in the old stone pit, an hour from the town. A fire, a tent, a horse, and a dog as big as a calf, which sleeps with one ear up.
>
> He sits at the fire and writes. Then he puts the paper into his bag, and lies down.
>
> "I want that paper," says {Love: Lucia|Daniel} into your ear. "I go for the bag. You do something about the dog."

## Choice:
- [Fight the dog, far from the fire](#fight-wood) -> win:#scene-s11b; lose:#scene-s11-bad; flee:#scene-s11-bad
- [Throw the dog your supper, and scratch its belly](#scene-s11-soft)

# Scene: s11-soft
## Do:
- ok = random(1, 100) <= 45 + Luck * 2 + Charm + Miss * 25
- say The dog opens one eye. You hold out your sausage and say something friendly, very quietly.
- pause 2
- if ok: say It eats the sausage. It turns on its back. You scratch a belly as big as a table, and it makes a sound of pure joy. It is not a bad dog. It only has a bad job.
- if ok: go #scene-s11b
- say- It eats the sausage. Then it remembers its job.

## Choice:
- [Now you have to fight](#fight-wood) -> win:#scene-s11b; lose:#scene-s11-bad; flee:#scene-s11-bad

# Scene: s11-bad
## Do:
- RoadDay = Day
- Miss += 1
- Health = max(Health, MaxHealth / 4)
> The dog barks, the man jumps up, and you run through the night with {Love: Lucia|Daniel} pulling you by the sleeve. Behind a rock you both fall down and breathe.
>
> "He did not see our faces," says {Love: Lucia|Daniel}. "And now I know where he keeps the bag. Tomorrow."

## Choice:
-< [Walk home in the dark](#scene-bar)

# Scene: s11b
## Do:
- Saga = 11
- RoadDay = Day
- Miss = 0
- Trust += 3
- more = 80 * Level
- Experience += more
- Gold += 40 * Level
> When you come back to the rock, {Love: Lucia|Daniel} is already there, with a paper in one hand and a purse in the other. "The purse was next to it," {Love: she|he} says. "It would have been rude to leave it."
>
> You read the paper by the light of the moon.
>
> "I have found the {Love: sister|older brother}. The {Love: brother|younger one} is not with {Love: her|him}. {Love: She|He} has friends here. One of them is training with the old teacher. I need more men, or more time."
>
> "The {Love: brother|younger one} is not with {Love: her|him}," says {Love: Lucia|Daniel} slowly. "So they do not have him either." {Love: She|He} folds the paper very small. "And one of {Love: her|his} friends is training with the old teacher. That is you. He is afraid of you! Of a Hunter!"
>+ Your part of the purse: {40 * Level} gold. Experience +{more}.
> "Become a Soldier," says {Love: Lucia|Daniel} on the way home. "Become something that he is right to be afraid of. I think that I will need you soon. I have a feeling in my nose."

## Choice:
-< [Walk home together](#scene-bar)

# Scene: s13
> You cannot sleep, and you go down to the kitchen of the tavern for some water. It is three in the morning. There is a candle on the table, and behind the candle sits {Love: Lucia|Daniel}, with a long rope around the arm.
>
> "I bought rope," {Love: she|he} says. "He wrote: bring rope. So I bought rope. Then I thought that it may be too short, and I bought more." There are four ropes on the table. "Tomorrow night is the bridge. I cannot sleep. Sit down. Talk to me, or I buy a fifth one."

## Choice:
- ["Tell me about him. What is the first thing that you remember?"](#scene-s13b) do Say = 1
- ["Why does he always write about eggs?"](#scene-s13b) do Say = 2
- [Make tea for two, and sit down beside {Love: her|him}](#scene-s13b) do Say = 3

# Scene: s13b
## Do:
- pause 1.5
- if Say == 1: say "He was three, and he had opened the door of the neighbour, and sat in her kitchen and ate her cake," says {Love: Lucia|Daniel}. "She was not angry. She said: this child will be rich or in prison. She was right, twice."
- if Say == 2: say "Because he cannot make them," says {Love: Lucia|Daniel}. "He has tried all his life. Our mother made eggs that people talked about in three villages. He thinks that it is in the blood. It is not in the blood."
- if Say == 3: say You make tea. It is too strong. {Love: She|He} drinks it and says that it is perfect. For a while you only sit there, with four ropes and one candle.
> Then {Love: she|he} is quiet for a moment. "You asked me once about the spoon. No. You did not ask. You are too polite. I tell you anyway."
>
> "It was the spoon of our mother. She fed us with it. When there was not enough, she said that the spoon was magic, and that everything tastes like more with it." {Love: Lucia|Daniel} turns the candle a little. "She went north when I was twelve. One last job, she said. A big one. After that we would never have to steal again. She kissed us, and she took the horse."
>
> "She did not come back. Nico took the spoon the same night. He has it still. I think he will have it when he is a hundred."

## Choice:
- ["Where in the north?"](#scene-s13c) do Say = 1
- [Say nothing. Put your hand on {Love: her|his} hand](#scene-s13c) do Say = 2
- ["You were twelve. Who looked after you?"](#scene-s13c) do Say = 3

# Scene: s13c
## Do:
- Saga = 13
- RoadDay = Day
- Trust += 4
- MaxHealth += 5
- Health += 5
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} looks at you, and something closes in {Love: her|his} face, like a door. But slowly. Not with a bang. "Not tonight," {Love: she|he} says. "First I want my brother back. One thing after the other. I am not strong enough for two."
- if Say == 2: say {Love: She|He} looks at your hand. {Love: She|He} does not take {Love: hers|his} away. "It is fourteen years ago," {Love: she|he} says. "It should not be like yesterday." The candle burns down, and you both let it.
- if Say == 3: say "I did," says {Love: Lucia|Daniel}. "I looked after both of us. I was good at talking, and he was good at doors. We did not go hungry. We only stopped being children, a little early."
>+ Somebody has told you the thing that hurts the most. You will not let {Love: her|him} down. Health +5, for always.
> Outside the first bird begins to sing. "Go to bed," says {Love: Lucia|Daniel}. "Tomorrow night I need you awake. And take one of the ropes. I have four."

## Choice:
-< [Take a rope](#scene-bar)

# Scene: s16
> The silver plate of the tax man is sold, and for once there is good wine on the table, and it is your wine. {Love: Lucia|Daniel} has had three glasses. {Love: She|He} is not drunk. {Love: She|He} is only a little more honest than on other days.
>
> "You never asked why I came to this town," {Love: she|he} says. "A town at the end of the road, under a mountain with a dragon on it. Nobody comes here to hide. It is a stupid place to hide."
>
> {Love: She|He} takes something out of {Love: her|his} shirt. It hangs on a string around {Love: her|his} neck: a small fish, made of iron.

## Choice:
- ["The fish. You asked the grey man about a fish."](#scene-s16b) do Say = 1
- ["You did not come here to hide."](#scene-s16b) do Say = 2
- [Wait. This is not the moment to speak](#scene-s16b) do Say = 3

# Scene: s16b
## Do:
- pause 1.5
- if Say == 1: say "You remember that," says {Love: Lucia|Daniel}. "Of course you remember that. You remember everything that I say. It is a terrible thing in a friend."
- if Say == 2: say "No," says {Love: Lucia|Daniel}. "I came here to look."
- if Say == 3: say {Love: She|He} waits for your question. It does not come. "Thank you," {Love: she|he} says. "Now I have to say it by myself. That is harder, and it is better."
> "My mother was the best thief of the south. No door, no wall, no lock. On every job she left a small fish, cut into the wood or the stone. So that people knew that it was her, and that it was done well."
>
> "Her last job was the biggest one that anybody ever tried. Not a bank. Not a king." {Love: Lucia|Daniel} looks to the north, through the wall. "She went to steal from the dragon. One hand full of that gold, and her children are free for the rest of their lives. The last letter that we got came from here. From Greenhill."
>
> "So when I lost Nico, and I had nowhere to go, I went where she went. I work in the house where she drank her last beer. I look at the mountain every night. And everybody who comes down, I ask about a fish."

## Choice:
- ["When I go up there, I will look at every wall."](#scene-s16c) do Say = 1
- ["Do you think that she is alive?"](#scene-s16c) do Say = 2
- ["That is why you count the dragon hunters. And why you do not want to like them."](#scene-s16c) do Say = 3

# Scene: s16c
## Do:
- Saga = 16
- RoadDay = Day
- Trust += 5
- gain iron-fish
- pause 1.5
- if Say == 1: say "I know that you will," says {Love: Lucia|Daniel}. "That is the problem. Before, I only wanted somebody to kill it. Now I also want that somebody to come back down. It was easier before."
- if Say == 2: say "No," says {Love: Lucia|Daniel}. Then: "I do not know." Then, after a long time: "She was very hard to kill. You should have seen her with a bread knife."
- if Say == 3: say {Love: Lucia|Daniel} puts the glass down. "Four hundred and twelve names in the cellar," {Love: she|he} says. "I have served beer to nineteen of them myself. Yes. I try not to like them. With you I did not try hard enough."
> {Love: She|He} takes the string from {Love: her|his} neck, and puts it around yours. The iron is still warm.
>
> "She made two of these. One for him and one for me. If you find her sign up there, you will know it. Same fish." {Love: She|He} pushes it under your shirt. "And now you have to come back. It is not yours. I only lend it."
>+ {Love: Lucia|Daniel} gives you the iron fish. It is in your bag.
>+ Now you know why {Love: she|he} wants the dragon dead. It is your fight, and it is {Love: hers|his} too.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Drink the last glass together](#scene-bar)

# Scene: s17
> "Put your boots on," says {Love: Lucia|Daniel}. "I want to show you something that I found in my first week here. I have never shown it to anybody."
>
> You walk north for two hours, to the place where the road ends and the mountain begins. There is an old stone there, as tall as a man, with moss on it. {Love: Lucia|Daniel} pulls the moss away with both hands.
>
> In the stone, at the height of the knee, somebody has cut a small fish. It is old. Rain has made it soft. But it is the same fish that you wear around your neck.
>
> Then something moves between the rocks above you. It has heard you. It lives here.

## Choice:
- [Stand in front of {Love: Lucia|Daniel} and fight](#fight-wood) -> win:#scene-s17b; lose:#scene-s17-bad; flee:#scene-s17-bad

# Scene: s17-bad
## Do:
- RoadDay = Day
- Health = max(Health, MaxHealth / 4)
> You wake up on the road, with your head on a coat. {Love: Lucia|Daniel} has carried you. You do not know how. "It did not follow us," {Love: she|he} says. "And the fish is still there. It has waited fourteen years. It can wait until tomorrow."

## Choice:
-< [Walk home, on two legs if you can](#scene-bar)

# Scene: s17b
## Do:
- Saga = 17
- RoadDay = Day
- Trust += 3
- more = 100 * Level
- Experience += more
- Luck += 1
- Health = max(Health, MaxHealth / 2)
> It lies still. {Love: Lucia|Daniel} is already back at the stone, on {Love: her|his} knees. {Love: She|He} puts a finger into the lines of the fish, very carefully, like somebody who touches a face.
>
> "The head points up the mountain," {Love: she|he} says. "She always made it look where she was going. So this is where she began to climb. From here I know nothing."
>
> {Love: She|He} stands up and cleans {Love: her|his} knees. "I come here sometimes and talk to it. I told it about you." {Love: She|He} goes a little red. "It did not say anything against you."
>+ You have stood at the foot of the mountain, and you have won there. Experience +{more}. Luck +1, for always.
> On the way home {Love: she|he} is quiet for a long time. Then: "A Captain could go a little way up that path. A Knight could go further. I am only saying. And tomorrow I get my brother back, or I become a Knight myself."

## Choice:
-< [Walk home together](#scene-bar)

# Scene: s19
> Nico sits at the bar and eats his fourth egg. (Somebody else made it.) "The last letter of Mother," he says with a full mouth. "I had it for years. It got wet, and I lost it in a river, together with my trousers. But I know one line by heart."
>
> He closes his eyes. "The old teacher of this town helps me. He does not want to. He says that I am the best that he ever had, and that this is exactly why."
>
> {Love: Lucia|Daniel} puts down the glass. "Old Ben," {Love: she|he} says. "Old Ben! I have brought that man his tea for a year!"
>
> Ten minutes later the three of you stand in the school. Old Ben looks at the iron fish around your neck, and sits down slowly, like a very old man.

## Choice:
- ["You knew her."](#scene-s19b) do Say = 1
- [Let {Love: Lucia|Daniel} speak. It is {Love: her|his} question](#scene-s19b) do Say = 2
- ["Why did you never tell {Love: her|him}?"](#scene-s19b) do Say = 3

# Scene: s19b
## Do:
- pause 1.5
- if Say == 1: say "I knew her for one summer," says Old Ben. "It was enough."
- if Say == 2: say {Love: Lucia|Daniel} cannot find the first word. Old Ben waits. Then he begins by himself, and that is kind of him.
- if Say == 3: say "Because {Love: she|he} has the eyes of {Love: her|his} mother," says Old Ben. "I saw it on the first day. And I was afraid that {Love: she|he} had the plans of {Love: her|his} mother too. I was right, was I not?"
> "She came to me and said: teach me to climb, and to be quiet near something very big. I said no. She came every morning for two weeks, and made my tea, and it was terrible tea. Then I said yes."
>
> He points at the wall with the pictures of his pupils, all those black frames. One frame, in the corner, has no picture in it. "She never sat for one. She said that a thief with a picture is a fool. She went up on a night in autumn, when it had flown south. I waited at the gate for three days."
>
> "I have not gone near that mountain since. I teach others to go. It is easier." He looks at {Love: Lucia|Daniel}. "She talked about you both, every day. The {Love: girl|big one} who can talk a dog out of its bone. The {Love: boy|small one} who opens doors."

## Choice:
- ["Teach me what you taught her."](#scene-s19c) do Say = 1
- ["She was not a fool. And you are not at fault."](#scene-s19c) do Say = 2
- [Take the empty frame from the wall, and give it to {Love: Lucia|Daniel}](#scene-s19c) do Say = 3

# Scene: s19c
## Do:
- Saga = 19
- RoadDay = Day
- Trust += 4
- Defense += 2
- pause 1.5
- if Say == 1: say Old Ben stands up, and for a moment he is not old. "Her step," he says. "Low, and soft, and never twice in the same place. Come." He shows you until it is dark. {Love: Lucia|Daniel} watches from the wall, and moves {Love: her|his} feet without knowing it.
- if Say == 2: say Old Ben says nothing for a while. "Fourteen years I have waited for somebody to say that," he says. "I thought that it would not help. It helps a little." Then he shows you her step, low and soft, until it is dark.
- if Say == 3: say {Love: Lucia|Daniel} holds the empty frame with both hands. "I have no picture of her either," {Love: she|he} says. Old Ben nods. "Then keep it empty. That is how she wanted it." Later he shows you her step, low and soft, until it is dark.
>+ Old Ben teaches you the step of the best pupil he ever had. Defense +2, for always.
> At the door Old Ben holds you back by the arm. His hand is still like iron. "The {Love: daughter|older son} will want to go up," he says quietly. "Not today. But the day will come. Do not let {Love: her|him} go alone. And do not go alone yourself. That was the mistake. It was mine."

## Choice:
-< [Walk back to the tavern, all three](#scene-bar)

# Scene: s20
> There is shouting in the kitchen. You know both voices.
>
> "We have each other again!" shouts Nico. "We have a horse! We go home, we buy a boat, we forget the north! She is dead. Fourteen years. People do not hide for fourteen years!"
>
> "You did not see the fish at the stone!" shouts {Love: Lucia|Daniel}. "I am not going before I know. And I will know when that thing is dead!"
>
> The door flies open. They both see you. "Tell {Love: her|him}," they both say, at the same time, and point at each other.

## Choice:
- ["Nico, {Love: she|he} stays. And I think that you stay too. Who else makes the eggs?"](#scene-s20b) do Say = 1
- ["Both of you are afraid of the same thing. Only in two ways."](#scene-s20b) do Say = 2
- [Take two plates from the wall and give one to each. "Go on. I wait."](#scene-s20b) do Say = 3

# Scene: s20b
## Do:
- Saga = 20
- RoadDay = Day
- Trust += 4
- Charm += 2
- pause 1.5
- if Say == 1: say Nico opens his mouth. "My eggs are terrible," he says. "Everybody says so." "They are," says {Love: Lucia|Daniel}. "Stay and learn." It is quiet. Then Nico begins to laugh, and cannot stop, and sits down on the floor.
- if Say == 2: say Nobody speaks. "I am afraid that she is dead," says Nico at last. "I am afraid that she is not," says {Love: Lucia|Daniel}, "and that she never came back to us." They look at each other. It is the first time that either of them has said it.
- if Say == 3: say They look at the plates. They look at you. Nico throws his plate first, at the wall, with great feeling. {Love: Lucia|Daniel} throws the second one. Then they stand in the pieces and breathe, and nobody is angry any more. "The boss will take it from my pay," says {Love: Lucia|Daniel}.
> In the end Nico stays. He gets the small room behind the kitchen, and a white hat, and the cook gets a helper that he did not ask for.
>
> "I stay until it is dead," Nico says to you later, alone. "Then I take {Love: her|him} home. If you are still alive then, you can come too. {Love: She|He} will not go without you anyway. I have eyes. And very big ears."
>+ You have said the right thing at the right time. Charm +2, for always.
>+ New at the bar: Nico cooks now. You can eat what he makes. It is an adventure.

## Choice:
-< [Help to sweep](#scene-bar)

# Scene: s23
> You ride south once more, the two of you, for one day at the sea. {Love: Lucia|Daniel} takes you along the beach, away from the boat, to a place where four black posts stand in the sand.
>
> "This was our house," {Love: she|he} says. "It was made of wood, and it was the colour of an egg. Here was the door. Here was the table." {Love: She|He} walks through rooms that are not there. "Here we waited for her. Two years. Then the rent man came."
>
> {Love: She|He} sits down where the table was. "She always said: one day we buy a boat, and nobody can tell us where to live. I thought that the boat was my idea. It was hers. I only found that out when I had bought it."

## Choice:
- ["Then the boat was waiting for you. For fourteen years."](#scene-s23b) do Say = 1
- ["What do we do when the dragon is dead?"](#scene-s23b) do Say = 2
- [Sit down at the table that is not there, and ask what there is for supper](#scene-s23b) do Say = 3

# Scene: s23b
## Do:
- Saga = 23
- RoadDay = Day
- Trust += 4
- Luck += 2
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} looks out at the water for a long time. "You say things like that," {Love: she|he} says, "as if they were nothing. And then I have to think about them for a week."
- if Say == 2: say "We," says {Love: Lucia|Daniel}. "You said we again." {Love: She|He} draws a boat in the sand with one finger. "We sail. Or we keep the tavern, and sail on Sundays. Or we do something that I cannot think of yet. Ask me when it is dead. I do not make plans with a dragon in them."
- if Say == 3: say {Love: Lucia|Daniel} looks at you, and then {Love: she|he} gets up and puts two plates on the table that is not there. "Fish," {Love: she|he} says. "And eggs. Do not put your arms on the table, Mother does not like that." You eat a supper of air, in a house of air, and it is the best one of the journey.
> When the sun is gone, {Love: she|he} takes a knife and cuts something into one of the black posts. A small fish. Its head looks to the north.
>
> "So that somebody knows that we were here," {Love: she|he} says. "And where we went."
>+ You have been in a house that is gone, with somebody who is not. Luck +2, for always.
> "Tomorrow we ride home," says {Love: Lucia|Daniel}. "Home! I said home, and I meant the north. Did you hear that? Become a Hero quickly. I have had enough of waiting behind a bar."

## Choice:
-< [Walk back to the boat](#scene-bar)

# Scene: s24
> Old Ben has two wooden swords in his hands. He gives one to you. He gives the other one to {Love: Lucia|Daniel}.
>
> "I trained the mother," he says. "I will not watch the child go up there with knives and good luck. From today you are my pupil, like this one. And a pupil learns by losing." He sits down with his tea. "Fight. Do not be polite. The dragon is not polite."
>
> {Love: Lucia|Daniel} turns the wooden sword in the hand, and smiles at you in a way that you do not like at all.

## Choice:
- [Fight {Love: her|him}, and do not hold back](#fight-spar) -> win:#scene-s24-won; lose:#scene-s24-lost; flee:#scene-s24-lost

# Scene: s24-won
## Do:
- Saga = 24
- RoadDay = Day
- Trust += 3
- Attack += 3
- Health = max(Health, MaxHealth / 2)
> {Love: Lucia|Daniel} sits in the dust, and holds one arm. "Again," {Love: she|he} says. Old Ben shakes his head. "Tomorrow. You were good. This one was better, today." He looks at you. "And you saw every hit before it came. Why?"
>
> You think about it. You know how {Love: she|he} moves. You have watched nothing else for months.
>
> "That is how it is," says Old Ben. "You fight best beside somebody that you can read. Remember it."
>+ You have fought a friend without holding back, and you are still friends. Attack +3, for always.

## Choice:
-< [Help {Love: her|him} up](#scene-bar)

# Scene: s24-lost
## Do:
- Saga = 24
- RoadDay = Day
- Trust += 4
- Attack += 3
- Health = max(Health, MaxHealth / 2)
> You lie in the dust and look at the sky. A face comes between you and the sky. "Did that hurt?" asks {Love: Lucia|Daniel}, very friendly. "I hope that it hurt a little. I have waited so long for that."
>
> Old Ben laughs into his tea. "You held back in the first minute," he says to you. "You do not have to. Look at {Love: her|him}. That one does not break."
>
> {Love: Lucia|Daniel} gives you a hand and pulls you up. {Love: She|He} does not let go at once. "Now you know," {Love: she|he} says. "I am not something that you have to stand in front of. I stand next to you."
>+ You have learned not to hold back. Attack +3, for always.

## Choice:
-< [Hold your head](#scene-bar)

# Scene: s25
> "Old Ben says that we are ready for something with teeth," says {Love: Lucia|Daniel}. {Love: She|He} wears boots, a short coat, and four knives that you can see.
>
> You go into the forest together, deeper than the hunters go. {Love: She|He} walks without a sound. You do not. "Boots," {Love: she|he} says softly. "I said it on the first day."
>
> Then the birds are quiet, all at once. Something big comes through the trees, and it has smelled you.

## Choice:
- [Fight it together](#fight-wood) do Help = max(Help, 1) -> win:#scene-s25-won; lose:#scene-s25-lost; flee:#scene-s25-lost

# Scene: s25-lost
## Do:
- RoadDay = Day
- Health = max(Health, MaxHealth / 4)
> {Love: Lucia|Daniel} pulls you into a hole under a fallen tree, and puts a hand over your mouth. The thing looks for you for a long time. Then it goes.
>
> "We were too loud, and we stood too close together," {Love: she|he} says. "It could hit us both at once. Tomorrow you go left and I go right." {Love: She|He} takes the hand away. "And you breathe like a horse."

## Choice:
-< [Crawl out](#scene-bar)

# Scene: s25-won
## Do:
- Saga = 25
- RoadDay = Day
- Trust += 3
- won = 120 * Level
- Gold += won
- more = 120 * Level
- Experience += more
> It falls, and the ground shakes. {Love: Lucia|Daniel} stands on the other side of it, with a knife in each hand and leaves in the hair, and breathes hard.
>
> "Did you see that?" {Love: she|he} says. "You went left, I went right, and it did not know where to look! We did not even talk!" {Love: She|He} jumps over the animal and holds you by both arms. "Again! Tomorrow! Every day!"
>+ The skin and the teeth bring {won} gold. Experience +{more}.
>+ New at the bar: you can go hunting together, once a day.

## Choice:
-< [Carry it home, one at each end](#scene-bar)

# Scene: s26
## View:
- photo dragon/event
> In the middle of the night the bell of the church begins to ring, and does not stop.
>
> You run into the street. The sky over the town is red. Something very big goes over the roofs, slowly, like a ship, and where it has been, the roofs burn. It has never come down to the town before. Not in a hundred years.
>
> Then it is gone, back to the north. The mill burns. The roof of the tavern burns. {Love: Lucia|Daniel} stands in the door with a bucket, and shouts something that you cannot hear.

## Choice:
- [Up to the roof with the buckets. You know that roof](#scene-s26b) do Say = 1
- [Into the house. Get the people out, and the Boss](#scene-s26b) do Say = 2
- [Down to the cellar. The wall with the names must not burn](#scene-s26b) do Say = 3

# Scene: s26b
## Do:
- Saga = 26
- RoadDay = Day
- Trust += 5
- MaxHealth += 10
- Health = max(1, Health - MaxHealth / 5)
- pause 2
- if Say == 1: say You stand on the roof in the smoke, low, feet wide, like {Love: she|he} showed you. {Love: Lucia|Daniel} hands up bucket after bucket, and Big Bob brings them from the well, two in each hand, crying and running. When the sun comes up, half of the roof is black. The other half is there.
- if Say == 2: say You carry out the old woman with the keys, who hits you because you did not bring her chests. You carry out the cook. You find the Boss under a bed, and she lets you take her, and that is how you know that it is serious. Behind you {Love: Lucia|Daniel} and Big Bob fight for the roof until morning.
- if Say == 3: say The cellar is full of smoke. You hang wet cloths on the black door, and you throw water at it until your arms are dead. Above you {Love: Lucia|Daniel} and Big Bob fight for the roof. In the morning the door is hot, but behind it four hundred names are still on the wall. And yours.
> In the grey morning the whole town sits in the square, black in the face, and nobody speaks. The baker goes from one to the other with a basket of bread. He does not throw any of it.
>
> {Love: Lucia|Daniel} sits down next to you. {Love: Her|His} hands are burned, and {Love: she|he} holds them in a bucket. "I wanted it dead for my mother," {Love: she|he} says. "That was an old reason. A reason from a letter." {Love: She|He} looks at the black roof. "Now it has burned my house. Now I am angry."
## Do:
- news The dragon flew over Greenhill in the night. The mill is gone. {Name} and {Love: Lucia|Daniel} saved the tavern.
- say+ You have stood in the fire of the dragon, and you are still here. Health +10, for always.
> Old Ben comes over the square, slowly, with his stick. "It has seen that people get strong down here," he says. "It will come again. Not this month. But it will." He looks at you. "Become a Master. There is not much time left for being a Hero."

## Choice:
-< [Put your hands in the bucket too](#scene-bar)

# Scene: s27
> There is a paper on the bar, under a glass.
>
> "Back tomorrow. Feed the Boss. Do not look for me. L."
>
> Nico reads it over your shoulder. "{Love: She|He} has taken the rope," he says. "All four."
>
> You know where {Love: she|he} is. You run the whole way north. At the old stone with the fish there is nobody. But higher up, where the path goes between two rocks, a small figure sits and looks at the top of the mountain.

## Choice:
- [Sit down next to {Love: her|him} and say nothing](#scene-s27b) do Say = 1
- ["You wanted to go without me."](#scene-s27b) do Say = 2
- ["The Boss sends me. She says that the breakfast was late."](#scene-s27b) do Say = 3

# Scene: s27b
## Do:
- pause 1.5
- if Say == 1: say You sit. The wind is cold up here. After a long time {Love: Lucia|Daniel} speaks first.
- if Say == 2: say "Yes," says {Love: Lucia|Daniel}. {Love: She|He} does not look at you. "Do not shout. I have shouted at myself all night."
- if Say == 3: say {Love: Lucia|Daniel} makes a sound that is half a laugh. "Tell her that I am sorry," {Love: she|he} says. Then the laugh is gone.
> "I got this far. Then my legs stopped. I am not afraid of high places, and I am not afraid of the dark. But I sat here and thought: if I go up alone and do not come down, then you find a paper under a glass. Like we did. Back soon. Feed the children."
>
> {Love: She|He} turns to you at last. {Love: Her|His} eyes are red. "I will not do to you what she did to us. That is all. That is why I am still sitting here."

## Choice:
- ["Then we go up together, when I am ready. Not before. Promise."](#scene-s27c) do Say = 1
- [Take the four ropes, and carry them down for {Love: her|him}](#scene-s27c) do Say = 2
- ["She did not want to leave you. She wanted to come back rich. It is not the same."](#scene-s27c) do Say = 3

# Scene: s27c
## Do:
- Saga = 27
- RoadDay = Day
- Trust += 5
- pause 1.5
- if Say == 1: say "I promise," says {Love: Lucia|Daniel}. "Together, or not at all." {Love: She|He} holds out a hand, like a trader, and you shake it. {Love: She|He} does not smile. It is the most serious thing that {Love: she|he} has ever said to you.
- if Say == 2: say You take the ropes on your shoulder. {Love: She|He} lets you. On the way down {Love: she|he} holds on to the end of one of them, like a child that does not want to get lost. Neither of you says a word about it.
- if Say == 3: say {Love: Lucia|Daniel} thinks about that for the whole way down. At the old stone {Love: she|he} stops, and puts a hand on the fish. "It is not the same," {Love: she|he} says to it. "Did you hear? Somebody had to tell me, after fourteen years."
>+ {Love: Lucia|Daniel} will not go without you, and you will not go without {Love: her|him}.
> At the last turn of the path an old man stands in front of a small house and looks at you both. The wise man of the gate. He looks at the iron fish for a long time, and goes inside without a word.

## Choice:
-< [Go home. The Boss is waiting](#scene-bar)

# Scene: s28
## View:
- photo dragon/hermit
> "The old man at the gate looked at the fish," says {Love: Lucia|Daniel}. "As if he had seen it before. I did not sleep. We go and ask him."
>
> The wise man sits in front of his house, as always. He has a small box of wood on his knees. It was not there yesterday.
>
> "Fourteen years ago a woman came up this path at night," he says. "She gave me a letter, and she said: one day somebody comes and asks with a fish. Give it to them if they are strong enough to use it. If they are weak, burn it, it will only kill them." He looks at you. "A Master is strong enough. I was not sure about a Hero."

## Choice:
- [Let {Love: Lucia|Daniel} take the letter](#scene-s28b) do Say = 1
- ["Read it to us, old man. {Love: Her|His} hands are shaking."](#scene-s28b) do Say = 2
- ["You had this for a year while {Love: she|he} lived down there?"](#scene-s28b) do Say = 3

# Scene: s28b
## Do:
- Saga = 28
- RoadDay = Day
- Trust += 3
- more = 150 * Level
- Experience += more
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} opens it with two fingers, the way {Love: she|he} opens a lock. Then {Love: she|he} reads it to you. {Love: Her|His} voice holds.
- if Say == 2: say The old man reads slowly, like somebody who does not read often. {Love: Lucia|Daniel} listens with closed eyes.
- if Say == 3: say "I had my orders," says the wise man. "A woman who climbs to a dragon at night is not somebody whose orders you forget." {Love: Lucia|Daniel} almost laughs. Then {Love: she|he} takes the letter, and reads it to you.
> "The cave has two doors. The front door is as wide as a church, and it lies in front of it. The back door is a crack in the rock, on the north side, as wide as a child. I am not a child. So I go in at the front, when it has flown."
>
> "If I do not come down, do not come after me. That is an order. You will not listen. You never did, either of you. Then at least bring somebody strong."
>
> {Love: Lucia|Daniel} reads the last line twice. Then {Love: she|he} looks at you, from your boots to your head, like at the horse on the first day.
>
> "Somebody strong," {Love: she|he} says. "Well. I did what I was told. For the first time in my life."
>+ Now you know how the cave is built, and that there is a second way. Experience +{more}.

## Choice:
-< [Go down with the letter](#scene-bar)

# Scene: s29
> The tavern is closed. The letter lies on the kitchen table, between a candle and a pan of eggs that nobody eats. Nico has read it four times.
>
> "She knew that we would come," he says. "She knew it fourteen years ago. I did not even know it last month." He wipes his nose with the white hat. "As wide as a child. I was a child! I could have gone in at the back! I was seven, and I was very thin!"
>
> "You were seven, and you were afraid of chickens," says {Love: Lucia|Daniel}. Then {Love: she|he} turns to you. "So. How do we do it? You say. It is your fight too."

## Choice:
- ["I kill the dragon. Then we all three go into the cave, and we look."](#scene-s29b) do Say = 1
- ["You come up with me, and you watch my back. Nico waits at the gate with the horse."](#scene-s29b) do Say = 2
- ["First I must be a Legend. Old Ben says so. Then we talk about how."](#scene-s29b) do Say = 3

# Scene: s29b
## Do:
- Saga = 29
- RoadDay = Day
- Trust += 4
- if Partner: Help = max(Help, 2)
- pause 1.5
- if Say == 1: say "Simple," says Nico. "I like it. I do not like the part before the cave." "Nobody likes the part before the cave," says {Love: Lucia|Daniel}. "That is why it is still up there."
- if Say == 2: say "With the horse," says Nico. "I am good with the horse. The horse likes me." {Love: Lucia|Daniel} looks at you. "Watch your back," {Love: she|he} says. "I have done nothing else for a year."
- if Say == 3: say "A Legend," says {Love: Lucia|Daniel}. "A week ago I would have gone alone, with four ropes. Now I wait for a word from an old man with a stick. See what you have made of me."
> {Love: She|He} takes two knives, new ones, and puts them next to the letter. "From today I train every morning, before the bar opens. Old Ben says that I throw better than anybody he has seen. He has not seen many. But still."
## Do:
- if Partner: say+ {Love: Lucia|Daniel} is faster now. You can call {Love: her|him} in a fight twice a day.
- if not Partner: say+ When {Love: Lucia|Daniel} fights at your side one day, {Love: she|he} will be there twice a day.
> Nico looks at the cold eggs. "Mother would say that we need a good supper before something like this," he says. "I will cook." Nobody can stop him.

## Choice:
-< [Eat the eggs. All of them. For the family](#scene-bar)

# Scene: s30
## Do:
- if Done: go #scene-s30-late
> The whole town knows. Nobody has said it, and everybody knows it: one of these days you go up.
>
> When you come into the tavern, it gets quiet. Then people stand up, one after the other, and come to your table. They do not make speeches. They put things down.
>
> The healer brings his best bottles. The baker brings a cake as hard as a stone ("it keeps for a month, it is for the way"). Big Bob brings his lucky sock. The old woman with the keys brings nothing, but she says that the rent for your chest can wait.
>
> {Love: Lucia|Daniel} stands at the bar and watches the table get full. "Take two things," {Love: she|he} says. "You cannot carry it all. I know you. You would try."

## Choice:
- [The bottles of the healer, and the cake](#scene-s30b) do Say = 1
- [The bottles of the healer, and the lucky sock](#scene-s30b) do Say = 2
- [The cake and the sock. Bottles you can buy](#scene-s30b) do Say = 3

# Scene: s30b
## Do:
- Saga = 30
- RoadDay = Day
- Trust += 3
- pause 1.5
- if Say != 3: Potions = 5; say+ The healer fills your bag himself. You have 5 of 5 healing potions.
- if Say != 2: MaxHealth += 8; Health = MaxHealth; say+ You eat a piece of the cake every morning. It takes an hour. Health +8, for always, and full health.
- if Say != 1: Luck += 3; say+ You put on the sock of Big Bob. It is warm, and you do not ask why. Luck +3, for always.
> Big Bob cries when you take the sock, and he cries when you do not. The baker asks if the cake is good enough. You tell him that it is the best one. He has to sit down.
>
> Late in the night, when they have all gone, {Love: Lucia|Daniel} cleans the table. "They never did that for one of the others," {Love: she|he} says. "Four hundred names, and nobody got a sock. Do you know why? Because the others came, drank, and went up. You stayed first."

## Choice:
-< [Help to clean the table](#scene-bar)

# Scene: s30-late
## Do:
- Saga = 30
- RoadDay = Day
- Trust += 3
- MaxHealth += 8
- Health = MaxHealth
- Luck += 3
> When you come into the tavern, it gets quiet. Then people stand up, one after the other, and come to your table. The dragon is dead, and they have had time to think about what to bring.
>
> The baker brings a cake with your face on it. (It is a good cake. It is not a good face.) Big Bob brings his lucky sock: "I do not need it now. Nothing can happen any more." The old woman with the keys brings nothing, but she says that she is thinking about the rent.
>
> "Take it," says {Love: Lucia|Daniel} from the bar. "They want to give. Let them."
>+ You eat the cake and you wear the sock. Health +8 and luck +3, for always.

## Choice:
-< [Thank everybody, one after the other](#scene-bar)

# Scene: s31
> In the yard of the school stands a dragon.
>
> It is made of a red blanket, two brooms and a hay fork. Under the blanket are {Love: Lucia|Daniel} (the head, and the fire) and Nico (the tail, and the complaints). Old Ben sits on his chair with his tea, and half of the children of the town sit on the wall.
>
> "Again!" shouts Old Ben. "It breathes in. Its chest shines. Then comes the fire. What do you do when the chest shines?" The blanket breathes in, loudly. Under it somebody holds up a lamp.

## Choice:
- [Guard](#scene-s31b) do Say = 1
- [Hit it now, as hard as you can](#scene-s31b) do Say = 2
- [Run around it and hit the tail](#scene-s31b) do Say = 3

# Scene: s31b
## Do:
- pause 1.5
- if Say == 1: say You lift your shield. A bucket of water flies out of the mouth of the dragon, and breaks on the shield. You are dry. The children clap. "Good," says Old Ben. "Again. Until you do it in your sleep."
- if Say == 2: say You hit the blanket. A bucket of water hits you in the face. You stand there and drip. "Dead," says Old Ben. "Burned black. A hero made of coal." The children are very happy. "Again!"
- if Say == 3: say You run around and hit the tail. "Ow!" says the tail. "That is my leg!" Then the head turns around, and a bucket of water hits you in the back. "Dead," says Old Ben. "And it does not have a brother in the tail. Again!"
> You do it thirty times. In the end you do not think any more: lamp, shield. Lamp, shield. {Love: Lucia|Daniel} comes out from under the blanket, red and wet, and laughs. "I have wanted to throw water at you since the first day," {Love: she|he} says.
## Do:
- Saga = 31
- RoadDay = Day
- Trust += 3
- Defense += 3
- Lore = max(Lore, 2)
- say+ Guard when its chest shines. You will never forget it now. Defense +3, for always.
> "One thing," says Old Ben, when the children have gone. "The real one will hit harder than a bucket. But it does the same things in the same order. It is very old, and old things do not change." He looks into his cup. "I should know."

## Choice:
-< [Dry your clothes at the fire](#scene-bar)

# Scene: s32
> Nico waits for you in the kitchen, alone. He has taken off the white hat, and that makes it serious.
>
> "I have to give you something, and I do not want to," he says. He takes a spoon out of his pocket. It is an old wooden spoon, dark and thin from many years.
>
> "I took it on the night when she left. I have carried it for fourteen years. Through four prisons. Through a river, that time with the trousers." He holds it with both hands. "If she is up there, she should have it back. If she is not, then it should at least have been there. Do you understand? I do not. But it is right."

## Choice:
- ["I bring it back to you. With her, or with news of her."](#scene-s32b) do Say = 1
- ["Keep it, Nico. You come with us into the cave, and you carry it yourself."](#scene-s32b) do Say = 2
- [Take it with both hands, like he gives it](#scene-s32b) do Say = 3

# Scene: s32b
## Do:
- Saga = 32
- RoadDay = Day
- Trust += 4
- gain mother-spoon
- pause 1.5
- if Say == 1: say "With news," says Nico. "Bring it back with news. Good or bad. I am thirty years old and I cannot make an egg, because I am waiting for somebody to show me. I want to stop waiting."
- if Say == 2: say Nico thinks about it. "Into the cave, yes. When it is dead," he says. "But the spoon goes up before. With you. It is braver than I am. It always was." He puts it into your hand, and closes your fingers.
- if Say == 3: say Nico nods. He cannot speak. He puts the white hat back on, the wrong way around, and begins to break eggs into a pan, and you let him.
> {Love: Lucia|Daniel} stands in the door. You do not know for how long. {Love: She|He} looks at the spoon in your hand, and at {Love: her|his} brother, and for once {Love: she|he} has no joke.
>
> "He has never given it to anybody," {Love: she|he} says quietly. "Not even to me. Not for one minute."
>+ Nico gives you the spoon of their mother. It is in your bag.
## Do:
- if not Done: say Everything is ready. When Old Ben calls you a Dragon hunter, there is only one thing left to do.
- if Done: say There is only one thing left to do. The cave is open now, and it is waiting.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Stay for the eggs](#scene-bar)

# Scene: s33
## View:
- photo dragon/roof
> Tomorrow you go up. Nobody has said the word, but your things are packed, and your weapon is clean, and Old Ben has shaken your hand and has not let go for a long time.
>
> {Love: Lucia|Daniel} has closed the tavern. A paper hangs on the door: closed, go home, drink water. You sit on the roof, where it is not black, and the mountain is in front of you. There is a red light near the top.
>
> "It is at home," says {Love: Lucia|Daniel}. {Love: She|He} makes the sign in the book. "For the last time, I hope." {Love: She|He} closes the book, and gives it to you. "What do you want tonight? Say it. Tonight you get it."

## Choice:
- ["Tell me a story from the south. A long one. With a good end."](#scene-s33b) do Say = 1
- ["Nothing. Sit here with me until it gets light."](#scene-s33b) do Say = 2
- ["One dance. Up here. Without music."](#scene-s33b) do Say = 3

# Scene: s33b
## Do:
- Saga = 33
- RoadDay = Day
- Trust += 5
- Health = MaxHealth
- Fights += 3
- boon Crit 2 15
- pause 2
- if Say == 1: say {Love: She|He} tells you about a fisherman who caught the moon in his net, and did not know what to do with it, and took it home to his wife. It is a very long story. The end is good. Somewhere in the middle you fall asleep, with your head on {Love: her|his} shoulder, and {Love: she|he} tells it to the end anyway.
- if Say == 2: say You sit. {Love: Her|His} hand is in yours. The stars go around above you, slowly, the way they do when nobody looks. Once {Love: she|he} says: "I am not afraid." A little later: "That was a lie." Then it gets light.
- if Say == 3: say You dance on a roof, in the dark, without music, and you step on {Love: her|his} foot only once. "Like on the first day," says {Love: Lucia|Daniel}. "You have learned nothing." {Love: She|He} holds you very hard. "Do not learn anything. Stay like that."
> In the grey of the morning {Love: she|he} ties something around your arm. It is a ribbon from {Love: her|his} hair.
>
> "I am coming with you as far as the cave," {Love: she|he} says. "Do not say no. I promised: together or not at all. And when it breathes in, you lift that shield, or I kill you myself."
>+ You have full health, and you can fight 3 more times today.
>+ You are as ready as a person can be. For two days you hit the weak places more often: crit +15.

## Choice:
-< [Go down. It is time](#scene-square)

# Scene: s34
## View:
- photo dragon/cave
> The dragon is dead. It lies in front of its cave like a hill, and nobody is afraid of the dark behind it any more.
>
> You go in with a lamp: you, {Love: Lucia|Daniel} and Nico, who holds on to your coat. The gold is there, more than a town can count. {Love: Lucia|Daniel} walks over it as if it was sand. {Love: She|He} looks only at the walls.
>
> At the very back, behind the gold, the cave gets small. Too small for a dragon. There is a place there, dry and hidden. A blanket, grey with age. A lamp without oil. A pot. And on the wall, from the floor to as high as an arm can reach, lines. Hundreds of lines, in groups of five.

## Choice:
- [Count the lines](#scene-s34b) do Say = 1
- [Hold the lamp up, so that {Love: Lucia|Daniel} can read what is written beside them](#scene-s34b) do Say = 2
- [Step back. This belongs to the two of them](#scene-s34b) do Say = 3

# Scene: s34b
## Do:
- pause 2
- if Say == 1: say You count. Three hundred and nine lines. "Three hundred and nine days," you say. Nobody answers. Beside the lines there are words, small, cut with a stone.
- if Say == 2: say You hold the lamp as high as you can. Beside the lines there are words, small, cut with a stone. {Love: Lucia|Daniel} reads them aloud, with a finger on the wall.
- if Say == 3: say You step back into the dark, and you give them the lamp. {Love: Lucia|Daniel} reaches behind {Love: her|him} without looking, finds your sleeve, and pulls you back to the wall. "Stay," {Love: she|he} says. "I cannot read this alone."
> "Day 1. It came back early. I am behind the gold."
> "Day 12. It sleeps on the gold. I sleep on the stone. We both snore, I think."
> "Day 40. I eat what it leaves. It leaves a lot. Sheep, mostly. I miss salt."
> "Day 100. I talk to it now. It does not answer. It is still better than their father."
> "Day 200. My big one is thirteen today. I sang, very quietly."
> "Day 300. I am thin now. Thin as a child. Tomorrow I try the back door."
>
> After that there are nine more lines. Then nothing.
>
> Nico has found the crack in the rock: a black line in the wall, as wide as two hands. He holds the lamp into it. It goes on and on. There are no bones in it. At the end of it there is a little grey light, and cold air.

## Choice:
- [Go around the mountain, to the north side](#scene-s34c)

# Scene: s34c
## Do:
- Saga = 34
- RoadDay = Day
- Trust += 10
- MaxHealth += 20
- Health = MaxHealth
- Luck += 5
- news {Name}, {Love: Lucia|Daniel} and Nico went into the cave of the dragon. They did not come out with gold. They came out laughing.
> It takes you half a day to find the place where the crack comes out, on the north side, high over a valley that nobody knows. You find it because of the stone beside it.
>
> There is a fish cut into the stone. A new kind of fish: thin, very thin, and it laughs. Its head looks away from the mountain, to the north, where there are no roads. Under it are words.
>
> "Got thin. Got out. It took nine days. I cannot go home: it knows my smell, and it would follow me to them. So I go where it will not look. When it is dead, come and find me. Look for the fish."
>
> For a moment nobody breathes. Then {Love: Lucia|Daniel} sits down on the ground, just like that, and laughs, and cries, and hits the stone with the flat hand, again and again.
>
> "She got thin!" {Love: she|he} shouts over the valley. "She got thin and she got out! Fourteen years! And she never wrote!"
>
> "She cannot spell," says Nico, and wipes his whole face with the white hat. "You know that. Look at the wall. She wrote sheep with one e."
## Do:
- pause 2
- if Married: say {Love: Lucia|Daniel} takes your face in both hands. "It is dead, and she is alive, and I am married to the one who did it," {Love: she|he} says. "I do not know which of the three is the most strange." Then {Love: she|he} looks to the north. "We have a boat. Rivers go north too. One day. Not tomorrow. Tomorrow I sleep."
- if Home and not Married: say {Love: Lucia|Daniel} puts an arm around you and an arm around Nico. "My brother, and my best friend, and a fish that laughs," {Love: she|he} says. "I came to this town with one bag." Then {Love: she|he} looks to the north. "We have a boat. Rivers go north too. One day. Not tomorrow. Tomorrow I sleep."
- if not Married and not Home: say {Love: Lucia|Daniel} stands up and holds you so hard that the iron fish makes a mark on your chest. "You did that," {Love: she|he} says. "You. Do not say that it was nothing." Then {Love: she|he} looks to the north. "We have a boat. Rivers go north too. One day. Not tomorrow. Tomorrow I sleep."
- say+ You have brought the truth down from the mountain. Health +20 and luck +5, for always.
> Nico takes the spoon out of your bag, looks at it, and puts it back. "You keep it until we find her," he says. "It likes you. And I have to learn to cook without it. She will ask."

## Choice:
-< [Go home, all three, the long way](#scene-bar)

# Scene: d1
> "Do you want to learn something?" says {Love: Lucia|Daniel}. "Look at the man at the door. Do not look at his face. A face lies. Look at his shoes."
>
> The shoes are good, and very dirty. One is tied with a string.
>
> "Now tell me who he is."

## Choice:
- ["A rich man who had a bad week."](#scene-d1b) do Say = 1
- ["A poor man who stole good shoes."](#scene-d1b) do Say = 2
- ["A man who walked very far to get here."](#scene-d1b) do Say = 3

# Scene: d1b
## Do:
- Deep = 1
- Trust += 2
- Charm += 1
- pause 1.5
- if Say == 1: say "Good shoes, and no money for a new string," says {Love: Lucia|Daniel}. "Yes. He will pay for the first beer and ask if he can owe me the second." The man does exactly that. {Love: Lucia|Daniel} does not even look up.
- if Say == 2: say "Then they would not fit," says {Love: Lucia|Daniel}. "Look how he walks. They are his. But I like how you think. You think like somebody from my family."
- if Say == 3: say "The dirt is from three roads," says {Love: Lucia|Daniel}. "Red from the south, grey from the hills, black from here. Very good! Now you must only learn not to move your lips when you think."
- say+ You see more when you look at people now. Charm +1.

## Choice:
-< [Look at all the shoes in the room](#scene-bar)

# Scene: d2
> "In the south we have a word that you do not have here," says {Love: Lucia|Daniel}. "Sobremesa. It is the time after the meal, when the plates are empty and nobody stands up. You only sit, and talk, and the day waits."
>
> {Love: She|He} looks at the people in the room, who eat fast and go. "Here you eat like soldiers. I think that this is why you are all so sad."

## Choice:
- ["Then teach us. Start with me."](#scene-d2b) do Say = 1
- [Try to say the word](#scene-d2b) do Say = 2
- ["We are not sad. We are cold. It is not the same."](#scene-d2b) do Say = 3

# Scene: d2b
## Do:
- Deep = 2
- Trust += 2
- pause 1.5
- if Say == 1: Trust += 1; say {Love: She|He} takes your empty plate away and puts {Love: her|his} elbows on the bar. "Lesson one. You do not look at the door. Lesson two. You say something that is not important." You talk about clouds for an hour. It is wonderful.
- if Say == 2: say You say it. {Love: Lucia|Daniel} puts a hand over {Love: her|his} mouth. "You have just said that your grandmother is a table," {Love: she|he} says. "Say it again. It is the best thing that I have heard all week."
- if Say == 3: say "Cold," says {Love: Lucia|Daniel}. "Yes. I had forgotten that people can be cold all the time. In my first winter here I wore everything that I had, at once. Big Bob thought that I was a new, round person."
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Stay sitting. The day can wait](#scene-bar)

# Scene: d3
> It is late. {Love: Lucia|Daniel} stands at the small window behind the bar, the one that looks to the north. {Love: She|He} does that every evening at this time. You have noticed it.
>
> "You watch me," {Love: she|he} says, without turning around. "I can feel it between my shoulders. Ask, if you have to."

## Choice:
- ["What is out there?"](#scene-d3b) do Say = 1
- ["I do not have to ask. I only like to watch you."](#scene-d3b) do Say = 2
- [Stand beside {Love: her|him}, and look out too](#scene-d3b) do Say = 3

# Scene: d3b
## Do:
- Deep = 3
- Trust += 2
- pause 1.5
- if Say == 1: say "A mountain," says {Love: Lucia|Daniel}. "You may have heard of it. There is a dragon on it." {Love: She|He} turns around and smiles, and the smile is a closed door. "That is the short answer. For the long one you are not strong enough yet. And I am not either."
- if Say == 2: Trust += 1; Charm += 1; say {Love: Lucia|Daniel} turns around slowly. "That was good," {Love: she|he} says. "Did you think of that just now? It was really good." {Love: She|He} is red, and angry about it. "I hate it when they are good."
- if Say == 3: Trust += 2; say You stand there, shoulder to shoulder, and look at a black mountain with a small red light on it. "Everybody looks at it and is afraid," says {Love: Lucia|Daniel}. "I look at it, and I am waiting. It is not the same." {Love: She|He} does not say for what.
- say+ {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Go back to your glass](#scene-bar)

# Scene: d4
> "Everybody here is afraid of the dragon," says {Love: Lucia|Daniel}. "That is easy. That does not count. What are you really afraid of? The small thing. The stupid one."
>
> {Love: She|He} holds up a hand. "I say mine first, so that it is fair. Chickens. They look at you from the side."

## Choice:
- ["That one day I am old, and I have done nothing."](#scene-d4b) do Say = 1
- ["Deep water. I cannot swim."](#scene-d4b) do Say = 2
- ["That you see what I am really like, and stop pouring."](#scene-d4b) do Say = 3

# Scene: d4b
## Do:
- Deep = 4
- Trust += 3
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} is quiet. "That is not small," {Love: she|he} says. "And it is not stupid." {Love: She|He} fills your glass. "You have carried a barrel, opened a door and saved a cat. In one month. Some people here have done less in fifty years, and they sleep very well."
- if Say == 2: say "You cannot swim?" {Love: Lucia|Daniel} looks at you with real horror. "Nobody can go through life like that. One day I teach you. In warm water, where you can see your feet. That is a promise, and I do not make many."
- if Say == 3: Charm += 1; say {Love: Lucia|Daniel} looks at you for a moment. "I saw what you are like on the second day," {Love: she|he} says. "You say sorry to doors. I have not stopped pouring." {Love: She|He} fills your glass until it runs over.
- say+ It is good to say it aloud. {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Lift your glass to the chickens](#scene-bar)

# Scene: d5
> You have a new cut on your arm, and {Love: Lucia|Daniel} cleans it with the strongest thing in the house. It burns.
>
> "Do not cry. Look at this." {Love: She|He} pulls up a sleeve. A long white line goes from the hand to the elbow. "A window, at night, in a town with very good glass. I was eleven. I did not cry either." {Love: She|He} thinks. "That is not true. I cried like a baby."

## Choice:
- [Show {Love: her|him} your best one](#scene-d5b) do Say = 1
- ["Who cleaned that one for you?"](#scene-d5b) do Say = 2
- ["Eleven! What was behind the window?"](#scene-d5b) do Say = 3

# Scene: d5b
## Do:
- Deep = 5
- Trust += 2
- pause 1.5
- if Say == 1: say You show the one on your leg, from the boar. {Love: Lucia|Daniel} looks at it like a doctor. "Not bad. Mine is longer." You show the one on your back. "Fine. That one wins." You compare for an hour. The whole bar joins in. Big Bob wins, with something that he will not explain.
- if Say == 2: Trust += 2; say "My mother," says {Love: Lucia|Daniel}. "With the strongest thing in the house, like this. She said: a cut that burns is a cut that heals." {Love: She|He} ties the cloth around your arm, and it is a very good knot. "I had forgotten that. Until just now."
- if Say == 3: say "A cake," says {Love: Lucia|Daniel}. "It was the birthday of Nico, and we had no money. It was a very small cake." {Love: She|He} smiles at the white line. "It is the only thing that I ever stole and am still proud of."
- Health = MaxHealth
- say+ {Love: Lucia|Daniel} has cleaned all your cuts. You have full health.

## Choice:
-< [Pull your sleeve down again](#scene-bar)

# Scene: d6
> "Give me your hand," says {Love: Lucia|Daniel}. "No, the other one. The one that you fight with."
>
> {Love: She|He} turns it over and looks at the inside, like somebody who reads a letter. "People with soft hands tell me that they are heroes. People with hands like this say nothing, and pay." {Love: She|He} goes over a hard place with the thumb. "This is new. This was not there when you came."

## Choice:
- ["You know my hands?"](#scene-d6b) do Say = 1
- [Turn {Love: her|his} hand over, and read it too](#scene-d6b) do Say = 2
- ["It is from the sword. Old Ben says that I hold it like a broom."](#scene-d6b) do Say = 3

# Scene: d6b
## Do:
- Deep = 6
- Trust += 3
- pause 1.5
- if Say == 1: say "I know the hands of everybody," says {Love: Lucia|Daniel}, a little too fast. "It is my job. I see them all day, on the bar." {Love: She|He} still has not let go of yours. You both look at that. Then {Love: she|he} lets go, and has to find a glass to clean.
- if Say == 2: Charm += 1; say You look at {Love: her|his} hand. Long fingers. A burn from the kitchen. A hard place on the first finger, where a hair pin sits. "A thief who works," you say. "That is rare." {Love: Lucia|Daniel} pulls the hand away, and laughs. "Do not tell anybody. It is bad for both of my names."
- if Say == 3: Attack += 1; say "Show me," says {Love: Lucia|Daniel}. You take the broom from the corner. {Love: She|He} walks around you. "He is right. But it is not the hand. It is the foot. You stand as if you wanted to say sorry." {Love: She|He} kicks your left foot back. "There. Now you look like somebody."
- if Say == 3: say+ You stand better now. Attack +1, for always.
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Look at your hand for a while](#scene-bar)

# Scene: d7
> {Love: Lucia|Daniel} writes something on a bill, with the tongue between the teeth. When {Love: she|he} sees you, {Love: she|he} puts an arm over it.
>
> "It is nothing. It is a letter. I write one every week, and I do not send it. I do not know where to send it." {Love: She|He} takes the arm away. "It is to Nico. I tell him what happened. This week it says: the new one fell over the cat again."

## Choice:
- ["Read one to me."](#scene-d7b) do Say = 1
- ["What do you write about me?"](#scene-d7b) do Say = 2
- ["Keep them. One day you give him the whole box."](#scene-d7b) do Say = 3

# Scene: d7b
## Do:
- Deep = 7
- Trust += 3
- pause 1.5
- if Say == 1: say {Love: She|He} takes one out of a box under the bar. "Dear big ears. It rained. Big Bob sat on a chair and it is not a chair any more. I miss your singing, and I never thought that I would write that. The egg woman asked about you. I told her that you are a doctor now." {Love: She|He} folds it. "They are all like that. Small things. He likes small things."
- if Say == 2: Charm += 1; say "Nothing," says {Love: Lucia|Daniel}. You wait. "A little," {Love: she|he} says. You wait. "There is one letter that is only about you, and I have burned it, so do not ask." You do not ask. It is the hardest thing that you have done all week.
- if Say == 3: say "A whole box of rain, and Big Bob, and broken chairs," says {Love: Lucia|Daniel}. "He will read it for a week, and laugh in all the wrong places." {Love: She|He} closes the box, carefully. "Yes. I keep them."
- say+ {Love: Lucia|Daniel} trusts you more now.

## Choice:
-< [Give {Love: her|him} a new pencil](#scene-bar)

# Scene: d8
> A storm takes the lamps out, and for a moment the tavern is black. When the first candle burns again, you see that {Love: Lucia|Daniel} has not moved. {Love: She|He} stands with one hand on the bar and the lips move.
>
> "Forty one. Forty two." {Love: She|He} sees you. "I count when it is dark. I told you: I like numbers."

## Choice:
- [Count with {Love: her|him}, aloud](#scene-d8b) do Say = 1
- ["Who taught you that?"](#scene-d8b) do Say = 2
- [Light all the candles in the house](#scene-d8b) do Say = 3

# Scene: d8b
## Do:
- Deep = 8
- Trust += 3
- pause 1.5
- if Say == 1: say "Forty three," you say. "Forty four," says {Love: Lucia|Daniel}. You count to two hundred together, in the half dark, while the storm goes over the roof. At two hundred {Love: she|he} breathes out. "Nobody has ever counted with me. They always said: stop that."
- if Say == 2: say "My mother," says {Love: Lucia|Daniel}. "When we had to wait in the dark somewhere, and be quiet. She said: fear cannot count. If you count, it goes and looks for somebody else." {Love: She|He} smiles a little. "It does not go. But it gets bored."
- if Say == 3: say You go around with a burning stick, and you light everything: forty candles, the big lamp, the fire. The room is as bright as a church at Easter. "The boss will kill you," says {Love: Lucia|Daniel}. "That is a month of candles." {Love: She|He} looks around, at all the light. "Thank you."
- MaxHealth += 3
- Health += 3
- say+ Now you know what to do when you are afraid: count. Health +3, for always.

## Choice:
-< [Wait until the storm is over](#scene-bar)

# Scene: d9
> {Love: Lucia|Daniel} sings while {Love: she|he} cleans the tables. It is a slow song, in the language of the south. You have heard it before, on other evenings. It is always the same one.
>
> When {Love: she|he} sees that you listen, {Love: she|he} stops.

## Choice:
- ["Do not stop. What is it about?"](#scene-d9b) do Say = 1
- [Hum the first line. You know it by now](#scene-d9b) do Say = 2
- ["Your mother sang that."](#scene-d9b) do Say = 3

# Scene: d9b
## Do:
- Deep = 9
- Trust += 3
- pause 1.5
- if Say == 1: say "A fish who wants to see the land," says {Love: Lucia|Daniel}. "Everybody tells him: you will die up there. He goes anyway. In the last verse he comes back, and tells the others what a tree is." {Love: She|He} takes the cloth again. "When I was small I thought that it was a happy song. Then I thought that it was sad. Now I do not know again."
- if Say == 2: Trust += 2; say You hum it. You have the second note wrong. {Love: Lucia|Daniel} stands very still. "Nobody in the north knows that song," {Love: she|he} says. "Only you. Because you sit here every evening, with your big ears." {Love: She|He} sings the second line, and you hum it after {Love: her|him}, until you have it.
- if Say == 3: say "Every night," says {Love: Lucia|Daniel}. "And on the last night too. I was angry with her, because she was going away, and I did not sing with her." {Love: She|He} rubs at a place on the table that is already clean. "It is a small thing. I think about it once a day."
- say+ {Love: Lucia|Daniel} trusts you with a song.

## Choice:
-< [Help with the tables](#scene-bar)

# Scene: d10
> "I want to ask you something, and you must not be kind," says {Love: Lucia|Daniel}. "You are always kind. Tonight I want the truth."
>
> {Love: She|He} puts both hands flat on the bar. "If you go up one day, and you find her. And she is bones. What do you tell me?"

## Choice:
- ["The truth. At once. Before I take my boots off."](#scene-d10b) do Say = 1
- ["I bring her down. Whatever is left. You should not have to go up for that."](#scene-d10b) do Say = 2
- ["I do not know. I only know that I would not lie to you."](#scene-d10b) do Say = 3

# Scene: d10b
## Do:
- Deep = 10
- Trust += 4
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} nods, slowly. "Good. I have lived for fourteen years with: maybe. I can live with: no. I cannot live with one more maybe from somebody that I like."
- if Say == 2: say {Love: Lucia|Daniel} looks at {Love: her|his} hands. "You would carry bones down a mountain for me," {Love: she|he} says. It is not a question. "I asked for the truth, and I got something that is worse. Now I have to like you even more. I had not planned that."
- if Say == 3: say "That is the first time that you say: I do not know," says {Love: Lucia|Daniel}. "Everybody always knows. The hunters all know exactly how they will kill it." {Love: She|He} breathes out. "I believe you more than all of them together."
- Defense += 1
- say+ You have looked at the worst that can happen, together. It is smaller now. Defense +1, for always.

## Choice:
-< [Stay a little longer](#scene-bar)

# Scene: d11
> Nico sits down next to you. He has a serious face, and egg on the chin.
>
> "My {Love: sister|brother} is in the kitchen," he says. "So I have two minutes. I am the man of the family. That is a joke, but I am." He looks at you with small, clever eyes. "What do you want from {Love: her|him}?"

## Choice:
- ["Nothing. I only want {Love: her|him} to be there when I come in."](#scene-d11b) do Say = 1
- ["Everything. But I can wait."](#scene-d11b) do Say = 2
- ["Ask {Love: her|him} what {Love: she|he} wants from me. I would like to know it too."](#scene-d11b) do Say = 3

# Scene: d11b
## Do:
- Deep = 11
- Trust += 3
- pause 1.5
- if Say == 1: say Nico looks at you for a long time. "That is the right answer," he says. "I do not know if it is true. But somebody who can say it like that is at least not stupid."
- if Say == 2: Charm += 1; say "Everything," says Nico. "At least you are honest." He takes an egg out of his pocket and gives it to you. It is warm. You do not ask. "That is how we say welcome in my family."
- if Say == 3: say Nico laughs so loudly that people turn around. "{Love: She|He} does not know it either!" he says. "I have asked. {Love: She|He} threw a pan at me. That is how I know that it is serious."
> {Love: Lucia|Daniel} comes out of the kitchen. "What did he ask you?" "Nothing," you both say. {Love: She|He} looks from one to the other. "I do not like it when you two are friends," {Love: she|he} says. It is not true, and everybody knows it.
>+ Nico likes you. That counts for something in this family.

## Choice:
-< [Eat the egg. It is polite](#scene-bar)

# Scene: d12
> "Old Ben wants something from me," says {Love: Lucia|Daniel}. "He comes every evening now, sits in the corner, drinks one tea, and looks at me. Then he goes."
>
> You look. The old man sits there with his cup. When he sees you both looking, he looks into the cup.

## Choice:
- ["He looks at you and sees somebody else."](#scene-d12b) do Say = 1
- ["Bring him his tea yourself tonight. And sit down."](#scene-d12b) do Say = 2
- ["He is checking if the pupil of his pupil eats enough."](#scene-d12b) do Say = 3

# Scene: d12b
## Do:
- Deep = 12
- Trust += 3
- pause 1.5
- if Say == 1: say "I know," says {Love: Lucia|Daniel}. "Yesterday he looked at me and said her name. He did not notice it." {Love: She|He} looks over to the corner, and {Love: her|his} face gets softer. "I did not tell him. I answered."
- if Say == 2: say {Love: She|He} does it. You watch from the bar. They sit there for an hour, the old man and {Love: Lucia|Daniel}, and you cannot hear a word. When {Love: she|he} comes back, {Love: she|he} has a small knife in the hand, with a handle of bone. "It was hers," {Love: she|he} says. "She forgot it at the school. He kept it sharp for fourteen years."
- if Say == 3: say {Love: Lucia|Daniel} laughs. Then {Love: she|he} takes a plate, puts the biggest piece of cake on it, and carries it to the corner. Old Ben looks at the cake, and at {Love: her|him}, and eats it all, with tears in his eyes. He never eats cake. Everybody knows that.
- Experience += 50 * Level
- say+ You begin to understand the old man. Experience +{50 * Level}.

## Choice:
-< [Lift your glass to the corner](#scene-bar)

# Scene: d13
> {Love: Lucia|Daniel} has put two chairs behind each other on the floor of the tavern, and a broom between them. {Love: She|He} sits on the back chair and holds the broom.
>
> "This is the boat," {Love: she|he} says, very serious. "Sit in front. A boat has one captain, and we have to know who it is before we are on the water. On the water it is too late. People have drowned over this question."

## Choice:
- ["You are the captain. I pull the ropes."](#scene-d13b) do Say = 1
- ["I am the captain. It is my name, after all."](#scene-d13b) do Say = 2
- ["We take turns. Even days and odd days."](#scene-d13b) do Say = 3

# Scene: d13b
## Do:
- Deep = 13
- Trust += 3
- pause 1.5
- if Say == 1: say "Correct," says {Love: Lucia|Daniel}. "That was a test. You have passed." Then {Love: she|he} shouts orders for half an hour, and you pull ropes that are not there. Big Bob comes in, looks at it, and sits down in the middle of the boat without a word. "Passenger," he says.
- if Say == 2: say "Captain of what?" says {Love: Lucia|Daniel}. "Of a chair?" You say: turn left. {Love: She|He} turns right. You say: turn left! {Love: She|He} turns right, and smiles. "The first thing a captain learns," {Love: she|he} says, "is who really holds the broom."
- if Say == 3: say {Love: Lucia|Daniel} thinks about it. "And on the day when there is a storm?" You think too. "Then the one who is less afraid," you say. {Love: She|He} is quiet. "That is a very good rule," {Love: she|he} says. "We write it on the boat. Under the name."
- Luck += 1
- say+ You know now how to share a boat. Luck +1, for always.

## Choice:
-< [Put the chairs back](#scene-bar)

# Scene: d14
> "At the sea you stood in the water up to the knees and did not go further," says {Love: Lucia|Daniel}. "I saw it. Today you learn to swim."
>
> There is a pond behind the mill, deep and green. {Love: Lucia|Daniel} stands in it up to the neck, and holds out both arms. "Come. I hold you. I have never dropped anybody. That is not true, but they were not friends."

## Choice:
- [Jump in. If you think, you will not do it](#scene-d14b) do Say = 1
- [Go in slowly, one step after the other](#scene-d14b) do Say = 2
- ["Tell me first how deep it is. The truth."](#scene-d14b) do Say = 3

# Scene: d14b
## Do:
- Deep = 14
- Trust += 4
- MaxHealth += 6
- Health += 6
- pause 1.5
- if Say == 1: say You jump. The water closes over your head, green and cold, and for a moment there is nothing under you. Then two arms take you and pull you up. "I have you," says {Love: Lucia|Daniel}. "Breathe. No, with the mouth over the water. There."
- if Say == 2: say One step. Another one. The water is at your chest, at your neck. Then the ground is gone, and a hand is under your back. "Lie down on it," says {Love: Lucia|Daniel}. "Like on a bed. The water wants to carry you. You only have to let it."
- if Say == 3: say "Three men deep," says {Love: Lucia|Daniel}. You go white. "You asked for the truth. And here is another one: I will not let go of you before you say so." You go in. {Love: She|He} does not let go.
> It takes all afternoon. You drink half of the pond. But in the evening you swim across it, alone, like a dog, and {Love: Lucia|Daniel} swims beside you and does not say one funny thing the whole way.
>+ You can swim! You are stronger, and one fear is gone. Health +6, for always.

## Choice:
-< [Lie in the grass until you are dry](#scene-bar)

# Scene: d15
> You come in after a hard fight, and your hands still shake. {Love: Lucia|Daniel} sees it. {Love: She|He} does not say anything. {Love: She|He} puts a piece of bread in front of you, and a knife, and an onion.
>
> "Cut," {Love: she|he} says. "Small pieces. Before a job my hands did that too, every time. Hands want work. If you give them none, they make their own."

## Choice:
- [Cut the onion, very small](#scene-d15b) do Say = 1
- ["You? Your hands never shake."](#scene-d15b) do Say = 2
- ["What do you do with the fear now, when I go out?"](#scene-d15b) do Say = 3

# Scene: d15b
## Do:
- Deep = 15
- Trust += 3
- pause 1.5
- if Say == 1: say You cut. It is hard at first. Then the pieces get smaller, and your breath gets longer, and when the onion is finished, your hands are your hands again. You cry a little. It is the onion. Nobody asks.
- if Say == 2: say "They shake before," says {Love: Lucia|Daniel}. "Never during. During, I am as cold as a fish. And after, I eat for three." {Love: She|He} shows you a hand, flat in the air. It is as still as a table. "It is not a gift. It is practice. You are getting there."
- if Say == 3: Trust += 2; say {Love: Lucia|Daniel} points behind {Love: her|him}. On the shelf stand forty glasses, and every one of them shines like a star. "I clean," {Love: she|he} says. "Since you go into the deep forest, this is the cleanest house in the north. The boss thinks that I have found God."
- Defense += 1
- say+ You know what to do with your hands now, before and after. Defense +1, for always.

## Choice:
-< [Eat the bread with the onion](#scene-bar)

# Scene: d16
> Big Bob sits at the bar in his good shirt. He has washed his hair. He has a paper in front of him, and it is empty.
>
> "He is in love with the daughter of the baker," says {Love: Lucia|Daniel} into your ear. "For three years. Today he writes to her. He has been sitting there since noon." {Love: She|He} pushes you forward. "Help him. I have tried. I am not good at slow things."

## Choice:
- ["Write what you see when she comes in."](#scene-d16b) do Say = 1
- ["Do not write. Go there, and buy a bread."](#scene-d16b) do Say = 2
- ["Write only one line: I can carry anything for you."](#scene-d16b) do Say = 3

# Scene: d16b
## Do:
- Deep = 16
- Trust += 2
- Charm += 2
- pause 1.5
- if Say == 1: say Big Bob thinks for a very long time. Then he writes, with his tongue out: "When you come in, it is as if somebody opened a window." He looks up, afraid. {Love: Lucia|Daniel} has both hands on {Love: her|his} heart. "Robert," {Love: she|he} says. "Where did you have that?"
- if Say == 2: say Big Bob gets up. He goes out. Through the window you see him cross the square like a man who goes to war. He comes back with eleven breads. "She asked how many," he says. "I did not know what to say." But he smiles like the sun.
- if Say == 3: say Big Bob writes it. It takes four papers, because he presses too hard. {Love: Lucia|Daniel} carries the letter over the square. {Love: She|He} comes back with an answer. It has only one line too: "Then come on Sunday and carry the flour."
- news Big Bob was seen in the bakery, in his good shirt. He carried flour, and sang.
- say+ You have helped a friend with the hardest fight there is. Charm +2.

## Choice:
-< [Drink to Robert](#scene-bar)

# Scene: d17
> "What is home?" asks {Love: Lucia|Daniel}. {Love: She|He} is cutting bread and does not look at you. "I am asking for a reason. I have lived in eleven towns. In every one of them I had the bag under the bed."
>
> {Love: She|He} puts the knife down. "Last week I looked for the bag, and I did not find it. I had put it up under the roof. I do not remember when."

## Choice:
- ["Home is where nobody asks why you are there."](#scene-d17b) do Say = 1
- ["Home is where somebody notices when you are late."](#scene-d17b) do Say = 2
- ["Home is where your bag is under the roof."](#scene-d17b) do Say = 3

# Scene: d17b
## Do:
- Deep = 17
- Trust += 4
- pause 1.5
- if Say == 1: say "Then this is it," says {Love: Lucia|Daniel}. "Big Bob never asked. The boss never asked. Even the cat never asked, and she asks everybody." {Love: She|He} looks at you. "You asked. But you waited a year with it. That is allowed."
- if Say == 2: say {Love: Lucia|Daniel} is quiet. "You are late very often," {Love: she|he} says. "I notice it every time. I look at the door, and I am angry, and then you come in and I am not." {Love: She|He} takes the knife again. "So it is my home, and it is your fault."
- if Say == 3: say {Love: Lucia|Daniel} laughs. "You only say back what I say!" Then {Love: she|he} stops laughing. "No. You say it back so that I hear it." {Love: She|He} cuts the bread, very straight. "The bag stays up there. I have decided it just now."
- MaxHealth += 5
- Health += 5
- say+ It is good to belong somewhere. Health +5, for always.

## Choice:
-< [Take a piece of bread](#scene-bar)

# Scene: d18
> {Love: Lucia|Daniel} unrolls a paper on the bar. You know it. It is the list of things that are wrong with you. It still reaches the floor.
>
> "I have worked on it," {Love: she|he} says. {Love: She|He} turns it around. On the back there was one line: always comes back. Now there are more. "I read, you listen. No talking."
>
> "Carries barrels. Says please to cats. Does not ask when I count. Cannot sing, and sings. Was afraid on the roof, and went up."

## Choice:
- [Listen to the end, and say nothing](#scene-d18b) do Say = 1
- ["You forgot: good looking."](#scene-d18b) do Say = 2
- [Take the pencil, and write one more line yourself](#scene-d18b) do Say = 3

# Scene: d18b
## Do:
- Deep = 18
- Trust += 4
- pause 1.5
- if Say == 1: say {Love: She|He} reads to the end. There are twenty two lines. The last one is very short, and {Love: she|he} does not read it aloud. {Love: She|He} only holds the paper so that you can see it. You read it. Then you have to look at the ceiling for a while.
- if Say == 2: say "That is on the front side," says {Love: Lucia|Daniel}. "Number four. Is much too sure about that face." {Love: She|He} looks at you over the paper. "Number five. Has reason to be." {Love: She|He} rolls the paper up, very fast.
- if Say == 3: say You write: is on a list. {Love: Lucia|Daniel} reads it, and has to sit down, because {Love: she|he} laughs so much. Then {Love: she|he} takes the pencil and writes under it: and knows it. "Now it is complete," {Love: she|he} says. "I hang it up in the kitchen."
- Attack += 2
- say+ You walk out of there ten feet tall again. Attack +2, for always.

## Choice:
-< [Ask for a copy](#scene-bar)

# Scene: d19
> "I have to say something, and you will not like it," you begin. "If I do not come back from the mountain..."
>
> A wet cloth hits you in the face. "No," says {Love: Lucia|Daniel}.
>
> "I only want to say where my gold..."
>
> "No. I do not hear it. Four hundred people have said that sentence in this house, and then they went up, and it was true." {Love: Her|His} eyes are very bright. "You say something else. Now. Something with after in it."

## Choice:
- ["After the dragon, I want to sleep for a week. In a bed. Without boots."](#scene-d19b) do Say = 1
- ["After the dragon, you show me the south. All of it."](#scene-d19b) do Say = 2
- ["After the dragon, I come in through that door, and you say: you are late."](#scene-d19b) do Say = 3

# Scene: d19b
## Do:
- Deep = 19
- Trust += 4
- pause 1.5
- if Say == 1: say "Without boots," says {Love: Lucia|Daniel}. "A dream. I have never seen you without boots. I am not sure that you have feet." {Love: She|He} breathes again. "A week. I bring you soup. You are not allowed to die in that week either."
- if Say == 2: say "All of it takes a year," says {Love: Lucia|Daniel}. "The red towns, and the islands, and the market where they sell birds that can swear." {Love: She|He} counts on the fingers. "A year and a half, with the birds. Good. Then you cannot die before. I have you in my book."
- if Say == 3: say {Love: Lucia|Daniel} turns around, and does something with the glasses for a moment. "You are late," {Love: she|he} says to the wall, to try it. {Love: Her|His} voice is not right. "I have to practise that. Come back, so that I can say it properly."
- Luck += 2
- say+ You have a plan for the day after. People with a plan are harder to kill. Luck +2, for always.

## Choice:
-< [Give the cloth back](#scene-bar)

# Scene: d20
> It is the quiet hour, before the evening guests come. {Love: Lucia|Daniel} sits on the bar with {Love: her|his} legs crossed, and the Boss sleeps between you.
>
> "A game," {Love: she|he} says. "The day after. The dragon is dead, and you wake up. What is the very first thing that you do? Not the big things. The first small thing."

## Choice:
- ["I count my arms and legs."](#scene-d20b) do Say = 1
- ["I look if you are there."](#scene-d20b) do Say = 2
- ["I go to Old Ben, and tell him that he can stop waiting at the gate."](#scene-d20b) do Say = 3

# Scene: d20b
## Do:
- Deep = 20
- Trust += 3
- pause 1.5
- if Say == 1: say "Four," says {Love: Lucia|Daniel}. "I want to hear four. With three I will still take you, but you get no more barrels to carry."
- if Say == 2: Trust += 2; say {Love: Lucia|Daniel} looks down at the cat. "I will be there," {Love: she|he} says. "I will have been there all night, on a chair, and I will say that I only just came in. Do not believe me."
- if Say == 3: say {Love: Lucia|Daniel} says nothing for a while. "He still goes there," {Love: she|he} says. "Every year, on the same night. He thinks that nobody knows." {Love: She|He} touches your arm. "Yes. Do that first. Before you come to me. I can wait one hour. He has waited longer."
> "And you?" you ask. "What is your first small thing?"
>
> {Love: Lucia|Daniel} thinks. "I pour the green one into the river," {Love: she|he} says. "All of it. I have kept it only so that the days are not all the same. After that, they will not be."
>+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Scratch the Boss](#scene-bar)

# Scene: d21
> "You know a lot about me," says {Love: Lucia|Daniel}. "My brother. My mother. The horse. But there are small things that nobody knows. I give you three tonight. You choose which kind."

## Choice:
- ["Three things that you are ashamed of."](#scene-d21b) do Say = 1
- ["Three things that you are proud of."](#scene-d21b) do Say = 2
- ["Three things about me that you never said."](#scene-d21b) do Say = 3

# Scene: d21b
## Do:
- Deep = 21
- Trust += 4
- pause 1.5
- if Say == 1: say "One. I cannot read fast. I move my lips, and I hide behind the bills. Two. I once stole the hat of a blind man, and I brought it back, and he had not noticed, and that made it worse. Three. On your first day I had a bet with Big Bob that you would be dead in a week." {Love: She|He} looks at the bar. "I lost four gold. I have never been so glad to lose."
- if Say == 2: say "One. No lock has ever beaten me, only doors without one. Two. I have never taken from somebody who had less than me. Three." {Love: She|He} stops. "Three. I stayed. Here. For the first time. I am more proud of that than of all the doors."
- if Say == 3 and not Done: say "One. When you come in, I see it in the faces of the others before I see you, because they look at me. Two. I keep your chair free also when you are not in town. I tell people that it is broken. Three." {Love: She|He} takes a breath. "Three is for after the dragon. I do not say it before. It is bad luck."
- if Say == 3 and Done: say "One. When you come in, I see it in the faces of the others before I see you, because they look at me. Two. I keep your chair free also when you are not in town. I tell people that it is broken. Three." {Love: She|He} takes a breath. "Three I said on the night when you came down from the mountain. You were asleep. I say it again when I am brave enough."
- Charm += 1
- say+ {Love: Lucia|Daniel} has no more secrets from you. Almost none.

## Choice:
-< [Tell three of your own](#scene-bar)

# Scene: d22
> The tavern is empty. The chairs stand on the tables. {Love: Lucia|Daniel} turns the big key in the door, and then {Love: she|he} does not come back to the bar. {Love: She|He} stays at the door, with the back to you.
>
> "I am going to say something, and then we do not talk about it," {Love: she|he} says. "When I came here I had a bag, and a horse, and a plan to use the next strong fool who came through that door."
>
> "You came through that door. I am sorry for the plan. I am not sorry for the door."

## Choice:
- ["I knew about the plan. I liked the plan."](#scene-d22b) do Say = 1
- ["Thank you for telling me."](#scene-d22b) do Say = 2
- [Go to the door, and stand beside {Love: her|him}](#scene-d22b) do Say = 3

# Scene: d22b
## Do:
- Deep = 22
- Trust += 5
- pause 1.5
- if Say == 1: say {Love: Lucia|Daniel} turns around. "You knew?" You knew since the grey man, and the fish. "And you carried my barrels anyway," {Love: she|he} says. "Then I was not the one who used somebody. I was the one who was found." {Love: She|He} shakes {Love: her|his} head. "I have to think about that. I do not like it, and I like it very much."
- if Say == 2: say "Do not thank me," says {Love: Lucia|Daniel}. "Thieves do not get thanked. It is new for me, and I do not know where to put my hands." {Love: She|He} puts them into the pockets. Then {Love: she|he} takes them out again, and one of them finds yours.
- if Say == 3: say You stand there together, in front of a closed door, in an empty room. Neither of you says anything. It is the same door that you came through as a Beginner, with a wooden sword and big plans. {Love: She|He} leans against you, a little. That is all. That is everything.
- MaxHealth += 10
- Health = MaxHealth
- Luck += 2
- say+ There is nothing left unsaid between you. Health +10 and luck +2, for always.

## Choice:
-< [Take the chairs down for tomorrow](#scene-bar)

# Scene: evening
## Do:
- settled = Married or Home
- Eve = Eve % (30 + 30 * settled) + 1
- if settled: Health = MaxHealth; Fights += 2
- if Eve == 1: say After closing time {Love: Lucia|Daniel} puts two chairs in front of the fire. One is for {Love: her|his} feet. The other one is for yours.
- if Eve == 2: say {Love: Lucia|Daniel} teaches you a card trick. Now you know how you lost all those games.
- if Eve == 3: say You dry glasses together. {Love: She|He} washes, you dry. After an hour you see that {Love: she|he} gives you the same glass again and again.
- if Eve == 4: say {Love: Lucia|Daniel} shows you how to walk through a room without a sound. You try it. The Boss opens one eye, and closes it again. That is her opinion.
- if Eve == 5: say You play who can keep a straight face. {Love: Lucia|Daniel} says the word potato. You lose.
- if Eve == 6: say It rains on the roof. You both listen to it, and nobody has to say anything. That is rare, with {Love: Lucia|Daniel}.
- if Eve == 7: say {Love: Lucia|Daniel} tells you what every guest of this evening is hiding. {Love: She|He} is right about the baker. You did not want to know that.
- if Eve == 8: say You count the money of the day together. It is three coins short. {Love: Lucia|Daniel} looks at the Boss. The Boss looks at the wall.
- if Eve == 9: say {Love: Lucia|Daniel} cuts your hair with the big kitchen knife. "Do not move," {Love: she|he} says. You have never been so still in a fight.
- if Eve == 10: say You teach {Love: Lucia|Daniel} a song from your village. {Love: She|He} changes the words. The new words are much worse, and much better.
- if Eve == 11: say Big Bob has fallen asleep on the bar. You and {Love: Lucia|Daniel} build a tower of forty glasses on his back. He does not move until morning. Neither does the tower.
- if Eve == 12: say {Love: Lucia|Daniel} reads your future from the foam in your glass. "I see a long life," {Love: she|he} says. "And a bill that is not paid."
- if Eve == 13: say You show {Love: Lucia|Daniel} what Old Ben taught you today. {Love: She|He} does it better at the second try. You do not tell Old Ben.
- if Eve == 14: say There is one piece of cake left. You cut it, and {Love: she|he} chooses. That is the law of the south. {Love: She|He} takes both halves. That is also the law of the south.
- if Eve == 15: say {Love: Lucia|Daniel} makes shadow animals on the wall with the hands. The rabbit is very good. The dragon is so good that Big Bob goes home.
- if Eve == 16: say You sit on the back stairs and watch the stars. {Love: Lucia|Daniel} knows other names for them than you do. In the south the Big Bear is a cooking pot.
- if Eve == 17: say {Love: Lucia|Daniel} sews the hole in your coat. "A needle is only a very small sword," {Love: she|he} says. The seam is perfect. There is now also a secret pocket.
- if Eve == 18: say You try to teach the Boss to give a paw. After an hour you give her a paw. She seems pleased with your progress.
- if Eve == 19: say {Love: Lucia|Daniel} asks what you were like as a child. You tell it. {Love: She|He} laughs at the part with the goat for a very long time.
- if Eve == 20: say A guest has left a book. You read it to each other, one page each. It is about cows. It is the fourth best evening of the month.
- if Eve == 21: say {Love: Lucia|Daniel} shows you the knot that cannot be opened. Then {Love: she|he} opens it. "Everything can be opened," {Love: she|he} says. "That is the first rule."
- if Eve == 22: say You both put your feet in one bucket of hot water. There is not enough room. Nobody takes the feet out.
- if Eve == 23: say {Love: Lucia|Daniel} draws a moustache on the picture of the mayor that hangs over the door. You hold the chair. It is important to do things together.
- if Eve == 24: say You play dice for who has to carry out the dirty water. {Love: Lucia|Daniel} wins nine times. On the tenth time you look at the dice. They have a six on every side.
- if Eve == 25: say The fire burns down, and {Love: Lucia|Daniel} tells you about a town where the houses stand in the sea, on legs. You do not know if it is true. You want to see it.
- if Eve == 26: say {Love: Lucia|Daniel} tries on your helmet. It is too big, and it comes down to the nose. "How do you see anything in this?" {Love: she|he} asks, and walks into the door.
- if Eve == 27: say You write your names into the wet window with a finger, and watch them run down. Yours runs faster. "Of course," says {Love: Lucia|Daniel}. "Always in a hurry."
- if Eve == 28: say {Love: Lucia|Daniel} is too tired to talk. {Love: She|He} puts the head on the bar, next to your hand, and sleeps for ten minutes. You do not move the hand.
- if Eve == 29: say You play hide and seek in the empty tavern, like children. You find {Love: Lucia|Daniel} after one hour, in a barrel. {Love: She|He} is asleep.
- if Eve == 30: say {Love: Lucia|Daniel} gives you the last glass of the evening. "This one is not on the bill," {Love: she|he} says. It never is. You have looked.
- if Eve == 31: say You cook together. The soup is terrible. You eat all of it.
- if Eve == 32: say You dance in the kitchen, without music.
- if Eve == 33: say You look at the sea on an old map, and plan the first trip with the boat.
- if Eve == 34: say You both fall asleep by the fire. The best evening of the week.
- if Eve == 35: say {Love: Lucia|Daniel} has put your boots in front of the door. Again. You bring them in. Again. It is a kind of talking.
- if Eve == 36: say You lie awake and listen to {Love: Lucia|Daniel} breathe. Old Ben was right: it is easier to be brave when there is something to come home to.
- if Eve == 37: say The Boss sleeps in the middle of the bed. You each have the width of a hand at the side. Nobody dares to move her.
- if Eve == 38: say You hang a shelf together. It is not straight. {Love: Lucia|Daniel} says that the house is not straight, and that the shelf is the only honest thing in it.
- if Eve == 39: say {Love: Lucia|Daniel} finds a grey hair on your head, and is very happy about it. "Mine," {Love: she|he} says. "I made that."
- if Eve == 40: say You eat bread and cheese at the window, with the legs out, and throw the hard ends to the dogs in the street.
- if Eve == 41: say {Love: Lucia|Daniel} reads the letters of Nico aloud, in his voice. It is cruel, and it is exactly right.
- if Eve == 42: say You wake up in the night, and {Love: Lucia|Daniel} is at the window, looking north. You stand next to {Love: her|him} for a while. Then you both go back to sleep.
- if Eve == 43: say You wash the Boss. It takes two people, three towels and a lot of blood. She does not speak to you for the rest of the day.
- if Eve == 44: say {Love: Lucia|Daniel} cleans your weapon, and you clean the bar. Then you look at each other, and change back. Nobody does it right.
- if Eve == 45: say There is a mouse in the room. You are a dragon hunter. {Love: Lucia|Daniel} is the best thief of the south. You both stand on the bed until the Boss comes.
- if Eve == 46: say You have the same dream in the same night: the boat, and a wind from the south. Or you say so, both of you, in the morning.
- if Eve == 47: say {Love: Lucia|Daniel} teaches you to make coffee as in the south: black, sweet, and with something in it that is not coffee. You do not sleep. You talk until morning.
- if Eve == 48: say You paint the door of your room blue. And your hands. And a part of the Boss, who walks through the house and leaves small blue feet everywhere.
- if Eve == 49: say {Love: Lucia|Daniel} is ill, and a terrible patient. You bring tea, soup, a second blanket, and news from the bar. On the third day {Love: she|he} says thank you. You write the date on the wall.
- if Eve == 50: say You are ill, and {Love: Lucia|Daniel} is a terrible nurse. {Love: She|He} brings you the green one. You are well again the next day, out of fear.
- if Eve == 51: say You find the first present that you ever gave {Love: her|him}, in a box, dry and flat. {Love: She|He} takes the box out of your hand. "That is private," {Love: she|he} says.
- if Eve == 52: say You argue about who snores. The Boss leaves the room. You both know what that means.
- if Eve == 53: say {Love: Lucia|Daniel} tries to teach you the language of the south. Today: the words for I, you, and bread. Everything else, {Love: she|he} says, comes from those three.
- if Eve == 54: say You sit on the stairs and listen to the tavern under you: the voices, the glasses, Big Bob who sings. "Our house," says {Love: Lucia|Daniel}. It still sounds new.
- if Eve == 55: say {Love: Lucia|Daniel} counts your scars, and gives each one a name. The big one on the back is called Tuesday.
- if Eve == 56: say You bake a bread. It is flat, and black on one side. You bring it to the baker, to make him laugh. He cries. He says that it is the first bread that anybody ever made for him.
- if Eve == 57: say It snows. You stay in bed until noon, and the tavern opens late, and nobody in the whole town complains.
- if Eve == 58: say {Love: Lucia|Daniel} writes something on a paper and hides it in your boot. You find it the next day, in the forest. It says: come back. Under it: and bring onions.
- if Eve == 59: say You both sit at the fire, and for one hour nobody wants anything from you: no guest, no teacher, no dragon. {Love: Lucia|Daniel} says that this is what being rich means.
- if Eve == 60: say You go to bed early. Outside the town is loud, and somewhere a mountain smokes. In here it is warm. That is enough for one day.
- if settled: say+ Full health, and you can fight 2 more times today.
- next = 2 * (Heart == 1) + 3 * (Heart == 2) + 4 * (Heart == 3) + 5 * (Heart == 4) + 7 * (Heart == 5) + 9 * (Heart == 6) + 10 * (Heart == 7)
- wait = not settled and next > Level
- if wait and Heart == 1: say "You are nice," says {Love: Lucia|Daniel}. "But I do not lose my heart to a Beginner. Beginners do not come back. Become a Walker first."
- if wait and Heart == 2: say "I have told you where I come from," says {Love: Lucia|Daniel}. "The rest I tell to somebody who can stand on a roof. Become a Fighter."
- if wait and Heart == 3: say "It was nice on the roof," says {Love: Lucia|Daniel}, and looks at the door. "But I am not free to think of such things. Not while somebody asks about me in the villages. I need a Hunter near me."
- if wait and Heart == 4: say "You fought for me," says {Love: Lucia|Daniel}. "Nobody did that before. Give me time. And become a Soldier. I want to be sure that you are still alive when I have finished thinking."
- if wait and Heart == 5: say {Love: Lucia|Daniel} holds your hand under the bar, where nobody sees it. "There is something that I want to ask you," {Love: she|he} says. "It is not for a Captain. It needs somebody who can run very fast. A Knight."
- if wait and Heart == 6: say "I want to fight next to you," says {Love: Lucia|Daniel}. "But where you go now, I cannot follow yet. When you are a Hero, I will be ready. I train every morning."
- if wait and Heart == 7: say "There is a question that you want to ask me," says {Love: Lucia|Daniel}. "I can see it. Do not ask it yet. Ask it as a Master. I want to say yes to somebody who will be there next year."
- if wait: say To come closer to {Love: Lucia|Daniel}, reach level {next}.

## Choice:
-< [Go back to the bar](#scene-inn)

# Scene: together
## View:
- title {Love: Lucia|Daniel}
> "What do we do?" says {Love: Lucia|Daniel}, and hangs the cloth on its nail. "I have an hour. Maybe two, if Big Bob does not break anything."

## Choice:
- [Play the game with three cups for {20 * Level} gold ({Cups} left today)](#scene-cups) if Cups > 0 and Gold >= 20 * Level do Cups -= 1
- [Two true things and a lie. Find the lie](#scene-lies) if Lies > 0 do Lies = 0
- [Eat something together ({8 * Level} gold)](#scene-supper) if Ate == 0 and Gold >= 8 * Level do Gold -= 8 * Level; Ate = 1
- [Walk by the river](#scene-walk) if Level >= 3 and Walked != Day do Walked = Day
- [Train with {Love: Lucia|Daniel}. It makes you stronger for always](#scene-train) if Saga >= 9 and Trained < Level - 3 and TrainDay != Day
- [Play cards. The winner may ask a question](#scene-ask) if Level >= 6 and Asked != Day do Asked = Day
- [Eat what Nico has cooked today. Be brave](#scene-nico) if Saga >= 20 and Nicoed != Day do Nicoed = Day
- [Dance](#scene-dance) if Level >= 8 and Danced != Day do Danced = Day
- [Go hunting together (1 fight)](#scene-hunt2) if Saga >= 25 and Partner and Hunted != Day and Fights > 0 do Hunted = Day; Fights -= 1
- [Sit on the roof together](#scene-roofsit) if Level >= 11 and Roofed != Day do Roofed = Day
-< [Stay at the bar](#scene-bar)

# Scene: walk
## Do:
- Walk = Walk % 8 + 1
- Trust += 1
- if Walk == 1: say You throw flat stones over the water. Yours jumps three times. {Love: Lucia|Daniel} takes one without looking, and it jumps eleven times and hits a duck. "Sorry!" {Love: she|he} shouts. The duck does not forgive.
- if Walk == 2: Health = MaxHealth; say {Love: Lucia|Daniel} climbs over a wall and comes back with a shirt full of apples. "They fell," {Love: she|he} says. "Into my shirt. While I was shaking the tree." You eat them under the bridge.
- if Walk == 2: say+ You have full health.
- if Walk == 3: Gold += 10 * Level; say {Love: Lucia|Daniel} shows you how to catch a fish with the hands. You stand in the river for an hour. You catch a boot. In the boot there is a purse.
- if Walk == 3: say+ You find {10 * Level} gold in the boot.
- if Walk == 4: say It begins to rain, and you stand under a tree, very close together, because it is a small tree. The rain takes an hour. Neither of you says that it is a pity when it stops.
- if Walk == 5: Experience += 15 * Level; say "To the mill and back," says {Love: Lucia|Daniel}, and runs. You run too. {Love: She|He} wins, and waits for you at the door of the tavern with a drink in the hand. "Your legs are good," {Love: she|he} says. "Your start is terrible."
- if Walk == 5: say+ Next time you start faster. Experience +{15 * Level}.
- if Walk == 6: Flowers += 1; say {Love: Lucia|Daniel} picks a flower at the river, looks at it, and gives it to you. "So that you have one, when you want to give me one," {Love: she|he} says. "I think of everything."
- if Walk == 6: say+ You have {Flowers} flowers.
- if Walk == 7: say You sit on the old bridge, with the feet over the water. {Love: Lucia|Daniel} tells you the names of all the fish. You are almost sure that there is no fish called Robert.
- if Walk == 8: Luck += 1; say A frog sits on the path and looks at you. "Kiss it," says {Love: Lucia|Daniel}. "Maybe it is a prince." You kiss it. It is a frog. But {Love: Lucia|Daniel} laughs for the whole way home.
- if Walk == 8: say+ They say that it brings luck. Luck +1.
- say+ {Love: Lucia|Daniel} likes these walks.

## Choice:
-< [Walk back](#scene-bar)

# Scene: train
> "Old Ben teaches you to hit," says {Love: Lucia|Daniel}. "I teach you the things that he thinks are not honest." {Love: She|He} pushes the tables to the wall. "What do you want to learn today? Choose well. I teach each thing only when you are ready for it, once for every level."

## Choice:
- [Knives: where to hit. Attack +{2 + Level / 3}, for always](#scene-train-b) do Say = 1; Attack += 2 + Level / 3
- [Feet: how not to be there. Defense +{1 + Level / 4}, for always](#scene-train-b) do Say = 2; Defense += 1 + Level / 4
- [Breath: how to go on. Health +{4 + 2 * Level}, for always](#scene-train-b) do Say = 3; MaxHealth += 4 + 2 * Level; Health += 4 + 2 * Level
- [Cards: how to be lucky. Luck +{1 + Level / 6}, for always](#scene-train-b) do Say = 4; Luck += 1 + Level / 6
-< [Not today](#scene-together)

# Scene: train-b
## Do:
- Trained += 1
- TrainDay = Day
- Trust += 2
- pause 1.5
- if Say == 1: say {Love: She|He} draws a man on the wall, with coal, and puts six crosses on him. "Here, here and here he wears iron. Here he does not." You throw until your arm is dead. In the end you hit a cross with closed eyes.
- if Say == 2: say {Love: She|He} throws nuts at you. Fast ones. You have to step away from each of them, and you must not step twice to the same side. After an hour you are blue all over. After two hours {Love: she|he} has no more nuts, and you have no new blue places.
- if Say == 3: say You run up the stairs of the tavern with a barrel on your back. {Love: Lucia|Daniel} sits on the barrel and sings. "Breathe with the steps," {Love: she|he} says. "Two in, two out. And do not drop me, I am the best thing that you ever carried."
- if Say == 4: say "Luck is to see what the others do not see," says {Love: Lucia|Daniel}, and puts down ten cards. "Which one did I touch last?" You guess wrong forty times. Then you begin to see how the corner of a card lies, and where the eyes go.
- if Say == 1: say+ Attack +{2 + Level / 3}, for always.
- if Say == 2: say+ Defense +{1 + Level / 4}, for always.
- if Say == 3: say+ Health +{4 + 2 * Level}, for always.
- if Say == 4: say+ Luck +{1 + Level / 6}, for always.
- if Trained >= Level - 3 and Level < 12: say "That is all that I can teach a {Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}," says {Love: Lucia|Daniel}. "Come back when Old Ben has given you a new name."
- if Trained < Level - 3: say "Come back tomorrow," says {Love: Lucia|Daniel}. "There is more that I can teach you."

## Choice:
-< [Put the tables back](#scene-bar)

# Scene: ask
## Do:
- Qn = Qn % 10 + 1
- if Qn % 2 == 1: say You play one hand of cards. {Love: Lucia|Daniel} wins. {Love: She|He} always wins when {Love: she|he} wants to ask something.
- if Qn % 2 == 0: say You play one hand of cards. You win. You are almost sure that {Love: she|he} let you.
- if Qn == 2: Trust += 1; say You ask: what was your best day? "A market day, when I was nine," says {Love: Lucia|Daniel}. "Mother gave us each a coin and said: buy something that is of no use. Nico bought a bird that could not sing. I bought a bell without a tongue. We were so happy."
- if Qn == 4: Trust += 1; say You ask: what do you want to be, when you are old? "Fat," says {Love: Lucia|Daniel} at once. "Fat and loud, in a chair in the sun, and children steal my glasses and I pretend not to see it."
- if Qn == 6: Trust += 1; say You ask: have you ever been caught? "Once," says {Love: Lucia|Daniel}. "By a woman of ninety. She held me by the ear, gave me soup, and made me clean her whole house. I went back every week for a year. It was the best soup in the south."
- if Qn == 8: Trust += 1; say You ask: what did you think when I first came in? {Love: Lucia|Daniel} looks into the cards. "I thought: this one will not last a week. And then I thought: that would be a pity. I do not think that often. It made me angry."
- if Qn == 10: Trust += 1; say You ask: what are you most afraid to lose? {Love: Lucia|Daniel} puts the cards down. "A year ago I would have said: nothing, I have nothing," {Love: she|he} says. "Now I have a list. It is your fault. You are on it. Rather far up."
- if Qn == 1: say "Tell me the truth," says {Love: Lucia|Daniel}. "Do you like my singing?"
- if Qn == 3: say "Tell me the truth," says {Love: Lucia|Daniel}. "If I had not been behind this bar, would you have come back to this tavern?"
- if Qn == 5: say "Tell me the truth," says {Love: Lucia|Daniel}. "Did you ever want to give up, and go home to your village?"
- if Qn == 7: say "Tell me the truth," says {Love: Lucia|Daniel}. "What did you think when you learned that I was a thief?"
- if Qn == 9: say "Tell me the truth," says {Love: Lucia|Daniel}. "Who is the better fighter? You or me?"

## Choice:
- [Say the truth](#scene-ask-b) if Qn % 2 == 1 do Say = 1
- [Say something nice](#scene-ask-b) if Qn % 2 == 1 do Say = 2
-< [Give the cards back](#scene-bar) if Qn % 2 == 0

# Scene: ask-b
## Do:
- pause 1.5
- if Say == 1: Trust += 2
- if Say == 2: Trust += 1
- if Qn == 1 and Say == 1: say "It is loud," you say. "And it is not always the same song as the music." {Love: Lucia|Daniel} nods. "Thank you. Everybody lies about that. Now I know that I can believe you about the other things."
- if Qn == 1 and Say == 2: say "Like a bird," you say. "Which bird?" asks {Love: Lucia|Daniel}. You think too long. "I see," {Love: she|he} says, and laughs. "The kind that people throw shoes at."
- if Qn == 3 and Say == 1: say "The beer is not good," you say. "The soup is worse. No." {Love: Lucia|Daniel} looks very pleased. "I will tell the boss," {Love: she|he} says. "I want more money."
- if Qn == 3 and Say == 2: say "Of course. It is a fine house," you say. {Love: Lucia|Daniel} looks at the hole in the ceiling, and at Big Bob asleep on the floor. "You are a very bad liar," {Love: she|he} says. "I like that in a person."
- if Qn == 5 and Say == 1: say "Every time that I woke up at the healer," you say. {Love: Lucia|Daniel} nods slowly. "And then?" "Then I was hungry, and I came here." {Love: She|He} fills your glass. "So I am the reason that the dragon will die. I always knew it."
- if Qn == 5 and Say == 2: say "Never," you say. {Love: Lucia|Daniel} lifts one eyebrow. It stays up for a long time. "Almost never," you say. The eyebrow comes down. "Better."
- if Qn == 7 and Say == 1: say "I thought: I should count my gold," you say. "Then I thought: no, I do not want to know." {Love: Lucia|Daniel} laughs. "I took two coins, in the first week," {Love: she|he} says. "I put them back. With one more. I do not know why. I think I was already in trouble."
- if Qn == 7 and Say == 2: say "I thought: nobody is perfect," you say. "I am perfect," says {Love: Lucia|Daniel}. "I am a perfect thief. That was the problem."
- if Qn == 9 and Say == 1: say "In the open, me," you say. "In the dark, in a small room, you. And I would never know that you were there." {Love: Lucia|Daniel} looks at you with respect. "That is exactly right," {Love: she|he} says. "Old Ben needed a month to see that."
- if Qn == 9 and Say == 2: say "You, of course," you say. {Love: Lucia|Daniel} throws a card at you. It hits you on the nose, with the corner. "See?" {Love: she|he} says. "But do not say it only to be nice."
- say+ {Love: Lucia|Daniel} likes you more now.

## Choice:
-< [Give the cards back](#scene-bar)

# Scene: nico
## Do:
- Dish = Dish % 8 + 1
- good = random(1, 100) <= 60 + Luck
> Nico comes out of the kitchen with a plate, and holds it like a baby. "{Dish: Egg in its own shell|Soup of the day before yesterday|Fish with a surprise|Bread that I made flat on purpose|Egg, the second try|Something from the south|Cake with onions|An idea that I had in the night}," he says. {Love: Lucia|Daniel} takes one step back.
## Do:
- pause 1.5
- if good and Dish % 2 == 1: boon MaxHealth 1 max(5, MaxHealth / 10); say+ You eat it. You wait. Nothing bad happens. Then something good happens: you feel as strong as a horse. Nico cries with joy. Until tomorrow your health is {max(5, MaxHealth / 10)} higher.
- if good and Dish % 2 == 0: boon Crit 1 8; say+ It is so sharp that you can see through walls for a moment. When your eyes stop running, everything looks very clear. Until tomorrow you hit the weak places more often: crit +8.
- if not good: Health = max(1, Health - MaxHealth / 10); say- You eat it. Your stomach makes a sound like a door in an old house. "Too much salt?" asks Nico. It was not the salt. You lose a little health, and all of your trust in eggs.
- if not good: say {Love: Lucia|Daniel} gives you the bucket, and holds your hair. "You did it for him," {Love: she|he} says. "I saw it. He will be happy for a week."
- Trust += 1

## Choice:
-< [Thank the cook](#scene-bar)

# Scene: dance
## Do:
- Steps += 1
- Trust += 1
- if Steps <= 6: Charm += 1
- if Steps == 1: say Lesson one. "A dance of the south has four steps," says {Love: Lucia|Daniel}. "You have two feet. Yes, it is a problem for everybody." You learn the first step. It goes to the left. You go to the right.
- if Steps == 2: say Lesson two. "Do not look at your feet. They know where they are." You look up. You fall over a chair. "Good," says {Love: Lucia|Daniel}. "Now you know where the chair is too."
- if Steps == 3: say Lesson three. You have to hold {Love: her|him} now. "Not like a barrel," says {Love: Lucia|Daniel}. "Not like a sword. Like something that could fly away, and that you would be sorry about."
- if Steps == 4: say Lesson four: the turn. {Love: Lucia|Daniel} turns under your arm like water. Then you turn under {Love: hers|his}, like a cupboard. The Boss watches, and for once she looks sorry for somebody.
- if Steps == 5: say Lesson five. Big Bob plays the drum on a pot. You do all four steps, and the turn, and you only think about it a little. "Now look at me, not at the wall," says {Love: Lucia|Daniel}. You look. You forget the steps. Your feet do not.
- if Steps == 6: say Lesson six. There is real music tonight, and {Love: Lucia|Daniel} pulls you into the middle of the room. Forty people watch. You dance. Nobody laughs. At the end somebody claps, and then everybody, and {Love: Lucia|Daniel} bows as if {Love: she|he} had made you with {Love: her|his} own hands.
- if Steps == 6: news {Name} danced in the tavern with {Love: Lucia|Daniel}. People say that it looked almost like dancing.
- if Steps <= 6: say+ You move better, and people see it. Charm +1.
- r = random(1, 4)
- if Steps > 6 and r == 1: say You dance through the whole tavern, around the tables, and nobody has to move a chair. You are good now. {Love: Lucia|Daniel} says that it is all the teacher.
- if Steps > 6 and r == 2: say A slow one. {Love: Lucia|Daniel} puts the head against your shoulder, and you move only a little, like a boat in a harbour.
- if Steps > 6 and r == 3: say A fast one! At the end you are both without breath, and {Love: Lucia|Daniel} has lost a shoe. It is found the next day, in the soup.
- if Steps > 6 and r == 4: say You dance, and Big Bob and the daughter of the baker dance too, for the first time. He counts aloud. She does not mind.
- if Steps > 6: Fights += 1; say+ Your legs feel light. You can fight 1 more time today.

## Choice:
-< [Bow](#scene-bar)

# Scene: hunt2
> You take your weapon, and {Love: Lucia|Daniel} takes the knives. In the forest you do not talk. You go left, {Love: she|he} goes right, and what you find has two problems at once.

## Choice:
- [There is something](#fight-wood) do Help = max(Help, 1) -> win:#scene-hunt2-won; lose:#scene-hunt2-lost; flee:#scene-bar

# Scene: hunt2-won
## Do:
- won = 60 * Level
- Gold += won
- Trust += 1
- r = random(1, 3)
- if r == 1: say {Love: Lucia|Daniel} pulls a knife out of the animal and cleans it on the grass. "Mine was first," {Love: she|he} says. It was not. You let it be.
- if r == 2: say "Left, right, done," says {Love: Lucia|Daniel}. "We should take money for showing this to people."
- if r == 3: say {Love: Lucia|Daniel} sits down on the dead animal and eats an apple. "I like our walks," {Love: she|he} says.
- say+ What you bring home is worth {won} gold more, because you were two.

## Choice:
-< [Go home together](#scene-bar)
- [Go to the town](#scene-square)

# Scene: hunt2-lost
## Do:
- Health = max(1, MaxHealth / 4)
> It is too strong today. Before it can finish you, something hits it from the side, again and again, and then two hands pull you through the bushes, fast.
>
> "I have you," says {Love: Lucia|Daniel}. "Do not talk. You are heavy enough when you are quiet."
>+ {Love: Lucia|Daniel} got you out. You lose no gold, and you are not at the healer.

## Choice:
-< [Lean on {Love: her|him}, all the way home](#scene-bar)

# Scene: roofsit
## Do:
- Sat = Sat % 6 + 1
- Health = MaxHealth
- Fights += 1
- Trust += 1
- if Sat == 1: say You sit on the roof and look at the red light on the mountain. "It does not know us," says {Love: Lucia|Daniel}. "We know everything about it, and it does not even know our names. That is how I like it."
- if Sat == 2: say {Love: Lucia|Daniel} has brought a blanket, and bread, and the book. You make the sign for tonight together: at home. Your two hands on one pencil. It gets a very bad flame.
- if Sat == 3: say A star falls. "Wish for something," says {Love: Lucia|Daniel}. You do. "What was it?" You do not say. "Good," {Love: she|he} says. "Mine was the same."
- if Sat == 4: say The whole town sleeps under you. {Love: Lucia|Daniel} points: there the baker, there the healer, there Old Ben, who still has light. "All these people," {Love: she|he} says. "And they do not know that two fools on a roof look after them."
- if Sat == 5: say It is cold, and {Love: Lucia|Daniel} sits very close, for the warmth. That is what {Love: she|he} says. You do not ask why {Love: she|he} does it in summer too.
- if Sat == 6: say You fall asleep up there, both of you, and wake up with the sun in the face and the Boss on your legs. The whole street has seen it. Nobody says anything. Everybody smiles.
- say+ You have full health, and you can fight 1 more time today.

## Choice:
-< [Climb down](#scene-bar)

# Scene: ratpick
## View:
- title Which rat is yours?
- colors #C2410C #B45309 #0E7490 #4D7C0F #7E22CE
>|yellow THE RAT RACE
## Do:
- if Gold > 0: say You carry {Gold} gold. Bets left today: {Races}. You can bet up to {40 * Level * Level}. Which rat is yours?
- if Gold == 0: say You have no gold with you.
## Choice:
- [Bolt, the favourite. Pays 3 times your bet](#scene-ratbet) if Gold > 0 do Pick = 1
- [Biscuit. Pays 4 times](#scene-ratbet) if Gold > 0 do Pick = 2
- [Duchess. Pays 5 times](#scene-ratbet) if Gold > 0 do Pick = 3
- [Pickle. Pays 6 times](#scene-ratbet) if Gold > 0 do Pick = 4
- [Old Tom, half asleep. Pays 8 times](#scene-ratbet) if Gold > 0 do Pick = 5
-< [Go back to the bar](#scene-inn)

# Scene: ratbet
## Do:
- Bet = 0
- Most = min(Gold, 40 * Level * Level)
## View:
- pic media/rat.svg {Pick: #C2410C|#B45309|#0E7490|#4D7C0F|#7E22CE}
- title {Pick: Bolt|Biscuit|Duchess|Pickle|Old Tom} pays {Pick + 2 + (Pick == 5)} times your bet
- number {max(1, Most / 4)} Place the bet
- zero Pick another rat
- quick {Most / 10}, {Most / 4}, {Most / 2}, {Most}
## Ask: Bet 0 to Most
- [How much gold do you put on {Pick: Bolt|Biscuit|Duchess|Pickle|Old Tom}? You can bet up to {Most}. Type 0 to pick another rat.](#scene-ratgo)

# Scene: ratgo
## Do:
- if Bet == 0: go #scene-ratpick
- Gold -= Bet
- Races -= 1
- go #scene-ratrace

# Scene: ratrace
## Do:
- luck = random(1, 100)
- Won = 1 + (luck > 30) + (luck > 54) + (luck > 73) + (luck > 88)
- ra = 0; rb = 0; rc = 0; rd = 0; re = 0
- frame
>|yellow The rats are at the start.
>|orange   Bolt
>|orange   |{"." * ra}~~~(_^>{"." * (18 - ra)}|
>|yellow   Biscuit
>|yellow   |{"." * rb}~~~(_^>{"." * (18 - rb)}|
>|cyan   Duchess
>|cyan   |{"." * rc}~~~(_^>{"." * (18 - rc)}|
>|green   Pickle
>|green   |{"." * rd}~~~(_^>{"." * (18 - rd)}|
>|pink   Old Tom
>|pink   |{"." * re}~~~(_^>{"." * (18 - re)}|
>|
## Do:
- pause 2.5 again
- ra = random(4, 15); rb = random(4, 15); rc = random(4, 15); rd = random(4, 15); re = random(4, 15)
>|yellow The rats run!
>|orange   Bolt
>|orange   |{"." * ra}~~~(_^>{"." * (18 - ra)}|
>|yellow   Biscuit
>|yellow   |{"." * rb}~~~(_^>{"." * (18 - rb)}|
>|cyan   Duchess
>|cyan   |{"." * rc}~~~(_^>{"." * (18 - rc)}|
>|green   Pickle
>|green   |{"." * rd}~~~(_^>{"." * (18 - rd)}|
>|pink   Old Tom
>|pink   |{"." * re}~~~(_^>{"." * (18 - re)}|
>|
## Do:
- pause 2.5 again
- ra += random(0, 2); rb += random(0, 2); rc += random(0, 2); rd += random(0, 2); re += random(0, 2)
- if Won == 1: ra = 18
- if Won == 2: rb = 18
- if Won == 3: rc = 18
- if Won == 4: rd = 18
- if Won == 5: re = 18
## View:
- race 6000 {Won} {Pick} #C2410C Bolt, #B45309 Biscuit, #0E7490 Duchess, #4D7C0F Pickle, #7E22CE Old Tom
>|yellow The finish!
>|orange   Bolt{"  * * * 1st * * *" * (Won == 1)}
>|orange   |{"." * ra}~~~(_^>{"." * (18 - ra)}|
>|yellow   Biscuit{"  * * * 1st * * *" * (Won == 2)}
>|yellow   |{"." * rb}~~~(_^>{"." * (18 - rb)}|
>|cyan   Duchess{"  * * * 1st * * *" * (Won == 3)}
>|cyan   |{"." * rc}~~~(_^>{"." * (18 - rc)}|
>|green   Pickle{"  * * * 1st * * *" * (Won == 4)}
>|green   |{"." * rd}~~~(_^>{"." * (18 - rd)}|
>|pink   Old Tom{"  * * * 1st * * *" * (Won == 5)}
>|pink   |{"." * re}~~~(_^>{"." * (18 - re)}|
## Do:
- pause 1.5
- go #scene-ratpay

# Scene: ratpay
## Do:
- pays = Won + 2 + (Won == 5)
- if Won != Pick: say- {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins. Your rat was {Pick: Bolt|Biscuit|Duchess|Pickle|Old Tom}. You lose {Bet} gold.
- if Won == Pick: Gold += Bet * pays; say+ {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins! You get {Bet * pays} gold.
- if Won == Pick and Job == 3 and JobDone == 0: JobDone = 1; say+ You finished the job of today. Get your money at the news board.
- Bet = 0
## Choice:
- [Next race ({Races} left today)](#scene-ratpick) if Races > 0 and Gold > 0
-< [Go back to the bar](#scene-inn)

# Scene: wonders
>|pink THE FIVE WONDERS OF THE MOUNTAIN
> Each of them exists only once. Only who kills the dragon can take one, and nobody may have two. If its owner stays away for a month, it goes back to the mountain. If all five have an owner, the next one who kills the dragon gets the wonder of the player who is away the longest, a week or more.

## Relics:

## Choice:
- [Write to a player](#scene-post) if shared
-< [Back to the news board](#scene-board)

# Scene: roll
>|yellow THE BEST PLAYERS

## Players:

## Choice:
-< [Back to the news board](#scene-board)
-< [Go back to town](#scene-square)

# Scene: table
>|cyan THE LONG TABLE
> Here the players talk with each other. This is what they said:

## Talk:

>| To say something, type say and then your words. Example: say who wants to fight me

## Choice:
- [Listen again](#scene-table)
-< [Go back to the bar](#scene-inn)

# Scene: market
>|yellow THE MARKET
> Players sell their things here, at their own prices. You carry {Gold} gold. What you buy goes into your bag, or into your chest when the bag is full. Swords and armour always go into your chest.

## Offers:
- [{I.Name} for {O.Price} gold. {I.Gives}. From {O.Seller}](#scene-market-look)

## Choice:
- [Sell something from my chest](#scene-market-sell) if Chest and Owe == 0 and Level >= 3
- [My offers ({selling} of 5)](#scene-market-mine) if selling > 0
- [Look again](#scene-market)
-< [Go back to town](#scene-square)

# Scene: market-look
>|yellow {I.Name}
> {I.Story} It gives: {I.Gives}.
> {O.Seller} wants {O.Price} gold. You carry {Gold}.

## Choice:
- [Buy it for {O.Price} gold](#scene-market-bought) if Gold >= O.Price
-< [Go back to the market](#scene-market)
-< [Go back to town](#scene-square)

# Scene: market-bought
## Do:
- buy
- if got and inbag: say+ {I.Name} is yours. It is in your bag.
- if got and not inbag: say+ {I.Name} is yours. It is in your chest in the tavern.
- if got: letter Dragon: I bought this from you in the market: {I.Name}. Do you have more?
- if not got: say- That did not work. Somebody was faster, or you have no room for it. For swords and armour you need a chest in the tavern.

## Choice:
-< [Go back to the market](#scene-market)
-< [Go back to town](#scene-square)

# Scene: market-sell
> Only what is in your chest can be sold. You have {selling} of 5 offers in the market. What you won in the arena belongs to you alone and cannot be sold.

## Chest:
- [{I.Name}. {I.Gives}. Worth {I.Price} gold](#scene-market-one) if I.Bound == 0

## Choice:
-< [Go back to the market](#scene-market)

# Scene: market-one
>|yellow {I.Name}
> It is worth about {I.Price} gold. The market keeps a tenth of the price when it is sold.

## Choice:
- [Offer it in the market, at my own price](#scene-market-price) if selling < 5
- [Sell it to the trader at once for {I.Price / 4} gold](#scene-market-scrap)
-< [Go back](#scene-market-sell)

# Scene: market-price
## Ask: Want 0 to I.Price * 4
- [How much gold do you want for it? Worth {I.Price}. From {max(1, I.Price / 4)} to {I.Price * 4}. Type 0 to go back.](#scene-market-did)

# Scene: market-did
## Do:
- if Want == 0: go #scene-market-sell
- Want = max(Want, max(1, I.Price / 4))
- price = Want
- offer
- Want = 0
- if got: say+ {I.Name} is in the market now, for {price} gold. When somebody buys it, the gold goes to your bank account.
- if not got: say- That did not work.

## Choice:
- [Sell something else](#scene-market-sell) if selling < 5
-< [Go back to the market](#scene-market)
-< [Go back to town](#scene-square)

# Scene: market-scrap
## Do:
- scrap
- if got: Gold += I.Price / 4; say+ The trader gives you {I.Price / 4} gold.

## Choice:
- [Sell something else](#scene-market-sell)
-< [Go back to the market](#scene-market)

# Scene: market-mine
> Your offers. Choose one to take it back into your chest.

## Mine:
- [Take back: {I.Name}, {O.Price} gold](#scene-market-back)

## Choice:
-< [Go back to the market](#scene-market)

# Scene: market-back
## Do:
- back
- if got: say {I.Name} is in your chest again.
- if not got: say That did not work. Perhaps it was sold a moment ago, or your chest is full.

## Choice:
- [My other offers](#scene-market-mine) if selling > 0
-< [Go back to the market](#scene-market)
-< [Go back to town](#scene-square)

# Scene: post
>|cyan THE POST OFFICE
> Letters between players, and nothing else. Choose a player to read and to answer.

## Mailbox:
- [{T.Name}](#scene-post-one)

## Choice:
- [Write to another player](#scene-post-new)
- [Stop the letters that the game writes to me](#scene-post-quiet) if Quiet == 0 do Quiet = 1
- [Send me the letters of the game again](#scene-post-loud) if Quiet do Quiet = 0
-< [Go back to town](#scene-square)

# Scene: post-new
> Who gets your letter?

## Write:
- [{T.Name}, level {T.Level}](#scene-post-one)

## Choice:
-< [Go back](#scene-post)

# Scene: post-one
>|cyan YOUR LETTERS

## Letters:

## Choice:
- [Write to {T.Name}](#scene-post-one) if T.Level > 0 do write
-< [Go to the post office](#scene-post)

# Scene: post-quiet
> The man with ink on his nose writes your name on a list.
## Do:
- pause 1.5
- say+ The game does not write to you any more. Letters that players write themselves still come.
- pause 2
- go #scene-post

# Scene: post-loud
> The man with ink on his nose takes your name off a list.
## Do:
- pause 1.5
- say+ When something happens between you and another player, you get a letter about it again.
- pause 2
- go #scene-post

# Scene: fields
## View:
- photo dragon/fields
>|orange THE CAMP
> Players who did not pay for a room sleep here. If you win against one of them, you take all the gold they carry. If you lose, they take all of yours. Nobody takes things out of a bag.
> Whoever you rob gets a letter from you and can answer. You can do this {Raids} more times today. Gold in the bank and players in the tavern are safe, and so is anybody below your level.

## Attack:
- [Rob {T.Name}. Level {T.Level}, carries {T.Gold} gold](#opponent-sleeper) if Raids > 0 and Fights > 0 and T.Away >= 10 and T.Rested == 0 and T.Level >= Level and T.Struck != Day do Raids -= 1; Fights -= 1 -> win:#scene-raid-won; lose:#scene-raid-lost; flee:#scene-raid-fled

## Choice:
- [Look again](#scene-fields) if shared
-< [Go back to town](#scene-square)

# Scene: raid-won
## Do:
- took = T.Gold
- gain = 25 * T.Level * T.Level
- Gold += took
- Stolen += took
- CampWon += 1
- mark 1
- Experience += gain
- T.Gold = 0
- T.Struck = Day
- tell Robbed = 1; WasRobbed += 1
- tell Gold = max(0, Gold - {took}); Struck = {Day}; Health = max(1, Health / (1 + (Day == {Day}))); say- {Name} robbed you while you slept in the camp, and took {took} gold. The bank and a room in the tavern are safe.
- news {Name} robbed {T.Name} in the camp and took {took} gold.
>+ You win! You take all the gold of {T.Name}: {took} gold. Experience +{gain}.
## Do:
- letter Dragon: I robbed you in the camp and took {took} gold. What will you do about it?
> Tomorrow {T.Name} will know that it was you. Put the gold in the bank before they come for you.

## Choice:
- [Leave a letter for {T.Name}](#scene-post-one) if shared do write
-< [Go back to town, quietly](#scene-square)

# Scene: raid-lost
## Do:
- CampLost += 1
- mark 1
- lost = Gold
- Gold = 0
- Health = 1
- Fights = 0
- T.Struck = Day
- tell Gold += {lost}; Struck = {Day}; say+ {Name} tried to rob you while you slept in the camp. You woke up, won the fight, and took {lost} gold from them!
- news {Name} tried to rob {T.Name} and lost the fight.
>- {T.Name} was not asleep at all. You lose all the gold you carried: {lost} gold.
## Do:
- letter Dragon: I tried to rob you in the camp and lost. {lost} of my gold is yours now. Well fought!
> You cannot fight again today.

## Choice:
-< [Go back to town](#scene-square)

# Scene: raid-fled
## Do:
- T.Struck = Day
- tell Struck = {Day}; say Somebody tried to rob you while you slept in the camp, and ran away.
> You run. Behind you, {T.Name} is already asleep again.

## Choice:
-< [Go back to town](#scene-square)

# Scene: rumour
## Do:
- r = random(1, 12)
- if r == 1: say "If you lose a fight, you lose all the gold you carry. The gold in the bank stays yours."
- if r == 2: say "Guard when you are weak. Then a hit costs you only a third."
- if r == 3: say "Sleep in a real bed. You get three more fights the next day, and nobody can rob you."
- if r == 4: say "The monsters in the mine have gems. The wise man makes you stronger for them, and that stays for always."
- if r == 5: say "Be nice to people in the forest. It brings you luck."
- if r == 6: say "There is a job on the news board every day. It pays well."
- if r == 7: say "Never go to the dragon without potions."
- if r == 8: say "When a monster gets ready for a big hit, guard. It misses you, and you hit back."
- if r == 9: say "Trolls get their health back all the time. Use your special move and finish it fast."
- if r == 10: say "The wagons never came. Look in the forest. Follow the smoke."
- if r == 12: say "In the arena nobody loses anything, and the winner gets a blessing for seven days. Go there every day."
- if r == 11: say "You want to talk to somebody at the bar? First look at what they are doing. Then say something."

## Choice:
-< [Say thank you](#scene-inn)

# Scene: board
## View:
- photo dragon/board
>|yellow THE NEWS BOARD

## News:

## Do:
- if JobDone == 0 and Job == 1: say JOB OF TODAY: win {Bounty} more fights. You get {60 * Level * Level} gold.
- if JobDone == 0 and Job == 2: say JOB OF TODAY: win 5 fights in a row in the forest, without going back to town. You get {60 * Level * Level} gold.
- if JobDone == 0 and Job == 3: say JOB OF TODAY: win a bet on the rat race in the tavern. You get {60 * Level * Level} gold.
- if JobDone and BountyPaid == 0: say+ JOB OF TODAY: done! Take your {60 * Level * Level} gold.
- if BountyPaid == 1: say JOB OF TODAY: done and paid. There is a new job tomorrow.
- say You have won {Kills} fights, and you have been here {Streak} days in a row.
- if Dragons > 0: say+ You have killed the dragon {Dragons} time{"s" * (Dragons > 1)}.
- if Stars > 0: say+ You carry {Stars} star{"s" * (Stars > 1)}.

## Choice:
- [Take the money](#scene-board-paid) if JobDone and BountyPaid == 0 do BountyPaid = 1; Gold += 60 * Level * Level; Experience += 10 * Level * Level
- [The five wonders of the mountain, and who has them](#scene-wonders)
- [See all players](#scene-roll) if shared
- [The Hall of Heroes](#scene-hall) if shared
-< [Go back to town](#scene-square)

# Scene: board-paid
> A man with ink on his nose looks at your name, and opens a small box.
## Do:
- pause 1.5
- say+ You got {60 * Level * Level} gold and {10 * Level * Level} experience for the job of today. You carry {Gold} gold now.
- pause 2
- go #scene-board

# Scene: hall
>|yellow THE HALL OF HEROES
> A long room with stone walls. Who has a name here keeps it until somebody does better.
>
>|cyan STAR HEROES
> On the first wall, under glass: the players who killed the dragon, gave away everything they had, and began again against stronger monsters. One star for each time.

## Hall: stars

>
> These are the first of each wall:

## Hall:

> Whoever you pass gets a letter from you.

## Choice:
- [Star heroes](#scene-hall-stars)
- [Classes mastered](#scene-hall-classes)
- [Most wins in the arena](#scene-hall-arena)
- [Most points](#scene-hall-points)
- [Most fights won](#scene-hall-fights)
- [Most gold earned](#scene-hall-gold)
- [Most days in town](#scene-hall-days)
- [Longest time without a missing day](#scene-hall-streak)
- [Best thief](#scene-hall-thief)
- [Most players brought to town](#scene-hall-friends)
-< [Go back to town](#scene-square)

# Scene: hall-stars
>|cyan STAR HEROES
> A star is not won. It is paid for: with the level, the gold, the things and the whole story of a player who had already killed the dragon. Every star makes every monster 10% stronger for the one who carries it. From ten stars on the star has another colour, and again from twenty.

## Hall: stars

## Do:
- if Stars == 0 and Done == 0: say You have no star. First kill the dragon. Then the hard road begins on the mountain.
- if Stars == 0 and Done: say You have no star yet. The hard road begins on the mountain.
- if Stars > 0: say+ You carry {Stars} star{"s" * (Stars > 1)}.

## Choice:
-< [Go back](#scene-hall)

# Scene: hall-classes
>|yellow CLASSES MASTERED
> A class is mastered by killing the dragon with it: as a warrior, as a guardian, as a thief. The number is how many of the three.

## Hall: classes

## Do:
- say You: warrior {1 + M1: no|yes}, guardian {1 + M2: no|yes}, thief {1 + M3: no|yes}.

## Choice:
-< [Go back](#scene-hall)

# Scene: hall-arena
>|yellow MOST WINS IN THE ARENA

## Hall: arena

## Choice:
-< [Go back](#scene-hall)

# Scene: hall-points
>|yellow MOST POINTS

## Hall: points

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: hall-fights
>|yellow MOST FIGHTS WON

## Hall: fights

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: hall-gold
>|yellow MOST GOLD EARNED

## Hall: gold

> All gold that you ever got counts, also what you spent or lost. Gifts of other players do not count.

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: hall-days
>|yellow MOST DAYS IN TOWN

## Hall: days

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: hall-streak
>|yellow LONGEST TIME WITHOUT A MISSING DAY

## Hall: streak

> Come every day, and your run grows. Miss one day, and it begins again at 1. Your longest run stays on this wall.

## Choice:
-< [The other walls](#scene-hall)
- [Your statistics](#scene-stats)
- [Go back to town](#scene-square)

# Scene: stats
## View:
- chips {Streak} Days in a row, {Best} Longest run, {Days} Days played
>|yellow YOUR STATISTICS
## Show:
- all = Older + WoodWon + WoodLost + WoodRan + MineWon + MineLost + MineRan + BenWon + BenLost + CampWon + CampLost + RingWon + Wins + RingLost + RingRan + GuardWon + GuardLost + Dragons + DragonLost
- say+ You have been here {Streak} day{"s" * (Streak != 1)} in a row.
- if Best == 1: say This is the first day of your first run. Come back tomorrow, and it grows.
- if Best > 1: say Your longest run: {Best} days, from {date BestDay - Best + 1} to {date BestDay}.
- if Best > 1 and Best == Streak: say That is the one you are in now. Come back tomorrow, and it grows.
- if Best > 1 and Best > Streak: say {Best - Streak + 1} more day{"s" * (Best > Streak)} in a row from now, and you have a new longest run.
- say You played on {max(Days, 1)} day{"s" * (Days > 1)} in all.
>
## Year:
>
## Show:
- say+ You fought {all} time{"s" * (all != 1)}.
- say The forest: won {WoodWon}, lost {WoodLost}, ran away {WoodRan}.
- if not shared: say
- if MineWon + MineLost + MineRan > 0: say The old mine: won {MineWon}, lost {MineLost}, ran away {MineRan}.
- if not shared: say
- if BenWon + BenLost > 0: say The teachers: won {BenWon}, lost {BenLost}.
- if shared: say The arena, you challenged: won {RingWon + Wins}, lost {RingLost}, ran away {RingRan}.
- if GuardWon + GuardLost > 0: say The arena, others challenged you: won {GuardWon}, lost {GuardLost}.
- if CampWon + CampLost + WasRobbed > 0: say The camp: won {CampWon}, lost {CampLost}. You were robbed {WasRobbed} time{"s" * (WasRobbed != 1)}.
- if not shared: say
- if Dragons + DragonLost > 0: say The dragon: won {Dragons}, lost {DragonLost}.
- if not shared: say
- if Older > 0: say The forest and the mine before {date Since}: won {Older}.
- if not shared: say
- if Late: say|grey Every fight and every day is written down since {date Since}. What you lost before that is not in the numbers.

## Choice:
- [Tell everybody in town](#scene-stats-told) if shared and Told != Day do Told = Day
- [The longest runs of all players](#scene-hall-streak) if shared
-< [Go back to town](#scene-square)

# Scene: stats-told
## Do:
- all = Older + WoodWon + WoodLost + WoodRan + MineWon + MineLost + MineRan + BenWon + BenLost + CampWon + CampLost + RingWon + Wins + RingLost + RingRan + GuardWon + GuardLost + Dragons + DragonLost
- news {Name}: {Streak} day{"s" * (Streak != 1)} in a row (longest run {Best}), {all} fights, {RingWon + Wins} won in the arena.
> You stand on a barrel in the middle of the town and read your numbers aloud. Somebody claps.
## Do:
- pause 1.5
- say+ It stands on the news board now, for everybody to read. You can do this once a day.
- pause 2
- go #scene-stats

# Scene: hall-thief
>|yellow BEST THIEF

## Hall: thief

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: hall-friends
>|yellow MOST PLAYERS BROUGHT TO TOWN

## Hall: friends

> Tell your friends to type ssh xprs.chat and to say your name to the guard. When one of them reaches level 3, you get a gem and gold.

## Choice:
-< [The other walls](#scene-hall)
- [Go back to town](#scene-square)

# Scene: gate
## Do:
- count
- goal = 10
- if most >= 10: goal = 20
- if most >= 20: goal = 30
- done = min(20, heroes * 20 / goal)
>|orange THE OLD GATE
> Behind the last houses stands a gate of black stone. Nobody knows who built it. It opens when enough players come to Greenhill in the same week.
## Do:
- if most < 30: say|green [{"#" * done}{"-" * (20 - done)}] {heroes} of {goal} players in the last 7 days
- if most < 10: say With 10 players the first lock opens. Behind it is a town with a danger of its own every week, which all players fight together.
- if most >= 10 and most < 20: say The first lock is open and stays open. The masons are at work behind it, and the news board tells you when the way is free. With 20 players the second lock opens: players can join together under a flag, with a hall of their own.
- if most >= 20 and most < 30: say Two locks are open and stay open. The masons are at work behind them, and the news board tells you when the way is free. With 30 players the last lock opens: a new land behind the mountain.
- if most >= 30: say All three locks are open and stay open. The masons are at work behind them, and the news board tells you when the way is free.
> A player counts after three fights won. Bring your friends: they type ssh xprs.chat and choose Dragon.

## Choice:
-< [Go back to town](#scene-square)

# Scene: hermit
## View:
- photo dragon/hermit
>|pink THE WISE MAN
> "Give me gems," he says, "and I make you stronger. For always." You have {Gems} gem{"s" * (Gems != 1)}.

## Choice:
- [One gem for attack +2](#scene-hermit-attack) if Gems >= 1 do Gems -= 1; Attack += 2
- [One gem for defense +1](#scene-hermit-defense) if Gems >= 1 do Gems -= 1; Defense += 1
- [One gem for health +6](#scene-hermit-health) if Gems >= 1 do Gems -= 1; MaxHealth += 6; Health += 6
- [Three gems for luck +2](#scene-hermit-luck) if Gems >= 3 do Gems -= 3; Luck += 2
-< [Go back to town](#scene-square)

# Scene: hermit-attack
> The wise man closes his hand around the gem. When he opens it, the gem is gone, and your arms feel warm.
## Do:
- pause 1.5
- say+ You traded a gem for attack +2, for always. Your attack is {Attack} now. You have {Gems} gem{"s" * (Gems != 1)} left.
- pause 2
- go #scene-hermit

# Scene: hermit-defense
> The wise man knocks on your chest with the gem, three times. The third time it sounds like stone.
## Do:
- pause 1.5
- say+ You traded a gem for defense +1, for always. Your defense is {Defense} now. You have {Gems} gem{"s" * (Gems != 1)} left.
- pause 2
- go #scene-hermit

# Scene: hermit-health
> The wise man drops the gem into a cup of tea. "Drink," he says. "Not the gem." You drink, and stand a little taller.
## Do:
- pause 1.5
- say+ You traded a gem for health +6, for always. Your health is {Health} of {MaxHealth} now. You have {Gems} gem{"s" * (Gems != 1)} left.
- pause 2
- go #scene-hermit

# Scene: hermit-luck
> The wise man throws three gems over his shoulder. All three land in the same small pot. "You see?" he says. "Now you can do that too."
## Do:
- pause 1.5
- say+ You traded three gems for luck +2, for always. Your luck is {Luck} now. You have {Gems} gem{"s" * (Gems != 1)} left.
- pause 2
- go #scene-hermit

# Scene: peak
## Do:
- if Done: go #scene-after
- Where = 3
## View:
- photo dragon/cave
>|red THE MOUNTAIN
> You stand in front of a cave. The ground is warm. Two eyes open in the dark, and each one is as big as you.

## Do:
- if Partner and Saga >= 32 and Stood != Day: Stood = Day; Help += 1
- if Partner and Saga >= 32: say {Love: Lucia|Daniel} stands beside you, with a knife in each hand and the hair tied back. "Together or not at all," {Love: she|he} says. "I watch your back. You watch its chest." You can call {Love: her|him} {Help} times in this fight.
- if Partner and Saga < 32: say {Love: Lucia|Daniel} has come up with you as far as the last rock. "I am here," {Love: she|he} says. "Call, and I come."
- if Met and Love > 0 and not Partner: say Far down in the town there is one window with a light. You know who sits there, and counts.
- if Lore >= 2: say Remember: it breathes in, its chest shines, then comes the fire. Guard when its chest shines!
- if Frost > 0: say You have the bottle of ice water. Throw it early.
- if Lore < 2: say You do not know how the dragon fights. The forest may still have answers.
- if Potions < 4: say- You have only {Potions} potions. Five would be better.
- if Gold > 0: say- You carry {Gold} gold. If you lose, it is gone.

## Choice:
- [Fight the dragon](#opponent-wyrm) -> win:#scene-victory; lose:#scene-slain; flee:#scene-square
-< [Go back to town](#scene-square)

# Scene: victory
## Do:
- Renown += 1
- Dragons += 1
- mark 1
- Done = 1
- if Path == 1: M1 = 1
- if Path == 2: M2 = 1
- if Path == 3: M3 = 1
- Classes = M1 + M2 + M3
- news {Name} KILLED THE DRAGON! The whole town is dancing.
## View:
- photo dragon/victory
>+ YOU KILLED THE DRAGON!
> The mountain shakes. Then it is quiet, and for the first time in years there is no smoke in the sky.
>
> The people come out of the cave: the father of Leo, the drivers of the wagons, all of them. In Greenhill everybody is in the street. They carry you on their shoulders. Old Ben says nothing. He only cries.
## Do:
- if Heart >= 5 and not Partner: say {Love: Lucia|Daniel} runs through the crowd and does not let you go for a long time. "You came back for the second drink," {Love: she|he} says.
- if Partner: say {Love: Lucia|Daniel} is carried beside you, black in the face, with one knife left. {Love: She|He} holds your hand over the heads of the people and does not let go. "The second drink," {Love: she|he} shouts over the noise. "You owe me one. I was there!"
- if Met and Love > 0 and Saga >= 16: say Later, when the music plays, {Love: she|he} looks up at the mountain, and then at you. "The cave is open now," {Love: she|he} says. "Not tonight. But soon."
> But dragons leave eggs. One day there will be smoke again.
>+ You have mastered the {Path: warrior|guardian|thief}. It is written in the Hall of Heroes.

## Choice:
- [Go into the cave of the dragon](#scene-hoard)
- [Go down to the town. They are waiting with the music](#scene-square)

# Scene: hoard
>|pink THE CAVE OF THE DRAGON
> It is quiet now. Behind the bones and the gold there are five places in the rock. Each of them once held something that exists only once in this world.

## Relics:

> {"You already carry one of them. The others turn away from you. Nobody may have two." * (Candle + Counts + Tear + Crown + Hand > 0)}{"You may take one, if one is here. But its spirit wants to be used: if you stay away for a month, it goes back to the mountain." * (Candle + Counts + Tear + Crown + Hand == 0)}

## Take:
- [Take {I.Name}. {I.Gives}](#scene-hoard-taken) if Candle + Counts + Tear + Crown + Hand == 0 do claim

## Choice:
-< [Go back to where the three roads begin](#scene-after)

# Scene: hoard-taken
## Do:
- have = Candle + Counts + Tear + Crown + Hand
- if have: news {Name} came down from the mountain with this: {I.Name}!
- if have: say+ {I.Name} is yours. There is only one in the world.
- if have: say {I.Story}
- if have: say {I.Gives}
- if have and T.Level > 0: letter Dragon: You were away too long. I killed the dragon, and this is mine now: {I.Name}.
- if not have: say It is gone. Somebody was faster.

## Choice:
- [Look around in the cave](#scene-hoard) if Candle + Counts + Tear + Crown + Hand == 0
-< [Go back to where the three roads begin](#scene-after)

# Scene: after
## Do:
- Done = 1
- if M1 + M2 + M3 == 0 and Path == 1: M1 = 1
- if M1 + M2 + M3 == 0 and Path == 2: M2 = 1
- if M1 + M2 + M3 == 0 and Path == 3: M3 = 1
- Classes = M1 + M2 + M3
## View:
- photo dragon/cave
>|red THE MOUNTAIN
> The cave is cold now. Where the dragon died, the rock is black, and three roads begin. Nobody makes you take one. You can stand here as often as you like.
>
> You killed the dragon as a {Path: warrior|guardian|thief}. Classes mastered: {Classes} of 3. Stars: {Stars}.

## Choice:
-< [Stay in Greenhill. You keep everything. Your level stays 12, and the town still needs you](#scene-square)
- [Begin again as another kind of fighter. You keep your things, your friends and your points](#scene-newclass)
- [The hard road. You give up everything, every monster gets stronger, and you get a star](#scene-hard)
- [Look around in the cave of the dragon](#scene-hoard)
- [Go into the deep cave, with {Love: Lucia|Daniel} and Nico](#scene-s34) if Saga == 33 and RoadDay != Day and Trust >= 66

# Scene: newclass
>|yellow A NEW CLASS
> Old Ben once said that a fighter who knows only one way to fight knows half a way. You can go back to him as a beginner and learn another one.
>
>+ You keep: your bag, your chest, a wonder of the mountain, your friends in the tavern, your points, and your names in the Hall of Heroes.
>- You lose: your level, your strength, your weapon and armour (also those in the chest), your gold and the gold in the bank. The forest has its stories again.
## Do:
- if Classes < 3: say You can choose a class that you have not mastered yet. When you kill the dragon with it, it is written in the hall.
- if Classes >= 3: say+ You have mastered all three classes. You are free to choose any of them.
- if Stars > 0: say Your {Stars} star{"s" * (Stars > 1)} stay, and the monsters stay as strong as they are for you now.

## Choice:
- [Yes. Begin again at level 1](#scene-reborn)
-< [No. Go back](#scene-after)

# Scene: reborn
## Do:
- drop
- unarm
- Level = 1
- Experience = 0
- Need = 100
- MaxHealth = 20 + 10 * Past
- Health = MaxHealth
- Attack = 10 + 3 * Past
- Defense = 1 + Past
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
- Trained = 0
- Done = 0
- news {Name} begins again at level 1, to master another class.
> A winter goes by. Then there is smoke over the mountain again: an egg has opened up there. You hang your weapon on the wall, and go to Old Ben like a beginner. He looks at you for a long time and says: "You again! Good. This time we do it another way."
>+ You start at level 1. What kind of fighter are you this time?

## Choice:
- [Warrior. You hit hard](#scene-square) if M1 == 0 or Classes >= 3 do Path = 1; Attack += 2
- [Guardian. You have more health, and your shield stops enemies](#scene-square) if M2 == 0 or Classes >= 3 do Path = 2; MaxHealth += 6; Health += 6
- [Thief. You are lucky, and you can steal gold and run](#scene-square) if M3 == 0 or Classes >= 3 do Path = 3; Luck += 5

# Scene: hard
>|cyan THE HARD ROAD
> This road is for those who want to be remembered. You give up everything: your level, your gold and your bank account, weapon and armour, your bag and your chest, a wonder of the mountain, your points, and your whole story with the people of Greenhill. They will not know you any more.
>
> For that you get a star behind your name. Everybody sees it, wherever your name stands, and you get a place among the star heroes in the hall.
>
> Every star makes every monster 10% stronger: more health, and harder hits. You have {Stars} star{"s" * (Stars != 1)} now. With the next one, every monster is {(Stars + 1) * 10}% stronger than for a new player. This road has no end.

## Choice:
- [Take the hard road. Everything goes, and I get star number {Stars + 1}](#scene-hard-go)
-< [No. Go back](#scene-after)

# Scene: hard-go
## Do:
- Stars += 1
- RingWon += Wins
- renew Stars, M1, M2, M3, Dragons, Days, Streak, Last, Invited, V2, Quiet, Fights, Duels, DefDay, Defs, V3, Since, Older, Late, Best, BestDay, Told, WoodWon, WoodLost, WoodRan, MineWon, MineLost, MineRan, BenWon, BenLost, CampWon, CampLost, WasRobbed, RingWon, RingLost, RingRan, GuardWon, GuardLost, DragonLost
- Classes = M1 + M2 + M3
- Skill = 1
- Dice = 3
- Races = 5
- Words = 3
- Cups = 3
- Lies = 1
- SatDay = Day
- Mood = random(1, 4)
- Job = 1 + Day % 3
- Bounty = 3
- news {Name} took the hard road. Every monster is {Stars * 10}% stronger for them now.
>|cyan * * * STAR NUMBER {Stars} * * *
>+ You have star number {Stars}.
> You leave everything in the cave, and walk down the mountain with empty hands. In Greenhill nobody turns around. At the bar somebody who does not know your name pours you a beer, and at the school Old Ben looks up from his tea.
>
> "Do I know you?" he asks. "No. I would remember eyes like that. So. What kind of fighter are you?"
>+ You start at level 1 with nothing. Every monster is {Stars * 10}% stronger than for a new player.

## Choice:
- [Warrior. You hit hard](#scene-square) do Path = 1; Attack += 2
- [Guardian. You have more health, and your shield stops enemies](#scene-square) do Path = 2; MaxHealth += 6; Health += 6
- [Thief. You are lucky, and you can steal gold and run](#scene-square) do Path = 3; Luck += 5

# Scene: arena
>|red THE ARENA
> A ring of sand behind the school of Old Ben. Here players fight each other for prizes. Nobody loses gold or things in the ring: the town pays.
>
> You can challenge every player of your level or above who was in town in the last 7 days, also when they are not here now. Each of them once a day. You begin every fight with full health, and after it you have the health you came with.
## Do:
- if Duels > 0: say You can challenge {Duels} more time{"s" * (Duels > 1)} today.
- if Duels <= 0: say You fought 5 times today. Come back tomorrow.
- if boons(Attack) + boons(Defense) + boons(Luck) > 0: say+ Your blessings: strength {boons(Attack)} of 5, defense {boons(Defense)} of 5, luck {boons(Luck)} of 5.

## Attack:
- [Challenge {T.Name}. Level {T.Level}, {T.Wins} win{"s" * (T.Wins != 1)}](#opponent-duelist) if Duels > 0 and T.Level >= Level and T.Away < 10080 and T.Met == 0 and T.Days > 0 do Duels -= 1; Arena = 1; Kept = Health; Health = MaxHealth; meet -> win:#scene-arena-won; lose:#scene-arena-lost; flee:#scene-arena-fled

## Choice:
- [Your fight book. Who challenged you, and who won](#scene-arena-book)
- [How the arena works, and what you can win](#scene-arena-rules)
- [Look again](#scene-arena) if shared
-< [Go back to town](#scene-square)

# Scene: arena-rules
>|red THE RULES OF THE ARENA
> 1. You challenge players of your level or above. Never below.
> 2. Five challenges a day, and the same player once a day.
> 3. Nobody loses anything. The prize comes from the town.
>
> The winner gets {100 * Level * Level} gold for a player of your level, and more for a higher one: 100 times the level, times the level. The winner also chooses a blessing: strength, defense or luck. A blessing ends by itself after 7 days, and at most 5 of each kind work at the same time.
>
> Sometimes the winner finds a healing potion in the sand, and sometimes a thing that exists only in the arena. Such a thing is yours alone: nobody can buy it, take it or get it as a present. A few of them are very rare.
>
> Who loses a challenge still gets a tenth of the gold. Who is challenged while away and wins gets a fifth of it into the bank account, for up to 5 fights a day.
>
> A fight against somebody much weaker than you pays only a quarter, and nothing is found in the sand.

## Choice:
-< [Go back to the arena](#scene-arena)

# Scene: arena-book
>|red YOUR FIGHT BOOK

## Book:

> You won {Wins} fight{"s" * (Wins != 1)} in the arena.

## Choice:
-< [Go back to the arena](#scene-arena)

# Scene: arena-won
## Do:
- Arena = 0
- Health = max(1, min(MaxHealth, Kept))
- Wins += 1
- mark 1
- tell GuardLost += 1
- mine = Attack + Defense * 2 + MaxHealth / 4
- theirs = T.Attack + T.Defense * 2 + T.MaxHealth / 4
- Worth = theirs * 100 / max(1, mine)
- prize = 100 * T.Level * T.Level
- if Worth < 50: prize = prize / 4
- Gold += prize
- Experience += 5 * T.Level * T.Level
- tell say- {Name} (level {Level}) challenged you in the arena, and won. You lost nothing. Go and challenge somebody yourself!
- tell note {Day}|{Name} (level {Level}) challenged you, and won.
- note You challenged {T.Name} (level {T.Level}), and won {prize} gold.
- if T.Level >= Level + 3: news {Name} (level {Level}) beat {T.Name} (level {T.Level}) in the arena!
>+ The arena pays you {prize} gold. You carry {Gold} gold now.
## Do:
- if Worth < 50: say {T.Name} was much weaker than you. For that the arena pays only a quarter, and there is no blessing.
- if Worth >= 50: say Now choose your blessing. It ends by itself after 7 days.

## Choice:
- [Strength: attack +{max(1, Attack * 3 / 100)} for 7 days. You have {boons(Attack)} of 5](#scene-arena-blessed) if Worth >= 50 and boons(Attack) < 5 do boon Attack 7 max(1, Attack * 3 / 100); Say = 1
- [Defense: defense +{max(1, Defense * 3 / 100)} for 7 days. You have {boons(Defense)} of 5](#scene-arena-blessed) if Worth >= 50 and boons(Defense) < 5 do boon Defense 7 max(1, Defense * 3 / 100); Say = 2
- [Luck: luck +2 for 7 days. You have {boons(Luck)} of 5](#scene-arena-blessed) if Worth >= 50 and boons(Luck) < 5 do boon Luck 7 2; Say = 3
- [You have every blessing five times. Take {50 * Level} gold](#scene-arena-blessed) if Worth >= 50 and boons(Attack) >= 5 and boons(Defense) >= 5 and boons(Luck) >= 5 do Gold += 50 * Level; Say = 4
- [Go back to the arena](#scene-arena) if Worth < 50

# Scene: arena-blessed
## Do:
- if Say == 1: say+ An old woman at the gate puts her hand on your arm. You are blessed with strength: your attack is {Attack} for the next 7 days.
- if Say == 2: say+ An old woman at the gate knocks on your chest. You are blessed with defense: your defense is {Defense} for the next 7 days.
- if Say == 3: say+ An old woman at the gate spits over your shoulder, three times. You are blessed with luck: your luck is {Luck} for the next 7 days.
- if Say == 4: say+ You take {50 * Level} gold.
- roll = random(1, 1000)
- got = 0
- if roll <= 5 and Worth >= 100: find arenarare
- if roll > 5 and roll <= 25: find arenagood
- if roll > 25 and roll <= 110: find arenacommon
- found = got
- if not found and roll <= 360 and Potions < 5: Potions += 1; say+ Something shines in the sand: a healing potion. You have {Potions} of 5.
- if found: say+ It is yours alone. Nobody can buy it or take it from you.
- if found and I.Kind3: news {Name} found something very rare in the sand of the arena: {I.Name}!

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
-< [Go back to the arena](#scene-arena)

# Scene: arena-lost
## Do:
- RingLost += 1
- mark 1
- tell GuardWon += 1
- Arena = 0
- Health = max(1, min(MaxHealth, Kept))
- prize = 100 * T.Level * T.Level
- mine = Attack + Defense * 2 + MaxHealth / 4
- theirs = T.Attack + T.Defense * 2 + T.MaxHealth / 4
- if theirs * 2 < mine: prize = prize / 4
- pay = max(1, prize / 10)
- theirs = max(1, prize / 5)
- Gold += pay
- tell if DefDay != {Day}: DefDay = {Day}; Defs = 0
- tell Defs += 1
- tell if Defs <= 5: Bank += {theirs}
- tell if Defs <= 5: say+ {Name} (level {Level}) challenged you in the arena, and lost. The arena puts {theirs} gold into your bank account.
- tell if Defs > 5: say+ {Name} (level {Level}) challenged you in the arena, and lost. You were paid for 5 fights today already.
- tell note {Day}|{Name} (level {Level}) challenged you, and lost.
- note You challenged {T.Name} (level {T.Level}), and lost.
>- {T.Name} was stronger today. Somebody helps you up, and you have the health you came with: {Health} of {MaxHealth}.
>+ For your courage the arena pays you {pay} gold.

## Choice:
-< [Go back to the arena](#scene-arena)

# Scene: arena-fled
## Do:
- RingRan += 1
- mark 1
- tell GuardWon += 1
- Arena = 0
- Health = max(1, min(MaxHealth, Kept))
- tell note {Day}|{Name} (level {Level}) challenged you, and ran away.
- note You challenged {T.Name} (level {T.Level}), and ran away.
> You jump over the wall of the ring. The crowd laughs, and somebody throws a shoe after you.

## Choice:
-< [Go back to the arena](#scene-arena)

# Thing: hair-pin
- Name: Lucky hair pin
- Level: 1
- Price: 400
- Crit: +3
- Luck: +2
- Story: It has opened forty doors, and one more, if you count the door of the church.

# Thing: sea-shell
- Name: Shell from the sea
- Level: 1
- Price: 900
- MaxHealth: +15
- Defense: +2
- Story: Hold it to your ear. Somebody far away is breathing, in and out, in and out.

# Thing: nico-key
- Name: Key of Nico
- Level: 1
- Price: 2500
- Attack: +6
- Crit: +4
- Luck: +3
- Story: It opens nothing. When people see a key, they show you what is locked.

# Thing: copper-ring
- Name: Copper ring
- Kind: common
- Level: 1
- Price: 40
- Attack: +2
- Story: Somebody scratched a name on the inside, and then scratched it out again.

# Thing: goat-bell
- Name: Goat bell
- Kind: common
- Level: 1
- Price: 40
- Luck: +1
- Story: The goat is gone. The bell still rings when something is behind you.

# Thing: rope-belt
- Name: Rope belt of Old Ben
- Kind: common
- Level: 1
- Price: 40
- Defense: +1
- Story: He says it saved his life once. He does not say how.

# Thing: baker-glove
- Name: Glove of a baker
- Kind: common
- Level: 1
- Price: 40
- MaxHealth: +4
- Story: It smells of bread. You feel better at once.

# Thing: wolf-tooth
- Name: Wolf tooth on a string
- Kind: common
- Level: 1
- Price: 60
- Crit: +2
- Story: It is not from a wolf that you killed. That one was bigger.

# Thing: tin-medal
- Name: Tin medal
- Kind: common
- Level: 4
- Price: 300
- Defense: +3
- Story: For courage, it says. It was found under a bed.

# Thing: nail-bracelet
- Name: Bracelet of nails
- Kind: common
- Level: 4
- Price: 300
- Attack: +5
- Story: A blacksmith made it for his daughter. She wore it only once, to a fight.

# Thing: toll-coin
- Name: Coin from the old bridge
- Kind: common
- Level: 4
- Price: 300
- Luck: +2
- Story: You spend it, and in the evening it is back in your pocket.

# Thing: blue-scarf
- Name: Blue scarf
- Kind: common
- Level: 4
- Price: 300
- MaxHealth: +9
- Story: A fisherman wore it for forty years. It is still a little wet.

# Thing: crow-feather
- Name: Feather of a crow
- Kind: common
- Level: 4
- Price: 350
- Crit: +2
- Luck: +1
- Story: The crow gave it to you. It wanted something for it, but you did not understand what.

# Thing: soldier-buckle
- Name: Buckle of a soldier
- Kind: common
- Level: 7
- Price: 1200
- Defense: +5
- Story: There is a hole in the middle. The soldier was lucky, or he was not.

# Thing: ember-ring
- Name: Ring with a hot stone
- Kind: common
- Level: 7
- Price: 1200
- Attack: +9
- Story: Your finger never gets cold. Snow melts where you put your hand.

# Thing: owl-whistle
- Name: Owl whistle
- Kind: common
- Level: 7
- Price: 1200
- Crit: +3
- Story: Nobody hears a sound. But every owl in the forest turns its head.

# Thing: salt-pouch
- Name: Little bag of salt
- Kind: common
- Level: 7
- Price: 1200
- MaxHealth: +16
- Story: Ghosts do not like it. Soup does.

# Thing: iron-anklet
- Name: Iron ring for the foot
- Kind: common
- Level: 10
- Price: 3500
- Defense: +8
- Story: It was made for a prisoner. He walked away, and nobody dared to stop him.

# Thing: giant-button
- Name: Button from the coat of a giant
- Kind: common
- Level: 10
- Price: 3500
- MaxHealth: +28
- Story: It is as big as a plate. Somewhere a giant is cold.

# Thing: war-braid
- Name: Braid of red hair
- Kind: common
- Level: 10
- Price: 3500
- Attack: +14
- Story: She won eleven wars. She cut her hair after the last one and opened a bakery.

# Thing: red-scarf
- Name: Red scarf
- Kind: good
- Level: 1
- Price: 250
- Crit: +3
- Luck: +1
- Story: Lucia lost one like this. When she sees it, she smiles and does not ask for it back.

# Thing: miner-lamp
- Name: Lamp of a miner
- Kind: good
- Level: 1
- Price: 250
- Attack: +3
- MaxHealth: +4
- Story: It burns without oil. The other miners did not want to touch it.

# Thing: spur
- Name: Spur of a knight
- Kind: good
- Level: 4
- Price: 1500
- Attack: +6
- Defense: +3
- Story: The other one is still on the knight. He says he does not mind.

# Thing: glass-earring
- Name: Earring of black glass
- Kind: good
- Level: 4
- Price: 1500
- Attack: +5
- Crit: +3
- Story: You hear the sea in it. There is no sea here.

# Thing: hermit-button
- Name: Button of the wise man
- Kind: good
- Level: 7
- Price: 6000
- Attack: +7
- Defense: +4
- Luck: +2
- Story: He gave it to you without a word, and then he laughed for an hour.

# Thing: drowned-watch
- Name: Watch from the pond
- Kind: good
- Level: 7
- Price: 6000
- Crit: +5
- MaxHealth: +12
- Story: It stopped at ten past three. Look at it before a fight, and it goes for a minute.

# Thing: dragon-scale
- Name: Small scale of a dragon
- Kind: good
- Level: 10
- Price: 18000
- Defense: +13
- MaxHealth: +16
- Story: It is warm in the morning. It is warmer when the wind comes from the mountain.

# Thing: executioner-hood
- Name: Glove of the hangman
- Kind: good
- Level: 10
- Price: 18000
- Attack: +18
- Crit: +4
- Story: He was a quiet man, and very kind to his cat.

# Thing: moon-amulet
- Name: Amulet of the half moon
- Kind: rare
- Level: 1
- Price: 2000
- Crit: +5
- Luck: +3
- MaxHealth: +6
- Story: The other half is missing. In some nights it pulls you in one direction, very softly.

# Thing: king-tooth
- Name: Golden tooth of a king
- Kind: rare
- Level: 4
- Price: 9000
- Attack: +12
- Defense: +6
- Luck: +2
- Story: He bit into an apple and lost it, and with it the war. People still tell it at the long table.

# Thing: sleepless-eye
- Name: The eye that never sleeps
- Kind: rare
- Level: 7
- Price: 35000
- Crit: +8
- Defense: +9
- Luck: +3
- Story: It is only a stone, everybody says. Everybody turns it around before they go to bed.

# Thing: storm-chain
- Name: Chain of the storm
- Kind: rare
- Level: 10
- Price: 90000
- Attack: +32
- Crit: +6
- Story: Forged in one night, on the hill, by somebody who was never seen again. Do not wear it under a tree.

# Thing: first-oak
- Name: Heart of the first oak
- Kind: rare
- Level: 10
- Price: 90000
- Defense: +22
- MaxHealth: +50
- Luck: +3
- Story: The forest grew around it. Since you carry it, the trees move their branches out of your way.

# Thing: last-candle
- Name: The Last Candle
- Kind: relic
- Candle: +1
- Gives: When you lose a fight, you stand up again with half of your health. Once a day.
- Story: It has burned since the first night of the world. Whoever carries it does not end in the dark.

# Thing: counting-ring
- Name: The Ring that Counts
- Kind: relic
- Counts: +1
- Gives: Every third hit is perfect, and a perfect hit counts four times.
- Story: It counts your enemies. It grows warm at two, and at three it glows.

# Thing: dragon-tear
- Name: The Tear of the First Dragon
- Kind: relic
- Tear: +1
- Gives: You get a part of your health back in every round of a fight.
- Story: She cried only once, for a child that was not hers. The stone is still hot.

# Thing: nobody-crown
- Name: The Crown of Nobody
- Kind: relic
- Crown: +1
- Gives: In every fight your enemy does not see you first. It cannot hit back in the first two rounds.
- Story: Every king who wore it is forgotten. You have already forgotten where you found it.

# Thing: left-hand
- Name: The Left Hand of the Thief
- Kind: relic
- Hand: +1
- Safe: +1
- Gives: You take double gold from every enemy, and nobody ever finds your bag.
- Story: It is a glove. You hope that it is a glove.

# Thing: arena-sand
- Name: Bottle of arena sand
- Kind: arenacommon
- Bound: 1
- Level: 1
- Defense: +2
- Story: Sand from the ring, with a little blood in it. Some of it is yours.

# Thing: arena-tooth
- Name: Tooth of a friend
- Kind: arenacommon
- Bound: 1
- Level: 1
- Attack: +3
- Story: You knocked it out, said sorry, and had a beer together. He wanted you to have it.

# Thing: arena-bell
- Name: Bell of the first round
- Kind: arenacommon
- Bound: 1
- Level: 3
- Luck: +2
- Crit: +2
- Story: It rings by itself when somebody near you is about to do something stupid.

# Thing: arena-wraps
- Name: Hand wraps of a champion
- Kind: arenacommon
- Bound: 1
- Level: 5
- Attack: +8
- Story: Grey with age and stiff with sweat. Nobody has ever washed them. It would be bad luck.

# Thing: arena-sponge
- Name: Sponge of the corner man
- Kind: arenacommon
- Bound: 1
- Level: 7
- MaxHealth: +25
- Story: He woke up four hundred fighters with it. Three of them thanked him.

# Thing: arena-laurel
- Name: Dry laurel crown
- Kind: arenagood
- Bound: 1
- Level: 2
- Attack: +6
- Defense: +3
- Story: The leaves fall off when you laugh. The winners of this ring never laughed much.

# Thing: arena-belt
- Name: Belt of the long count
- Kind: arenagood
- Bound: 1
- Level: 5
- MaxHealth: +30
- Defense: +6
- Story: Its first owner lay on the sand until the count of nine, forty times. He always got up at nine.

# Thing: arena-glove
- Name: Left glove of Old Ben
- Kind: arenagood
- Bound: 1
- Level: 8
- Attack: +16
- Crit: +4
- Story: He lost it in this ring when he was young, and never asked for it back. He says the right one was the good one.

# Thing: arena-medal
- Name: Medal of the first champion
- Kind: arenarare
- Kind3: 1
- Bound: 1
- Level: 1
- Attack: +10
- Defense: +5
- Luck: +3
- Story: Nobody knows the name any more. The face on the medal looks a little like whoever holds it.

# Thing: arena-roar
- Name: Roar of the crowd, in a shell
- Kind: arenarare
- Kind3: 1
- Bound: 1
- Level: 4
- Attack: +12
- Crit: +8
- MaxHealth: +20
- Story: Hold it to your ear before a fight. Two thousand people are shouting your name. They are all dead, and they still believe in you.

# Thing: arena-trunks
- Name: Trunks of the ghost who never lost
- Kind: arenarare
- Kind3: 1
- Bound: 1
- Level: 7
- Defense: +14
- MaxHealth: +40
- Luck: +4
- Story: He fought ninety times and was never hit. Then he walked out of the ring and through a wall. The trunks stayed.

# Thing: arena-gong
- Name: The golden gong
- Kind: arenarare
- Kind3: 1
- Bound: 1
- Level: 10
- Attack: +30
- Defense: +12
- Crit: +6
- Story: When it sounds, a fight is over. Whoever carries it decides when.

# Thing: cat-whisker
- Name: Whisker of the Boss
- Bound: 1
- Level: 1
- Luck: +3
- Crit: +2
- Story: She gave it. Nobody takes a whisker from the Boss. With it you feel things before they happen, like she does.

# Thing: iron-fish
- Name: The iron fish
- Bound: 1
- Level: 1
- Crit: +4
- Luck: +3
- Defense: +3
- Story: A mother made two of them, one for each child. It is not yours. It is only lent, and you have to bring it back.

# Thing: mother-spoon
- Name: The spoon
- Bound: 1
- Level: 1
- MaxHealth: +30
- Luck: +4
- Story: Everything tastes like more with it. It was in four prisons and one river. It has never been lost, only waited for.

# Item: knife
- Name: Knife
- Type: weapon
- Price: 80
- Attack: +4

# Item: hatchet
- Name: Small axe
- Type: weapon
- Price: 300
- Attack: +10

# Item: shortsword
- Name: Short sword
- Type: weapon
- Price: 900
- Attack: +20

# Item: mace
- Name: Hammer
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
- Name: Big spear
- Type: weapon
- Price: 30000
- Attack: +100

# Item: flamberge
- Name: Fire sword
- Type: weapon
- Price: 60000
- Attack: +130

# Item: padded
- Name: Thick coat
- Type: armour
- Price: 80
- Defense: +2

# Item: leather
- Name: Leather armour
- Type: armour
- Price: 300
- Defense: +5

# Item: ringmail
- Name: Ring armour
- Type: armour
- Price: 900
- Defense: +9

# Item: scale
- Name: Iron armour
- Type: armour
- Price: 2400
- Defense: +14

# Item: chain
- Name: Steel armour
- Type: armour
- Price: 6000
- Defense: +20

# Item: plate
- Name: Knight armour
- Type: armour
- Price: 14000
- Defense: +27

# Item: wyrmscale
- Name: Dragon armour
- Type: armour
- Price: 30000
- Defense: +35

# Item: runeplate
- Name: Magic armour
- Type: armour
- Price: 60000
- Defense: +44

# Action: strike
- Label: Hit
## Do:
- if Tear: heal = min(MaxHealth - Health, MaxHealth / 10); Health += heal
- if Tear and heal > 0: say+ The Tear is warm. You get {heal} health back.
- if Crown and B.Seen < 2: B.Seen += 1; stun = 1; say+ {B.Name} looks for you and sees nobody.
- if Hand and B.Twice == 0: B.Twice = 1; B.Gold += B.Gold
- dmg = max(1, Attack / 2 + random(0, Attack / 2) - B.Defense)
- crit = random(1, 100) <= min(40, 8 + Luck + Crit)
- if Counts: B.Count += 1
- if Counts and B.Count % 3 == 0: crit = 1
- if crit and not Counts: dmg = dmg * 2; say+ A perfect hit!
- if crit and Counts: dmg = dmg * 4; say+ The ring glows. A perfect hit, four times as hard!
- B.Health -= dmg
- say You hit {B.Name} for {dmg}.
- bite = Dog and random(1, 100) <= 25
- if bite: more = max(1, Attack / 6); B.Health -= more; say+ Your dog bites too, for {more}!

# Action: guard
- Label: Guard (you get hurt less, and a big hit misses you)
## Do:
- if Tear: heal = min(MaxHealth - Health, MaxHealth / 10); Health += heal
- if Tear and heal > 0: say+ The Tear is warm. You get {heal} health back.
- if Crown and B.Seen < 2: B.Seen += 1; stun = 1; say+ {B.Name} looks for you and sees nobody.
- if Hand and B.Twice == 0: B.Twice = 1; B.Gold += B.Gold
- guard = 1
- dmg = max(1, Attack / 4 - B.Defense / 2)
- B.Health -= dmg
- say You hold up your shield and hit {B.Name} for {dmg}.

# Action: cleave
- Label: Power hit ({Skill} left today)
- If: Path == 1 and Skill > 0
## Do:
- Skill -= 1
- dmg = max(2, Attack + random(0, Attack / 2) - B.Defense)
- B.Health -= dmg
- say+ You hit with everything you have. {B.Name} loses {dmg}!

# Action: bash
- Label: Shield hit. The enemy cannot hit back ({Skill} left today)
- If: Path == 2 and Skill > 0
## Do:
- Skill -= 1
- stun = 1
- dmg = max(1, Attack / 4 + random(0, Attack / 4) - B.Defense / 2)
- B.Health -= dmg
- say+ Your shield hits {B.Name} on the head for {dmg}.

# Action: vanish
- Label: Steal the gold and run ({Skill} left today)
- If: Path == 3 and Skill > 0 and B.Gold > 0 and Arena == 0
## Do:
- Skill -= 1
- take = B.Gold
- Gold += take
- say+ One step to the side, one quick hand, and you are gone with {take} gold.
- end flee

# Action: partner
- Label: Call {Love: Lucia|Daniel} ({Help} left today)
- If: Help > 0
## Do:
- Help = 0
- stun = 1
- dmg = max(2, Attack + Attack / 2 - B.Defense)
- B.Health -= dmg
- say+ A knife flies past your ear. "Did you miss me?" says {Love: Lucia|Daniel}. {B.Name} loses {dmg}!

# Action: potion
- Label: Drink a healing potion ({Potions} left)
- If: Potions > 0
## Do:
- Potions -= 1
- before = Health
- Health = min(MaxHealth, Health + MaxHealth / 2)
- say+ You drink. Your health goes up by {Health - before}.

# Action: flee
- Label: Run away
## Do:
- away = random(1, 100) <= 55 + Luck
- if away: say You run, and nobody follows you.
- if away: end flee
- say- You try to run, but {B.Name} is faster!

# Action: candle
- Who: rescue
- If: Candle > 0 and Lit != Day
## Do:
- Lit = Day
- Health = MaxHealth / 2
- say+ It is dark. Then somebody lights a candle. You stand up again with {Health} health!

# Action: enemy
- Who: opponent
## Do:
- heavy = B.Wind
- B.Wind = 0
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- turned = heavy and guard
- back = max(2, Attack - B.Defense)
- if turned: B.Health -= back
- if turned: say+ The big hit misses you! You hit back for {back}.
- if turned: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if heavy: hit = hit * 2
- if guard: hit = max(1, hit / 3)
- Health -= hit
- if heavy: say- A big hit! {B.Name} takes {hit} from you.
- if not heavy: say {B.Name} hits you for {hit}.
- if Health > 0 and random(1, 100) <= 30: B.Wind = 1
- if B.Wind: say- {B.Name} gets ready for a big hit. Guard now!

# Action: venom
- Who: opponent
## Do:
- if B.Venom > 0: burn = max(1, MaxHealth / 14)
- if B.Venom > 0: Health -= burn
- if B.Venom > 0: say- The poison takes {burn} from you.
- if B.Venom > 0: B.Venom -= 1
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} bites you for {hit}.
- bitten = not guard and B.Venom == 0 and random(1, 100) <= 35
- if bitten: B.Venom = 3
- if bitten: say- You are poisoned! Guard, and it cannot bite you.

# Action: thief
- Who: opponent
## Do:
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- grab = B.Stole == 0 and Gold > 0 and random(1, 100) <= 30
- loot = min(Gold, 25 * Level + Gold / 5)
- if grab: Gold -= loot
- if grab: B.Gold += loot
- if grab: B.Stole = 1
- if grab: say- {B.Name} steals {loot} gold from you! Win, and you get it back.
- if grab: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.

# Action: regrow
- Who: opponent
## Do:
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.
- mend = max(1, B.Attack / 5)
- if B.Health > 0: B.Health += mend
- if B.Health > 0: say It gets {mend} health back. Hit hard, and finish it fast.

# Action: drain
- Who: opponent
## Do:
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- if B.Health > 0: B.Health += hit / 2
- say- {B.Name} takes {hit} health from you, and gets stronger.

# Action: fury
- Who: opponent
## Do:
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- if B.Full == 0: B.Full = B.Health + 1
- wild = B.Wild == 0 and B.Health * 2 < B.Full
- if wild: B.Wild = 1
- if wild: B.Attack += B.Attack / 5
- if wild: say- {B.Name} is hurt and very angry. It hits harder now.
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if guard: hit = max(1, hit / 3)
- Health -= hit
- say {B.Name} hits you for {hit}.

# Action: frost
- Label: Throw the ice water (it makes the enemy weaker, only once)
- If: Frost > 0
## Do:
- Frost -= 1
- B.Wind = 0
- B.Attack -= B.Attack / 5
- say+ The bottle breaks on {B.Name}. Now it is slow and weak.

# Action: firebreath
- Who: opponent
## Do:
- shrug = stun and random(1, 2) == 1
- if shrug: say {B.Name} shakes its head. It is too big to be stopped for long.
- if shrug: stun = 0
- if stun: say {B.Name} cannot hit back.
- if stun: stop
- fire = B.Wind
- B.Wind = 0
- hit = max(1, B.Attack / 2 + random(0, B.Attack / 2) - Defense)
- if fire: hit = hit + B.Attack / 2
- if guard: hit = max(1, hit / 3)
- if fire and guard: hit = max(1, hit / 2)
- Health -= hit
- if fire and guard: say+ Fire everywhere! But you are behind your shield, and lose only {hit}.
- if fire and not guard: say- FIRE! You lose {hit}.
- if not fire: say {B.Name} hits you for {hit}.
- if Health > 0 and random(1, 100) <= 30: B.Wind = 1
- if B.Wind and Lore >= 2: say- It breathes in, and its chest shines. The fire is coming. Guard now!
- if B.Wind and Lore < 2: say- It breathes in, and its chest shines.

# Opponent: sleeper
- Name: A sleeping player
- Photo: dragon/fighter
- Health: 20
- Attack: 5
- Defense: 1
- Description: {B.Name} jumps up with a sword in the hand.

# Opponent: duelist
- Name: A player
- Photo: dragon/fighter
- Health: 20
- Attack: 5
- Defense: 1
- Description: {B.Name} steps into the ring and lifts a hand to the crowd.

# Opponent: spar9
- Name: Your friend, with a wooden sword
- Group: spar
- Level: 1
- Health: 420
- Attack: 135
- Defense: 28
- Gold: 0
- Experience: 900
- Description: "Do not be polite," says Old Ben.

# Opponent: spar12
- Name: Your friend, with a wooden sword
- Group: spar
- Level: 12
- Health: 620
- Attack: 215
- Defense: 45
- Gold: 0
- Experience: 2000
- Description: "Do not be polite," says Old Ben.

# Opponent: wyrm
- Name: The dragon
- Photo: dragon/dragon
- Level: 12
- Health: 2200
- Attack: 340
- Defense: 55
- Gold: 50000
- Experience: 0
- Action: firebreath
- Description: "Another one," says the dragon. "I am still hungry."

# Opponent: ashhunter
- Name: Red monk
- Photo: dragon/monk
- Action: thief
- Health: 130
- Attack: 50
- Defense: 6
- Gold: 300
- Experience: 260
- Description: He smiles. That is the worst thing about him.

# Opponent: ashpriest
- Name: The high monk
- Photo: dragon/monk
- Action: drain
- Health: 330
- Attack: 108
- Defense: 16
- Gold: 1500
- Experience: 1600
- Description: He turns around. Fire burns in both of his hands.

# Opponent: rival3
- Name: The man in black
- Photo: dragon/rogue
- Group: rival
- Level: 3
- Health: 60
- Attack: 30
- Defense: 5
- Experience: 270
- Description: He is very sure of himself.

# Opponent: rival6
- Name: The man in black
- Photo: dragon/rogue
- Group: rival
- Level: 6
- Health: 170
- Attack: 78
- Defense: 15
- Experience: 1080
- Description: He is very sure of himself.

# Opponent: rival9
- Name: The man in black
- Photo: dragon/rogue
- Group: rival
- Level: 9
- Health: 360
- Attack: 150
- Defense: 30
- Experience: 2430
- Description: He is very sure of himself.

# Opponent: rival12
- Name: The man in black
- Photo: dragon/rogue
- Group: rival
- Level: 12
- Health: 620
- Attack: 250
- Defense: 48
- Experience: 4320
- Description: He is very sure of himself.

# Opponent: rat
- Name: Giant rat
- Photo: dragon/rat
- Group: wood
- Level: 1
- Health: 16
- Attack: 8
- Defense: 0
- Gold: 26
- Experience: 10
- Description: It is as big as a dog, and it is not afraid of you.

# Opponent: hound
- Name: Wild dog
- Photo: dragon/wolf
- Group: wood
- Level: 1
- Health: 18
- Attack: 8
- Defense: 0
- Gold: 30
- Experience: 12
- Description: It has not eaten for days.

# Opponent: toad
- Name: Poison toad
- Photo: dragon/toad
- Action: venom
- Group: wood
- Level: 1
- Health: 21
- Attack: 8
- Defense: 0
- Gold: 34
- Experience: 14
- Description: Do not let it bite you.

# Opponent: wolf
- Name: Grey wolf
- Photo: dragon/wolf
- Action: fury
- Group: wood
- Level: 2
- Health: 31
- Attack: 16
- Defense: 2
- Gold: 60
- Experience: 26
- Description: It walks around you, slowly.

# Opponent: cutpurse
- Name: Thief
- Photo: dragon/rogue
- Action: thief
- Group: wood
- Level: 2
- Health: 36
- Attack: 17
- Defense: 2
- Gold: 70
- Experience: 30
- Description: He looks at your pockets, not at your face.

# Opponent: boar
- Name: Wild boar
- Photo: dragon/boar
- Action: fury
- Group: wood
- Level: 2
- Health: 42
- Attack: 18
- Defense: 2
- Gold: 80
- Experience: 34
- Description: You are in its garden.

# Opponent: lurker
- Name: Swamp monster
- Photo: dragon/toad
- Group: wood
- Level: 3
- Health: 55
- Attack: 28
- Defense: 4
- Gold: 128
- Experience: 60
- Description: Something wet and very big comes out of the mud.

# Opponent: bandit
- Name: Robber
- Photo: dragon/rogue
- Action: thief
- Group: wood
- Level: 3
- Health: 65
- Attack: 29
- Defense: 4
- Gold: 150
- Experience: 70
- Description: "Your gold or your life," he says. He wants both.

# Opponent: spider
- Name: Giant spider
- Photo: dragon/spider
- Action: venom
- Group: wood
- Level: 3
- Health: 74
- Attack: 30
- Defense: 4
- Gold: 172
- Experience: 80
- Description: Now you know why there are no birds here.

# Opponent: deserter
- Name: Lost soldier
- Photo: dragon/knight
- Group: wood
- Level: 4
- Health: 88
- Attack: 41
- Defense: 7
- Gold: 255
- Experience: 128
- Description: He does not know that the war is over.

# Opponent: troll
- Name: Forest troll
- Photo: dragon/ogre
- Action: regrow
- Group: wood
- Level: 4
- Health: 104
- Attack: 44
- Defense: 7
- Gold: 300
- Experience: 150
- Description: It smells like an old wet dog.

# Opponent: owl
- Name: Giant owl
- Photo: dragon/bird
- Group: wood
- Level: 4
- Health: 120
- Attack: 46
- Defense: 7
- Gold: 345
- Experience: 172
- Description: It comes from above, without a sound.

# Opponent: robber
- Name: Grave robber
- Photo: dragon/rogue
- Action: thief
- Group: wood
- Level: 5
- Health: 133
- Attack: 58
- Defense: 10
- Gold: 468
- Experience: 255
- Description: "You did not see me here," he says.

# Opponent: wight
- Name: Skeleton
- Photo: dragon/skeleton
- Action: drain
- Group: wood
- Level: 5
- Health: 156
- Attack: 62
- Defense: 10
- Gold: 550
- Experience: 300
- Description: It wants its sword back. You do not have it.

# Opponent: bear
- Name: Horned bear
- Photo: dragon/bear
- Action: fury
- Group: wood
- Level: 5
- Health: 179
- Attack: 65
- Defense: 10
- Gold: 632
- Experience: 345
- Description: It stands up. And up. And up.

# Opponent: ogre
- Name: Ogre
- Photo: dragon/ogre
- Action: regrow
- Group: wood
- Level: 6
- Health: 187
- Attack: 77
- Defense: 14
- Gold: 808
- Experience: 468
- Description: "Lunch!" it says. It means you.

# Opponent: crone
- Name: Witch
- Photo: dragon/witch
- Group: wood
- Level: 6
- Health: 221
- Attack: 82
- Defense: 14
- Gold: 950
- Experience: 550
- Description: She knows your name. How does she know your name?

# Opponent: ironboar
- Name: Iron boar
- Photo: dragon/boar
- Action: fury
- Group: wood
- Level: 6
- Health: 254
- Attack: 86
- Defense: 14
- Gold: 1092
- Experience: 632
- Description: Arrows break on its skin.

# Opponent: hag
- Name: Swamp witch
- Photo: dragon/witch
- Group: wood
- Level: 7
- Health: 255
- Attack: 99
- Defense: 18
- Gold: 1275
- Experience: 808
- Description: She needs one more thing for her soup.

# Opponent: knight
- Name: Black knight
- Photo: dragon/knight
- Group: wood
- Level: 7
- Health: 299
- Attack: 106
- Defense: 18
- Gold: 1500
- Experience: 950
- Description: He does not say hello.

# Opponent: lizard
- Name: Stone lizard
- Photo: dragon/lizard
- Action: venom
- Group: wood
- Level: 7
- Health: 343
- Attack: 111
- Defense: 18
- Gold: 1725
- Experience: 1092
- Description: You sat on a stone. The stone opens one eye.

# Opponent: wraith
- Name: Ghost
- Photo: dragon/ghost
- Action: drain
- Group: wood
- Level: 8
- Health: 332
- Attack: 125
- Defense: 23
- Gold: 1955
- Experience: 1275
- Description: You can see the trees behind it. And through it.

# Opponent: ettin
- Name: Hungry giant
- Photo: dragon/ogre
- Group: wood
- Level: 8
- Health: 390
- Attack: 131
- Defense: 23
- Gold: 2300
- Experience: 1500
- Description: It has eaten a horse today. It is still hungry.

# Opponent: alpha
- Name: Blood wolf
- Photo: dragon/wolf
- Action: fury
- Group: wood
- Level: 8
- Health: 448
- Attack: 138
- Defense: 23
- Gold: 2645
- Experience: 1725
- Description: The king of the wolves. The others only watch.

# Opponent: bonelord
- Name: King of bones
- Photo: dragon/skeleton
- Action: drain
- Group: wood
- Level: 9
- Health: 420
- Attack: 151
- Defense: 28
- Gold: 2890
- Experience: 1955
- Description: He has been dead for 300 years, and he is still angry.

# Opponent: harpy
- Name: Storm bird
- Photo: dragon/bird
- Group: wood
- Level: 9
- Health: 494
- Attack: 159
- Defense: 28
- Gold: 3400
- Experience: 2300
- Description: It screams, and the wind gets stronger.

# Opponent: giant
- Name: Cave giant
- Photo: dragon/ogre
- Group: wood
- Level: 9
- Health: 568
- Attack: 167
- Defense: 28
- Gold: 3910
- Experience: 2645
- Description: The trees move. Then you see that it is a leg.

# Opponent: stalker
- Name: Shadow fighter
- Photo: dragon/rogue
- Group: wood
- Level: 10
- Health: 520
- Attack: 181
- Defense: 34
- Gold: 4165
- Experience: 2890
- Description: Your own shadow stands up and takes a sword.

# Opponent: whelp
- Name: Young dragon
- Photo: dragon/lizard
- Group: wood
- Level: 10
- Health: 611
- Attack: 190
- Defense: 34
- Gold: 4900
- Experience: 3400
- Description: It is small, angry, and already hot.

# Opponent: champion
- Name: Cursed hero
- Photo: dragon/knight
- Group: wood
- Level: 10
- Health: 702
- Attack: 199
- Defense: 34
- Gold: 5635
- Experience: 3910
- Description: He wanted to kill the dragon too.

# Opponent: acolyte
- Name: Fire monk
- Photo: dragon/monk
- Group: wood
- Level: 11
- Health: 629
- Attack: 213
- Defense: 40
- Gold: 5780
- Experience: 4080
- Description: His eyes burn. Really.

# Opponent: trollking
- Name: King of the trolls
- Photo: dragon/ogre
- Action: regrow
- Group: wood
- Level: 11
- Health: 741
- Attack: 224
- Defense: 40
- Gold: 6800
- Experience: 4800
- Description: Ten trolls carry his chair. He does not need it.

# Opponent: ashwraith
- Name: Fire ghost
- Photo: dragon/ghost
- Action: drain
- Group: wood
- Level: 11
- Health: 853
- Attack: 235
- Defense: 40
- Gold: 7820
- Experience: 5520
- Description: It is cold and hot at the same time.

# Opponent: cultist
- Name: Servant of the dragon
- Photo: dragon/monk
- Group: wood
- Level: 12
- Health: 751
- Attack: 246
- Defense: 47
- Gold: 7650
- Experience: 5525
- Description: "My master will like you," he says. "With salt."

# Opponent: golem
- Name: Fire giant
- Photo: dragon/golem
- Group: wood
- Level: 12
- Health: 884
- Attack: 260
- Defense: 47
- Gold: 9000
- Experience: 6500
- Description: A man of stone, with fire inside.

# Opponent: basilisk
- Name: Giant snake
- Photo: dragon/lizard
- Action: venom
- Group: wood
- Level: 12
- Health: 1017
- Attack: 273
- Defense: 47
- Gold: 10350
- Experience: 7475
- Description: Do not look into its eyes. Too late.

# Opponent: crawler
- Name: Cave spider
- Photo: dragon/spider
- Action: venom
- Group: mine
- Level: 4
- Health: 156
- Attack: 53
- Defense: 9
- Gold: 600
- Experience: 240
- Gems: 1
- Description: It has too many legs, and they are all running to you.

# Opponent: goblin
- Name: Goblin chief
- Photo: dragon/ogre
- Action: thief
- Group: mine
- Level: 5
- Health: 234
- Attack: 73
- Defense: 12
- Gold: 1100
- Experience: 480
- Gems: 1
- Description: He has a cooking pot on his head, and he wears it well.

# Opponent: ghoul
- Name: Dead miner
- Photo: dragon/skeleton
- Action: regrow
- Group: mine
- Level: 6
- Health: 332
- Attack: 99
- Defense: 16
- Gold: 1900
- Experience: 880
- Gems: 1
- Description: He never stopped working.

# Opponent: crystal
- Name: Crystal spider
- Photo: dragon/spider
- Action: venom
- Group: mine
- Level: 7
- Health: 448
- Attack: 126
- Defense: 20
- Gold: 3000
- Experience: 1520
- Gems: 1
- Description: It is beautiful. That does not help you.

# Opponent: digger
- Name: Stone man
- Photo: dragon/golem
- Group: mine
- Level: 8
- Health: 585
- Attack: 157
- Defense: 25
- Gold: 4600
- Experience: 2400
- Gems: 1
- Description: He cannot see you. But he hears your heart.

# Opponent: slag
- Name: Lava man
- Photo: dragon/golem
- Group: mine
- Level: 9
- Health: 741
- Attack: 190
- Defense: 30
- Gold: 6800
- Experience: 3680
- Gems: 1
- Description: The floor stands up.

# Opponent: horror
- Name: Ghost of the mine
- Photo: dragon/ghost
- Action: drain
- Group: mine
- Level: 10
- Health: 916
- Attack: 228
- Defense: 36
- Gold: 9800
- Experience: 5440
- Gems: 1
- Description: Your lamp goes out. Something breathes beside you.

# Opponent: wyrmling
- Name: Small dragon
- Photo: dragon/lizard
- Group: mine
- Level: 11
- Health: 1112
- Attack: 269
- Defense: 42
- Gold: 13600
- Experience: 7680
- Gems: 1
- Description: It sleeps on gold, and you have just stepped on a coin.

# Opponent: keeper
- Name: Guardian of the mine
- Photo: dragon/golem
- Group: mine
- Level: 12
- Health: 1326
- Attack: 312
- Defense: 49
- Gold: 18000
- Experience: 10400
- Gems: 1
- Description: It was here before the mine. It will be here after you.

# Opponent: master1
- Name: Emma, who looks after the sheep
- Photo: dragon/fighter
- Group: master
- Level: 1
- Health: 42
- Attack: 12
- Defense: 1
- Gold: 0
- Experience: 0
- Description: She has fought wolves with a stick since she was nine.

# Opponent: master2
- Name: Peter from the mill
- Photo: dragon/fighter
- Group: master
- Level: 2
- Health: 84
- Attack: 25
- Defense: 4
- Gold: 0
- Experience: 0
- Description: He carries two bags of flour under each arm.

# Opponent: master3
- Name: Rosa of the town guard
- Photo: dragon/fighter
- Group: master
- Level: 3
- Health: 150
- Attack: 40
- Defense: 7
- Gold: 0
- Experience: 0
- Description: She has ended every fight in the tavern for ten years.

# Opponent: master4
- Name: Tim, the dancer
- Photo: dragon/fighter
- Group: master
- Level: 4
- Health: 240
- Attack: 59
- Defense: 11
- Gold: 0
- Experience: 0
- Description: First you have to hit him.

# Opponent: master5
- Name: Sister Maria
- Photo: dragon/fighter
- Group: master
- Level: 5
- Health: 360
- Attack: 83
- Defense: 15
- Gold: 0
- Experience: 0
- Description: She says sorry before she hits you.

# Opponent: master6
- Name: Viktor, the guard
- Photo: dragon/fighter
- Group: master
- Level: 6
- Health: 510
- Attack: 109
- Defense: 20
- Gold: 0
- Experience: 0
- Description: He has thirty scars, and a story for each one.

# Opponent: master7
- Name: Elena, the best sword in town
- Photo: dragon/fighter
- Group: master
- Level: 7
- Health: 690
- Attack: 139
- Defense: 25
- Gold: 0
- Experience: 0
- Description: She has never lost. She will tell you.

# Opponent: master8
- Name: Frank, the old soldier
- Photo: dragon/fighter
- Group: master
- Level: 8
- Health: 900
- Attack: 172
- Defense: 31
- Gold: 0
- Experience: 0
- Description: He is slow. His sword is not.

# Opponent: master9
- Name: Lady Helen, the knight
- Photo: dragon/knight
- Group: master
- Level: 9
- Health: 1140
- Attack: 209
- Defense: 37
- Gold: 0
- Experience: 0
- Description: There is not one scratch on her armour.

# Opponent: master10
- Name: Silent Max
- Photo: dragon/fighter
- Group: master
- Level: 10
- Health: 1410
- Attack: 250
- Defense: 44
- Gold: 0
- Experience: 0
- Description: Nobody has ever heard him speak.

# Opponent: master11
- Name: Old Ben
- Photo: dragon/fighter
- Group: master
- Level: 11
- Health: 1710
- Attack: 293
- Defense: 51
- Gold: 0
- Experience: 0
- Description: He puts his tea down. He has waited for this day.
