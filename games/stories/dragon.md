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

# Screen
- meter Health|{Health}|{MaxHealth}
- chips {Level} Level, {Gold} Gold, {Bank} Bank, {Fights} Fights left, {Potions} Potions

# Players
- Card: Level, MaxHealth, Attack, Defense, Gold, Kills, Renown, Rested, Struck, Gift, Given, Quiet, Days
- Rank: T.Renown * 1000000 + T.Level * 10000 + T.Kills
- Score: Kills * 10 + (Level - 1) * Level * 100 + Renown * 20000
- Total: Earned = Gold + Bank
- Active: T.Days > 0 and (T.Kills >= 3 or T.Level > 1 or T.Renown > 0)
- List: {place}. {T.Name}: level {T.Level}, {T.Level: Beginner|Walker|Fighter|Hunter|Soldier|Captain|Knight|Champion|Hero|Master|Legend|Dragon hunter}{", dragon killed" * (T.Renown > 0)}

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
- Help = Partner
- Mood = random(1, 4)
- Raids = 2
- Tried = 0
- Chain = 0
- Job = 1 + Day % 3
- JobDone = 0
- Bounty = 3 + Level / 2
- BountyPaid = 0
- if Bank >= 20: more = min(Bank / 20, 500 * Level); Bank += more; say+ Your gold in the bank has grown by {more}.
- if Health < MaxHealth: Health = MaxHealth; say+ You slept well, and nothing hurts any more. You have full health.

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
- [Your bag. {things} of 8 things in it](#scene-bag)
- [The news board. News, best players and a job for today](#scene-board)
- [The market. Buy and sell between players](#scene-market) if shared
- [The post office. Private letters to other players](#scene-post) if shared
- [The camp. Rob players who sleep outside](#scene-fields) if shared
- [The old mine. Strong monsters, and gems](#scene-mine) if Level >= 4
- [The wise man. He makes you stronger for gems](#scene-hermit) if Gems > 0 or Level >= 4
- [The Hall of Heroes. The best of all players](#scene-hall) if shared
- [The old gate. It opens when enough players come](#scene-gate) if shared
- [The mountain. Fight the dragon](#scene-peak) if Level >= 12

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
- [Something moves in front of you!](#fight-wood) -> win:#scene-wood-won; lose:#scene-slain; flee:#scene-darkwood

# Scene: wood-won
## Do:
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
- [Protect the boy](#opponent-ashhunter) -> win:#scene-tale-boy-won; lose:#scene-slain; flee:#scene-darkwood
- [Walk away](#scene-darkwood)

# Scene: tale-boy-won
## Do:
- Tale = 2
- Lore += 1
- Defense += 3
- Kills += 1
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
- [Attack the monk](#opponent-ashpriest) -> win:#scene-tale-shrine-won; lose:#scene-slain; flee:#scene-darkwood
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
## View:
- photo dragon/mine
>|orange THE OLD MINE
> Nobody works here any more. The monsters down there are stronger than in the forest, but some of them have gems. Each time you go down costs 2 fights. Health {Health} of {MaxHealth}. Fights left today: {Fights}. Gems: {Gems}.

## Choice:
- [Take a lamp and go down (2 fights)](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine
- [Drink a healing potion ({Potions} left)](#scene-mine-rest) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town](#scene-square)

# Scene: mine-rest
> The potion tastes bad, but it helps.
## Do:
- pause 1.5
- say+ You drank a healing potion. Health {Health} of {MaxHealth}. You have {Potions} left.
- pause 2
- go #scene-mine

# Scene: mine-won
## Do:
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
- [Go deeper (2 fights)](#fight-mine) if Fights > 1 do Fights -= 2 -> win:#scene-mine-won; lose:#scene-slain; flee:#scene-mine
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
- if Level == 2: say New: things happen in the forest now. Look for the smoke.
- if Level == 3: say New: the shops can make your weapon and your armour better.
- if Level == 4: say+ New: the old mine is open. The monsters there have gems, and the wise man makes you stronger for them.
- if Level == 5 or Level == 10: say+ New: you can use your special move one more time each day.
- if Level == 12: say+ "There is nobody left who can teach you," says Old Ben. "Go up the mountain. Kill the dragon."

## Choice:
-< [Go back to town](#scene-square)

# Scene: humbled
## Do:
- Health = max(1, MaxHealth / 4)
> You lie on the ground and look at the sky. "Not bad," says Old Ben. "Buy something better in the shops and try again tomorrow."

## Choice:
-< [Go back to town](#scene-square)

# Scene: weapons
## View:
- photo dragon/weapons
>|cyan THE WEAPON SHOP
> You carry {Gold} gold, and there is {Bank} in the bank. The shop pays half of the price for an old weapon.

## Choice:
- [Sell my weapon](#scene-weapons-sell) if owned(weapon) > 0
- [Knife: attack +4 (80 gold)](#item-knife) if Level < 3
- [Small axe: attack +10 (300 gold)](#item-hatchet)
- [Short sword: attack +20 (900 gold)](#item-shortsword)
- [Hammer: attack +34 (2400 gold)](#item-mace)
- [Long sword: attack +52 (6000 gold)](#item-longsword)
- [War axe: attack +74 (14000 gold)](#item-waraxe)
- [Big spear: attack +100 (30000 gold)](#item-halberd)
- [Fire sword: attack +130 (60000 gold)](#item-flamberge)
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
> You fight with this now: {I.Name}. It gives you {I.Gives}. Without it you fight with your bare hands until you buy another weapon.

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

## Choice:
- [Sell my armour](#scene-armour-sell) if owned(armour) > 0
- [Thick coat: defense +2 (80 gold)](#item-padded) if Level < 3
- [Leather armour: defense +5 (300 gold)](#item-leather)
- [Ring armour: defense +9 (900 gold)](#item-ringmail)
- [Iron armour: defense +14 (2400 gold)](#item-scale)
- [Steel armour: defense +20 (6000 gold)](#item-chain)
- [Knight armour: defense +27 (14000 gold)](#item-plate)
- [Dragon armour: defense +35 (30000 gold)](#item-wyrmscale)
- [Magic armour: defense +44 (60000 gold)](#item-runeplate)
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
> You have {things} of 8 things with you. Each of them works while it is in your bag, two of the same work only once. Who robs you in the camp takes one of them. Choose one to look at it.
## Do:
- if things == 0: say There is nothing in it yet. Win fights in the forest and look on the ground.
- if waiting: say- Something still waits for a place in your bag.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting

## Bag:
- [{I.Name}. {I.Gives}](#scene-bag-look)

## Choice:
-< [Go back to town](#scene-square)

# Scene: bag-look
## View:
- title {I.Name}
>|yellow {I.Name}
> {I.Story}
>+ It gives you: {I.Gives}.
## Do:
- if Level < I.Level: say- It does nothing yet. It works from level {I.Level}.

## Choice:
-< [Look at the other things](#scene-bag)
- [Throw it away, for always](#scene-bag-gone)
-< [Go back to town](#scene-square)

# Scene: bag-gone
## Do:
- throw
- if got: say You throw it away: {I.Name}. After a few steps you look back. It is gone already.
- if not got: say There is nothing to throw away.

## Choice:
-< [Look at the other things](#scene-bag)
-< [Go back to town](#scene-square)

# Scene: bagfull
## Do:
- hold
- if not got: go #scene-bag
> You hold it in your hand: {I.Name} ({I.Gives}). Your bag has room for 8 things. What do you leave behind?

## Bag:
- [Leave this behind: {I.Name}. {I.Gives}](#scene-bag-gone)

## Choice:
- [Leave the new one behind](#scene-bag-gone) do hold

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
- [Rat race. Bet on a rat ({Races} left today)](#scene-ratpick) if Races > 0
- [Dice. Play for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Arm wrestling. Try to beat Big Bob for {30 * Level} gold](#scene-arm) if Arm == 0 and Gold >= 30 * Level do Arm = 1
- [Listen to the music](#scene-bard) if Song == 0 do Song = 1
- [Your chest upstairs. {stored} of 30 things in it](#scene-chest) if Chest
- [Rent a chest for your things ({10 * Level * Level} gold a day)](#scene-chest-rent) if Chest == 0
- [Sit down and talk with other players](#scene-table) if shared
- [Buy somebody a drink and ask for advice (2 gold)](#scene-rumour) if Gold >= 2 do Gold -= 2
- [Sleep here. Nobody can rob you, and you get 3 more fights tomorrow ({15 * Level} gold)](#scene-inn-room) if Rested == 0 and not Married and not Home and Gold >= 15 * Level do Gold -= 15 * Level; Rested = 1
-< [Go back to town](#scene-square)

# Scene: chest-rent
> A long room under the roof, with thirty chests and one very old woman who has the keys. "{10 * Level * Level} gold a day," she says. "I take it from your bank account every day, so you do not have to think of it. The price grows with your level."
>
> "Nobody steals from my chests. But things in a chest do not help you in a fight. And if you owe me the rent for a week, I sell your things for almost nothing. After two weeks the rest is gone."

## Choice:
- [Take the chest. The first day costs {10 * Level * Level} gold](#scene-chest) if Gold >= 10 * Level * Level do Gold -= 10 * Level * Level; Chest = 1; Owe = 0; Ahead = 0
-< [Go back to the bar](#scene-inn)

# Scene: chest
## View:
- title Your chest
>|yellow YOUR CHEST
> There are {stored} of 30 things in your chest, and {things} of 8 in your bag. The rent is {10 * Level * Level} gold a day.
## Do:
- if Ahead > 0: say It is paid for {Ahead} more days.
- if Owe > 0: say- It is locked. You owe the rent for {Owe} days: {Owe * 10 * Level * Level} gold. After 14 days everything in it is lost.

## Choice:
- [Pay what I owe ({Owe * 10 * Level * Level} gold)](#scene-chest-paid) if Owe > 0 and Gold >= Owe * 10 * Level * Level do Gold -= Owe * 10 * Level * Level; Owe = 0
- [Pay one week ahead ({70 * Level * Level} gold)](#scene-chest-ahead) if Owe == 0 and Ahead <= 23 and Gold >= 70 * Level * Level do Gold -= 70 * Level * Level; Ahead += 7

## Bag:
- [Put in: {I.Name}. {I.Gives}](#scene-chest) if Owe == 0 and stored < 30 do store

## Chest:
- [Take out: {I.Name}. {I.Gives}](#scene-chest) if Owe == 0 do fetch

## Choice:
- [Give the chest back](#scene-inn) if stored == 0 and Owe == 0 do Chest = 0; Ahead = 0
-< [Go back to the bar](#scene-inn)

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
- if not Married and not Home: Heart = min(8, Heart + 1)
- gain = 5 * Level * (1 + min(Heart, 5))
- Experience += gain
- say+ {"<3 " * min(Heart, 8)} Experience +{gain}.
- if Married or Home: go #scene-evening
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

# Scene: evening
## Do:
- Health = MaxHealth
- Fights += 2
- r = random(1, 5)
- if r == 1: say You cook together. The soup is terrible. You eat all of it.
- if r == 2: say {Love: Lucia|Daniel} teaches you a card trick. Now you know how you lost all those games.
- if r == 3: say You dance in the kitchen, without music.
- if r == 4: say You look at the sea on an old map, and choose a name for the boat.
- if r == 5: say You both fall asleep by the fire. The best evening of the week.
- say+ Full health, and you can fight 2 more times today.

## Choice:
-< [Go back to the bar](#scene-inn)

# Scene: bar
## View:
- title {Love: Lucia|Daniel}
## Do:
- if SatDay != Day: SatDay = Day; Words = 3; Cups = 3; Lies = 1; Ate = 0; Petal = 0
- if Trust >= 25 and Present == 0: go #scene-present1
- if Trust >= 60 and Present == 1: go #scene-present2
- r = random(1, 6)
- if r == 1 and Nick == 0: say "Sit," says {Love: Lucia|Daniel}. "The chair next to you is taken. By the cat."
- if r == 1 and Nick: say "{Nick: Boots|Captain|Trouble}! Sit," says {Love: Lucia|Daniel}. "Not there. That is the chair of the cat."
- if r == 2: say {Love: Lucia|Daniel} puts a glass in front of you before you have said a word.
- if r == 3: say "You are late," says {Love: Lucia|Daniel}. You did not know that you had to be somewhere.
- if r == 4 and Health < MaxHealth / 2: say {Love: Lucia|Daniel} looks at you. "What did you do today? Fall down the mountain?"
- if r == 4 and Health >= MaxHealth / 2: say {Love: Lucia|Daniel} looks at you. "You look good today. Did somebody wash you?"
- if r == 5: say {Love: Lucia|Daniel} is telling two farmers how {Love: she|he} once fought a shark. The shark gets bigger while you listen.
- if r == 6 and Road < 6: say {Love: Lucia|Daniel} is looking at an old picture. When {Love: she|he} sees you, {Love: she|he} puts it away and smiles.
- if r == 6 and Road >= 6: say Nico is showing the cat how to open a lock. The cat is better at it than Big Bob.
>
> Friendship [{"#" * min(10, Trust / 10)}{"-" * (10 - min(10, Trust / 10))}] {1 + min(4, Trust / 20): You hardly know each other|You like each other|Good friends|Very good friends|Nothing can come between you two}.
## Do:
- if Road < 6 and Trust < 10 + 15 * Road: say Something is on the mind of {Love: Lucia|Daniel}. But {Love: she|he} does not know you well enough yet.

## Choice:
- [{Love: Lucia|Daniel} has something for you: "I got a strange letter today."](#scene-road) if Road == 0 and Trust >= 10 and RoadDay != Day
- [{Love: Lucia|Daniel} has something for you: "The bridge. Tonight. Are you coming?"](#scene-road) if Road == 1 and Trust >= 25 and RoadDay != Day
- [{Love: Lucia|Daniel} has something for you: "Do you own nice clothes?"](#scene-road) if Road == 2 and Trust >= 40 and RoadDay != Day
- [{Love: Lucia|Daniel} has something for you: "I know where Nico is."](#scene-road) if Road == 3 and Trust >= 55 and RoadDay != Day
- [{Love: Lucia|Daniel} has something for you: "Close the door. Somebody wants to meet you."](#scene-road) if Road == 4 and Trust >= 70 and RoadDay != Day
- [{Love: Lucia|Daniel} has something for you: "Tomorrow we do not work. Tomorrow we go to the sea."](#scene-road) if Road == 5 and Trust >= 85 and RoadDay != Day
- [Talk ({Words} left today)](#scene-talk) if Words > 0
- ["Did you hear anything interesting?"](#scene-heard)
- [Play the game with three cups for {20 * Level} gold ({Cups} left today)](#scene-cups) if Cups > 0 and Gold >= 20 * Level do Cups -= 1
- [Two true things and a lie. Find the lie](#scene-lies) if Lies > 0 do Lies = 0
- [Eat something together ({8 * Level} gold)](#scene-supper) if Ate == 0 and Gold >= 8 * Level do Gold -= 8 * Level; Ate = 1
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
- tale = TalkDay != Day and Told < 14 and Trust >= 5 * Told
- if tale: TalkDay = Day; Told += 1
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
- Set = Set % 7 + 1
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

## Choice:
- [The first one is the lie](#scene-liesb) do Say = 1
- [The second one is the lie](#scene-liesb) do Say = 2
- [The third one is the lie](#scene-liesb) do Say = 3

# Scene: liesb
## Do:
- lie = 3 * (Set == 1) + (Set == 2) + 2 * (Set == 3) + 3 * (Set == 4) + 2 * (Set == 5) + (Set == 6) + 3 * (Set == 7)
- pause 1.5
- if Set == 1: say It was the third one. "I break one every day," says {Love: Lucia|Daniel}. "I hide them in the garden. In a hundred years somebody will find them and write a book."
- if Set == 2: say It was the first one. "They are from the prison," says {Love: Lucia|Daniel}. "That is why they are so hard. And Big Bob was asleep when I beat him. It still counts."
- if Set == 3: say It was the second one. "Nico once burned water," says {Love: Lucia|Daniel}. "I was there. It had a smell."
- if Set == 4: say It was the third one. "I hate thunder. You knew that," says {Love: Lucia|Daniel}. "And there are only four books in this town. One of them is about cows."
- if Set == 5: say It was the second one. "Nobody knows," says {Love: Lucia|Daniel}. "I have asked the green drink itself. That was after the third glass."
- if Set == 6: say It was the first one. "The healer always closes his eyes," says {Love: Lucia|Daniel}. "Think about that the next time."
- if Set == 7: say It was the third one. "You fell over the cat, said sorry to her, and then to the door," says {Love: Lucia|Daniel}. "I noticed."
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

> To say something, type say and then your words. Example: say who wants to fight me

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
> Only what is in your chest can be sold. You have {selling} of 5 offers in the market.

## Chest:
- [{I.Name}. {I.Gives}. Worth {I.Price} gold](#scene-market-one)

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
> Players who did not pay for a room sleep here. If you win against one of them, you take all the gold they carry. If you lose, they take all of yours. The winner also takes one thing out of the bag of the other, by chance.
> Whoever you rob gets a letter from you and can answer. You can do this {Raids} more times today. Gold in the bank and players in the tavern are safe, and so is anybody much weaker than you.

## Attack:
- [Rob {T.Name}. Level {T.Level}, carries {T.Gold} gold](#opponent-sleeper) if Raids > 0 and Fights > 0 and T.Away >= 10 and T.Rested == 0 and T.Level >= Level - 1 and T.Struck != Day do Raids -= 1; Fights -= 1 -> win:#scene-raid-won; lose:#scene-raid-lost; flee:#scene-raid-fled

## Choice:
- [Look again](#scene-fields) if shared
-< [Go back to town](#scene-square)

# Scene: raid-won
## Do:
- took = T.Gold
- gain = 25 * T.Level * T.Level
- Gold += took
- Stolen += took
- Experience += gain
- T.Gold = 0
- T.Struck = Day
- steal
- if got: tell lose {I.Id}; say- {Name} also took a thing out of your bag: {I.Name}.
- tell Gold = max(0, Gold - {took}); Struck = {Day}; Health = max(1, Health / (1 + (Day == {Day}))); say- {Name} robbed you while you slept in the camp, and took {took} gold. The bank and a room in the tavern are safe.
- news {Name} robbed {T.Name} in the camp and took {took} gold.
>+ You win! You take all the gold of {T.Name}: {took} gold. Experience +{gain}.
## Do:
- if got: say+ And you take a thing out of the bag of {T.Name}: {I.Name} ({I.Gives}).
- if got: say {I.Story}
- thing = got
- if thing: letter Dragon: I robbed you in the camp. I have {took} of your gold and this: {I.Name}. What will you do about it?
- if not thing: letter Dragon: I robbed you in the camp and took {took} gold. What will you do about it?
- if got: news {Name} also took this from {T.Name}: {I.Name}.
> Tomorrow {T.Name} will know that it was you. Put the gold in the bank before they come for you.

## Choice:
- [Your bag is full. Choose what you leave behind](#scene-bagfull) if waiting
- [Leave a letter for {T.Name}](#scene-post-one) if shared do write
-< [Go back to town, quietly](#scene-square)

# Scene: raid-lost
## Do:
- lost = Gold
- Gold = 0
- Health = 1
- Fights = 0
- T.Struck = Day
- hand
- if got: tell gain {I.Id}; say+ {Name} lost something when they ran: {I.Name} ({I.Gives}). It is yours now.
- tell Gold += {lost}; Struck = {Day}; say+ {Name} tried to rob you while you slept in the camp. You woke up, won the fight, and took {lost} gold from them!
- news {Name} tried to rob {T.Name} and lost the fight.
>- {T.Name} was not asleep at all. You lose all the gold you carried: {lost} gold.
## Do:
- if got: say- And {T.Name} took this out of your bag: {I.Name}.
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
- if r == 12: say "Things in your bag make you stronger. But who robs you in the camp takes one of them, too. Sleep in the tavern!"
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
- if Renown > 0: say+ You have killed the dragon {Renown} times.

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
> A long room with stone walls. Who has a name here keeps it until somebody does better. These are the first of each wall:

## Hall:

> Whoever you pass gets a letter from you.

## Choice:
- [Most points](#scene-hall-points)
- [Most fights won](#scene-hall-fights)
- [Most gold earned](#scene-hall-gold)
- [Most days in town](#scene-hall-days)
- [Best thief](#scene-hall-thief)
- [Most players brought to town](#scene-hall-friends)
-< [Go back to town](#scene-square)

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
## View:
- photo dragon/cave
>|red THE MOUNTAIN
> You stand in front of a cave. The ground is warm. Two eyes open in the dark, and each one is as big as you.

## Do:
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
- news {Name} KILLED THE DRAGON! The whole town is dancing.
## View:
- photo dragon/victory
>+ YOU KILLED THE DRAGON!
> The mountain shakes. Then it is quiet, and for the first time in years there is no smoke in the sky.
>
> The people come out of the cave: the father of Leo, the drivers of the wagons, all of them. In Greenhill everybody is in the street. They carry you on their shoulders. Old Ben says nothing. He only cries.
## Do:
- if Heart >= 5: say {Love: Lucia|Daniel} runs through the crowd and does not let you go for a long time. "You came back for the second drink," {Love: she|he} says.
> But dragons leave eggs. One day there will be smoke again, and the next dragon will be stronger.

## Choice:
- [Go into the cave of the dragon](#scene-hoard)
- [Begin again, stronger than before](#scene-reborn)

# Scene: hoard
>|pink THE CAVE OF THE DRAGON
> It is quiet now. Behind the bones and the gold there are five places in the rock. Each of them once held something that exists only once in this world.

## Relics:

> {"You already carry one of them. The others turn away from you. Nobody may have two." * (Candle + Counts + Tear + Crown + Hand > 0)}{"You may take one, if one is here. But its spirit wants to be used: if you stay away for a month, it goes back to the mountain." * (Candle + Counts + Tear + Crown + Hand == 0)}

## Take:
- [Take {I.Name}. {I.Gives}](#scene-hoard-taken) if Candle + Counts + Tear + Crown + Hand == 0 do claim

## Choice:
- [Go home and begin again, stronger than before](#scene-reborn)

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
- [Go home and begin again, stronger than before](#scene-reborn)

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
- Met = 0
- Love = 0
- Partner = 0
- Married = 0
- Home = 0
- Friend = 0
- Trust = 0
- Told = 0
- TalkDay = 0
- Nick = 0
- Boat = 0
- Road = 0
- RoadDay = 0
- Miss = 0
- Present = 0
- SatDay = 0
- Help = 0
> Years go by. Then there is smoke over the mountain again. You take your old sword from the wall and go to Old Ben. He is very old now. He looks at you and says: "You again! Good."
>+ You start at level 1, but you are stronger than before. You have killed the dragon {Renown} times.

## Choice:
- [Warrior. You hit hard](#scene-square) do Path = 1; Attack += 2
- [Guardian. You have more health, and your shield stops enemies](#scene-square) do Path = 2; MaxHealth += 6; Health += 6
- [Thief. You are lucky, and you can steal gold and run](#scene-square) do Path = 3; Luck += 5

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
- If: Path == 3 and Skill > 0 and B.Gold > 0
## Do:
- Skill -= 1
- take = B.Gold
- Gold += take
- say+ One step to the side, one quick hand, and you are gone with {take} gold.
- end flee

# Action: partner
- Label: Call {Love: Lucia|Daniel} (once a day)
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
- if B.Grown == 0 and Renown > 0: B.Attack += B.Attack * min(Renown, 10) / 15; B.Health += B.Health * min(Renown, 10) / 12; B.Full = max(B.Full, B.Health)
- B.Grown = 1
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
