# Title: Rat Race
# About: Five rats, one track and a hundred coins every day. Pick your rat and place your bet.
# Restart: no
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
- Card: Best, Coins, Races, Day
- If: T.Best > 0
- Rank: (T.Day == Day and T.Races > 0) * T.Coins * 1000 + min(T.Best, 999)
- List: {place}. {T.Name}: {(T.Day == Day and T.Races > 0) * T.Coins} coins today, most ever {T.Best}
- Top: 10

# Scene: track
```
              _..----.._    _
            .'  .--.    '-.(o)_
  '-.__.-'''=:|   ,|  _)_ \__ . >
             ''---''---'  '--'
```
## Do:
- go #scene-rail

# Scene: rail
## Do:
- if Races < 10: say You have {Coins} coins. Bets left today: {10 - Races}.{" Which rat is yours?" * (Coins > 0)}
- if Races >= 10: say Your ten bets are placed and you end the day with {Coins} coins. Tomorrow you get a hundred new ones.
- if Races < 10 and Coins == 0: say Your pocket is empty until tomorrow.
- if Races >= 10 or Coins == 0: say You can still cheer for a rat. Which one?
## Choice:
- [Bolt, the favourite. Pays 3 times your bet](#scene-bet) do Rat = 1
- [Biscuit. Pays 4 times](#scene-bet) do Rat = 2
- [Duchess. Pays 5 times](#scene-bet) do Rat = 3
- [Pickle. Pays 6 times](#scene-bet) do Rat = 4
- [Old Tom, half asleep. Pays 8 times](#scene-bet) do Rat = 5
- [See the board](#scene-board)

# Scene: board
> The richest guests of the track. Everybody begins the day with 100 coins and ten bets.
## Players:
## Choice:
- [Back to the track](#scene-rail)

# Scene: bet
## Do:
- Bet = 0
- if Races >= 10 or Coins == 0: go #scene-race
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
> Round the bend!
>   Bolt    |{"." * ra}~~(_^>{"." * (18 - ra)}|
>   Biscuit |{"." * rb}~~(_^>{"." * (18 - rb)}|
>   Duchess |{"." * rc}~~(_^>{"." * (18 - rc)}|
>   Pickle  |{"." * rd}~~(_^>{"." * (18 - rd)}|
>   Old Tom |{"." * re}~~(_^>{"." * (18 - re)}|
## Do:
- ra += random(0, 2); rb += random(0, 2); rc += random(0, 2); rd += random(0, 2); re += random(0, 2)
- if Won == 1: ra = 18
- if Won == 2: rb = 18
- if Won == 3: rc = 18
- if Won == 4: rd = 18
- if Won == 5: re = 18
> The finish!
>   Bolt    |{"." * ra}~~(_^>{"." * (18 - ra)}|{" 1st" * (Won == 1)}
>   Biscuit |{"." * rb}~~(_^>{"." * (18 - rb)}|{" 1st" * (Won == 2)}
>   Duchess |{"." * rc}~~(_^>{"." * (18 - rc)}|{" 1st" * (Won == 3)}
>   Pickle  |{"." * rd}~~(_^>{"." * (18 - rd)}|{" 1st" * (Won == 4)}
>   Old Tom |{"." * re}~~(_^>{"." * (18 - re)}|{" 1st" * (Won == 5)}
## Do:
- go #scene-pay

# Scene: pay
## Do:
- pays = Won + 2 + (Won == 5)
- if Won != Rat: say {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins. Your rat was {Rat: Bolt|Biscuit|Duchess|Pickle|Old Tom}.
- if Won == Rat and Bet == 0: say {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins, and you cheered the loudest.
- if Won == Rat and Bet > 0: Coins += Bet * pays; say {Won: Bolt|Biscuit|Duchess|Pickle|Old Tom} wins! You get {Bet * pays} coins.
- Best = max(Best, Coins)
- Bet = 0
- go #scene-rail
