# Title: Rat Race
# About: Five rats, one track and a hundred coins every day. Pick your rat and place your bet.
# Restart: no
# Color: #A16207
# Picture: media/covers/rats.svg
# Short: Five rats, one track and a hundred coins every day.
# Start: track

# Player
- Coins: 100
- Best: 0
- Races: 0

# Daily
- Coins = 100
- Races = 0
- Bet = 0

# Players
- Score: Best
- Card: Best, Coins, Races, Day
- If: T.Best > 0
- Rank: (T.Day == Day and T.Races > 0) * T.Coins * 1000 + min(T.Best, 999)
- List: {place}. {T.Name}: {(T.Day == Day and T.Races > 0) * T.Coins} coins today, most ever {T.Best}
- Top: 10

# Screen
- chips {Coins} Coins, {max(0, 10 - Races)} Bets left today, {Best} Most ever

# Scene: track
## View:
- pic media/track.svg
```
              _..----.._    _
            .'  .--.    '-.(o)_
  '-.__.-'''=:|   ,|  _)_ \__ . >
             ''---''---'  '--'
```
## Do:
- go #scene-rail

# Scene: rail
## View:
- title Which rat is yours?
- colors #C2410C #B45309 #0E7490 #4D7C0F #7E22CE
## Do:
- if shared and Races < 10: say You have {Coins} coins. Bets left today: {10 - Races}.{" Which rat is yours?" * (Coins > 0)}
- if Races >= 10: say Your ten bets are placed and you end the day with {Coins} coins. Tomorrow you get a hundred new ones.
- if Races < 10 and Coins == 0: say Your pocket is empty until tomorrow.
- if Races >= 10 or Coins == 0: say You can still cheer for a rat. Which one?
## Choice:
- [Bolt, the favourite. Pays 3 times your bet](#scene-bet) do Rat = 1
- [Biscuit. Pays 4 times](#scene-bet) do Rat = 2
- [Duchess. Pays 5 times](#scene-bet) do Rat = 3
- [Pickle. Pays 6 times](#scene-bet) do Rat = 4
- [Old Tom, half asleep. Pays 8 times](#scene-bet) do Rat = 5
- [See the board](#scene-board) if shared

# Scene: board
> The richest guests of the track. Everybody begins the day with 100 coins and ten bets.
## Players:
## Choice:
-< [Back to the track](#scene-rail)

# Scene: bet
## Do:
- Bet = 0
- if Races >= 10 or Coins == 0: go #scene-race
## View:
- pic media/rat.svg {Rat: #C2410C|#B45309|#0E7490|#4D7C0F|#7E22CE}
- title {Rat: Bolt|Biscuit|Duchess|Pickle|Old Tom} pays {Rat + 2 + (Rat == 5)} times your bet
- number {max(1, min(10, Coins))} Place the bet
- zero Pick another rat
- quick {min(5, Coins)}, {min(10, Coins)}, {min(25, Coins)}, {(Coins + 1) / 2}, {Coins}
## Ask: Bet 0 to Coins
- [You have {Coins} coins. How many do you put on {Rat: Bolt|Biscuit|Duchess|Pickle|Old Tom}? Type 0 to pick another rat.](#scene-placed)

# Scene: placed
## Do:
- if Bet == 0: go #scene-rail
- Best = max(Best, Coins)
- Coins -= Bet
- Races += 1
- go #scene-race

# Scene: race
## Do:
- luck = random(1, 100)
- Won = 1 + (luck > 30) + (luck > 54) + (luck > 73) + (luck > 88)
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
- ra += random(0, 2); rb += random(0, 2); rc += random(0, 2); rd += random(0, 2); re += random(0, 2)
- if Won == 1: ra = 18
- if Won == 2: rb = 18
- if Won == 3: rc = 18
- if Won == 4: rd = 18
- if Won == 5: re = 18
## View:
- race 6000 {Won} {Rat} #C2410C Bolt, #B45309 Biscuit, #0E7490 Duchess, #4D7C0F Pickle, #7E22CE Old Tom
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
- go #scene-pay

# Scene: pay
## Do:
- pays = Won + 2 + (Won == 5)
- if Won != Rat: say- {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins. Your rat was {Rat: Bolt|Biscuit|Duchess|Pickle|Old Tom}.
- if Won == Rat and Bet == 0: say+ {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins, and you cheered the loudest.
- if Won == Rat and Bet > 0: Coins += Bet * pays; say+ {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins! You get {Bet * pays} coins.
- Best = max(Best, Coins)
- Bet = 0
- if not shared: go #scene-paid
- go #scene-rail

# Scene: paid
## Choice:
- [Next race](#scene-rail)
