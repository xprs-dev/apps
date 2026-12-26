# Title: Guess the Number
# About: A number from 1 to 100 is hidden. You have five tries to find it.
# Restart: no
# Color: #0F766E
# Picture: media/covers/guess.svg
# Short: Find the hidden number from 1 to 100 in five tries.
# Start: door

# Player
- Found: 0
- Best: 0
- Rounds: 0

# Daily
- Found = 0
- Rounds = 0

# Players
- Score: Best * 25
- Card: Best, Found, Day
- If: T.Best > 0
- Rank: (T.Day == Day) * T.Found * 1000 + T.Best
- List: {place}. {T.Name}: {(T.Day == Day) * T.Found} found today, best day {T.Best}
- Top: 10

# Screen
- chips {Found} Found today, {Best} Best day

# Scene: door
```
      ____________
     /  ?    ?   /|
    /__________ / |
    |   ____   |  |
    |  | ?? |  |  |
    |  |____|  | /
    |__________|/
```
## View:
- range 1 100 1 100
> A number from 1 to 100 is hidden in the box. You have five tries to find it. After each try you hear if the number is higher or lower.
## Do:
- if shared and Rounds < 10: say Rounds left for the board today: {10 - Rounds}.
- if shared and Rounds >= 10: say Your ten rounds for the board are played today. You can play on for fun.
## Choice:
- [Hide a number](#scene-hide)
- [See the board](#scene-board) if shared

# Scene: board
> Who found the most numbers on this station. The first ten rounds of a day count.
## Players:
## Choice:
- [Hide a number](#scene-hide)
-< [Go back](#scene-door)

# Scene: hide
## Do:
- Secret = random(1, 100)
- Low = 1
- High = 100
- Tries = 5
- go #scene-try

# Scene: try
>|   1 [{"." * ((Low - 1) / 4)}{"#" * ((High - 1) / 4 - (Low - 1) / 4 + 1)}{"." * (24 - (High - 1) / 4)}] 100
>| The number is from {Low} to {High}. Tries left: {Tries}.
## View:
- range 1 100 {Low} {High}
- dots {Tries} 5 Tries left
- number {(Low + High) / 2} Guess
## Ask: Guess Low to High
- [Type your number and press Enter](#scene-check)

# Scene: check
## Do:
- Tries -= 1
- if Guess == Secret: go #scene-found
- if Tries == 0: go #scene-lost
- if Guess < Secret: Low = max(Low, Guess + 1); say {Guess} is too low. The number is higher.
- if Guess > Secret: High = min(High, Guess - 1); say {Guess} is too high. The number is lower.
- go #scene-try

# Scene: found
## View:
- range 1 100 {Secret} {Secret}
>+ {Secret} it is! You needed {5 - Tries: one try|two tries|three tries|four tries|all five tries}.
## Do:
- Rounds += 1
- if Rounds <= 10 or not shared: Found += 1
- Best = max(Best, Found)
- go #scene-after

# Scene: lost
## View:
- range 1 100 {Secret} {Secret}
>- {Guess} is wrong too, and that was your last try. The number was {Secret}.
## Do:
- Rounds += 1
- go #scene-after

# Scene: after
>| Found today: {Found}. Best day: {Best}.
## Do:
- if shared and Rounds < 10: say Rounds left for the board today: {10 - Rounds}.
- if shared and Rounds == 10: say That was your last round for the board today. You can play on for fun.
## Choice:
- [Hide another number](#scene-hide)
- [See the board](#scene-board) if shared
