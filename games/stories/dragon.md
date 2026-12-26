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
- if Married: Rested = 1
- if Rested: Fights += 3; say+ You slept in a real bed. You can fight 3 more times today.
- Rested = 0
- Skill = 1 + Level / 5
- Song = 0
- Dice = 3
- Races = 5
- Heals = 5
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
- if Health < MaxHealth / 2: Health = MaxHealth / 2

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
- [Drink a healing potion ({Potions} left)](#scene-darkwood) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town](#scene-square)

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
> "Good prices! Almost honest!" The small man opens his bag. You have {Gold} gold and {Potions} potions.

## Choice:
- [Buy a healing potion ({18 * Level} gold)](#scene-pedlar-deal) if Potions < 5 and Gold >= 18 * Level do Gold -= 18 * Level; Potions += 1
- [Buy something for good luck ({60 * Level} gold)](#scene-pedlar-deal) if Gold >= 60 * Level do Gold -= 60 * Level; Luck += 1
-< [Walk on](#scene-darkwood)

# Scene: pedlar-deal
> "Thank you, my friend!" He takes your money and is gone, very fast.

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
- [Drink a healing potion ({Potions} left)](#scene-mine) if Potions > 0 and Health < MaxHealth do Potions -= 1; Health = min(MaxHealth, Health + MaxHealth / 2)
-< [Go back to town](#scene-square)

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
> You carry {Gold} gold, and there is {Bank} in the bank. You get half of the price back for your old weapon.

## Choice:
- [Knife: attack +4 (80 gold)](#item-knife) if Level < 3
- [Small axe: attack +10 (300 gold)](#item-hatchet)
- [Short sword: attack +20 (900 gold)](#item-shortsword)
- [Hammer: attack +34 (2400 gold)](#item-mace)
- [Long sword: attack +52 (6000 gold)](#item-longsword)
- [War axe: attack +74 (14000 gold)](#item-waraxe)
- [Big spear: attack +100 (30000 gold)](#item-halberd)
- [Fire sword: attack +130 (60000 gold)](#item-flamberge)
- [Make my weapon sharper: attack +3, for always ({400 * Level * (Honed + 1)} gold)](#scene-weapons) if Level >= 3 and Honed < Level and Gold >= 400 * Level * (Honed + 1) do Gold -= 400 * Level * (Honed + 1); Honed += 1; Attack += 3
-< [Go back to town](#scene-square)

# Scene: armour
## View:
- photo dragon/armour
>|cyan THE ARMOUR SHOP
> You carry {Gold} gold, and there is {Bank} in the bank. You get half of the price back for your old armour.

## Choice:
- [Thick coat: defense +2 (80 gold)](#item-padded) if Level < 3
- [Leather armour: defense +5 (300 gold)](#item-leather)
- [Ring armour: defense +9 (900 gold)](#item-ringmail)
- [Iron armour: defense +14 (2400 gold)](#item-scale)
- [Steel armour: defense +20 (6000 gold)](#item-chain)
- [Knight armour: defense +27 (14000 gold)](#item-plate)
- [Dragon armour: defense +35 (30000 gold)](#item-wyrmscale)
- [Magic armour: defense +44 (60000 gold)](#item-runeplate)
- [Make my armour fit better: defense +2, for always ({400 * Level * (Fitted + 1)} gold)](#scene-armour) if Level >= 3 and Fitted < Level and Gold >= 400 * Level * (Fitted + 1) do Gold -= 400 * Level * (Fitted + 1); Fitted += 1; Defense += 2
-< [Go back to town](#scene-square)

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
> Health {Health} of {MaxHealth}. One point of health costs {Level} gold. You carry {Gold} gold and {Potions} potions.
> The healer works for you at most five times a day. Left today: {Heals}.{" Your body needs rest now. Come back tomorrow." * (Heals == 0)}

## Choice:
- [Heal me completely ({(MaxHealth - Health) * Level} gold)](#scene-healer) if Heals > 0 and Health < MaxHealth and Gold >= (MaxHealth - Health) * Level do Heals -= 1; Gold -= (MaxHealth - Health) * Level; Health = MaxHealth
- [Heal me for all my gold](#scene-healer) if Heals > 0 and Health < MaxHealth and Gold < (MaxHealth - Health) * Level and Gold >= Level do Heals -= 1; heal = Gold / Level; Health += heal; Gold -= heal * Level
- [Buy a healing potion ({30 * Level} gold)](#scene-healer) if Potions < 5 and Gold >= 30 * Level do Gold -= 30 * Level; Potions += 1
-< [Go back to town](#scene-square)

# Scene: bank
## View:
- photo dragon/bank
>|yellow THE BANK OF GREENHILL
> Gold in the bank is safe. Nobody can rob it, and you keep it when you lose a fight. It also grows a little every day.
> You carry {Gold} gold. In the bank you have {Bank} gold.

## Choice:
- [Put all my gold in the bank ({Gold} gold)](#scene-bank) if Gold > 0 do Bank += Gold; Gold = 0
- [Put some gold in the bank](#scene-bank-in) if Gold > 1
- [Take some gold out](#scene-bank-out) if Bank > 1
- [Take all my gold out ({Bank} gold)](#scene-bank) if Bank > 0 do Gold += Bank; Bank = 0
- [Send gold to another player](#scene-send) if shared and Level >= 3 and Gold > 0
-< [Go back to town](#scene-square)

# Scene: bank-in
## View:
- number {max(1, Gold / 2)} Put it in
- zero Go back
- quick {Gold / 4}, {Gold / 2}, {Gold * 3 / 4}, {Gold}
## Ask: Sum 0 to Gold
- [How much gold do you want to put in the bank? You carry {Gold}. Type 0 to go back.](#scene-bank-did) do Gold -= Sum; Bank += Sum

# Scene: bank-out
## View:
- number {max(1, Bank / 2)} Take it out
- zero Go back
- quick {Bank / 4}, {Bank / 2}, {Bank * 3 / 4}, {Bank}
## Ask: Sum 0 to Bank
- [How much gold do you want to take out? You have {Bank} in the bank. Type 0 to go back.](#scene-bank-did) do Bank -= Sum; Gold += Sum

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

# Scene: bank-did
## Do:
- Sum = 0
- go #scene-bank

# Scene: inn
## View:
- photo dragon/tavern
>|orange THE TAVERN
> It is warm, loud and full of people. You carry {Gold} gold.
## Do:
- if Partner and Flirted: say {Love: Lucia|Daniel} looks at you from the bar and smiles. You have time together again tomorrow.
- if not Partner and Flirted: say {Love: Lucia|Daniel} is busy now. Come back tomorrow.

## Choice:
- [Talk to Lucia. She works at the bar{", and she likes you" * (Heart >= 1)}](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 1) do Love = 1
- [Talk to Daniel. He plays the guitar{", and he likes you" * (Heart >= 1)}](#scene-flirt) if Flirted == 0 and (Love == 0 or Love == 2) do Love = 2
- [Rat race. Bet on a rat ({Races} left today)](#scene-ratpick) if Races > 0
- [Dice. Play for {25 * Level} gold ({Dice} left today)](#scene-dice) if Dice > 0 and Gold >= 25 * Level do Dice -= 1
- [Arm wrestling. Try to beat Big Bob for {30 * Level} gold](#scene-arm) if Arm == 0 and Gold >= 30 * Level do Arm = 1
- [Listen to the music](#scene-bard) if Song == 0 do Song = 1
- [Your chest upstairs. {stored} of 30 things in it](#scene-chest) if Chest
- [Rent a chest for your things ({10 * Level * Level} gold a day)](#scene-chest-rent) if Chest == 0
- [Sit down and talk with other players](#scene-table) if shared
- [Buy somebody a drink and ask for advice (2 gold)](#scene-rumour) if Gold >= 2 do Gold -= 2
- [Sleep here. Nobody can rob you, and you get 3 more fights tomorrow ({15 * Level} gold)](#scene-inn-room) if Rested == 0 and not Married and Gold >= 15 * Level do Gold -= 15 * Level; Rested = 1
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
- [Pay what I owe ({Owe * 10 * Level * Level} gold)](#scene-chest) if Owe > 0 and Gold >= Owe * 10 * Level * Level do Gold -= Owe * 10 * Level * Level; Owe = 0
- [Pay one week ahead ({70 * Level * Level} gold)](#scene-chest) if Owe == 0 and Ahead <= 23 and Gold >= 70 * Level * Level do Gold -= 70 * Level * Level; Ahead += 7

## Bag:
- [Put in: {I.Name}. {I.Gives}](#scene-chest) if Owe == 0 and stored < 30 do store

## Chest:
- [Take out: {I.Name}. {I.Gives}](#scene-chest) if Owe == 0 do fetch

## Choice:
- [Give the chest back](#scene-inn) if stored == 0 and Owe == 0 do Chest = 0; Ahead = 0
-< [Go back to the bar](#scene-inn)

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
- if not Married: Heart = min(8, Heart + 1)
- gain = 5 * Level * (1 + min(Heart, 5))
- Experience += gain
- say+ {"<3 " * min(Heart, 8)} Experience +{gain}.
- if Married: go #scene-evening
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
## Do:
- Luck += 3
- Health = MaxHealth
- news {Name} and {Love: Lucia|Daniel} were seen on the roof of the tavern. Kissing!
> It rains, but you both go up to the roof. You want to say something clever.
>
> "Do not talk," says {Love: Lucia|Daniel}, and kisses you. It is not a short kiss. Somebody down in the street begins to clap.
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

# Scene: love8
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
> Behind the counter stands a man with ink on his nose. Letters here are private XPRS messages. Nobody else can read them, and they also arrive in the chat of the other player, on the phone too.

## Letters:

## Do:
- if Quiet == 0: say When something happens between you and another player, the game sends a letter in the name of who did it. You can stop these letters to you here.
- if Quiet: say You get no letters from the game. Letters that players write themselves still come.

## Answer:
- [Answer {T.Name}, who wrote to you last](#scene-post-one)

## Write:
- [Write to {T.Name}](#scene-post-one)

## Choice:
- [Look for new letters](#scene-post)
- [Stop the letters of the game to me](#scene-post) if Quiet == 0 do Quiet = 1
- [Send me the letters of the game again](#scene-post) if Quiet do Quiet = 0
-< [Go back to town](#scene-square)

# Scene: post-one
> The man with the ink on his nose gives you paper and a pen.

## Choice:
-< [Go to the post office](#scene-post)
-< [Go back to town](#scene-square)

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
- tell Gold = max(0, Gold - {took}); Struck = {Day}; Health = max(1, Health / 2); say- {Name} robbed you while you slept in the camp, and took {took} gold. The bank and a room in the tavern are safe.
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
- [Take the money](#scene-board) if JobDone and BountyPaid == 0 do BountyPaid = 1; Gold += 60 * Level * Level; Experience += 10 * Level * Level
- [The five wonders of the mountain, and who has them](#scene-wonders)
- [See all players](#scene-roll) if shared
- [The Hall of Heroes](#scene-hall) if shared
-< [Go back to town](#scene-square)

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
> "Give me gems," he says, "and I make you stronger. For always." You have {Gems} gems.

## Choice:
- [One gem for attack +2](#scene-hermit) if Gems >= 1 do Gems -= 1; Attack += 2
- [One gem for defense +1](#scene-hermit) if Gems >= 1 do Gems -= 1; Defense += 1
- [One gem for health +6](#scene-hermit) if Gems >= 1 do Gems -= 1; MaxHealth += 6; Health += 6
- [Three gems for luck +2](#scene-hermit) if Gems >= 3 do Gems -= 3; Luck += 2
-< [Go back to town](#scene-square)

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
- Help = 0
> Years go by. Then there is smoke over the mountain again. You take your old sword from the wall and go to Old Ben. He is very old now. He looks at you and says: "You again! Good."
>+ You start at level 1, but you are stronger than before. You have killed the dragon {Renown} times.

## Choice:
- [Warrior. You hit hard](#scene-square) do Path = 1; Attack += 2
- [Guardian. You have more health, and your shield stops enemies](#scene-square) do Path = 2; MaxHealth += 6; Health += 6
- [Thief. You are lucky, and you can steal gold and run](#scene-square) do Path = 3; Luck += 5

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
