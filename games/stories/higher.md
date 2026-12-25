# Title: Higher or Lower
# About: One card lies open. Is the next one higher or lower? The longest streak wins.
# Restart: no
# Start: door

# Player
- Best: 0
- Today: 0
- Played: 0

# Daily
- Today = 0
- Played = 0

# Players
- Card: Best, Today, Day
- If: T.Best > 0
- Rank: (T.Day == Day) * T.Today * 1000 + T.Best
- List: {place}. {T.Name}: {(T.Day == Day) * T.Today} today, best ever {T.Best}
- Top: 10

# Scene: door
```
  .--------.  .--------.
  |7       |  |/\/\/\/\|
  |  (\/)  |  |\/\/\/\/|
  |   \/   |  |/\/\/\/\|
  |       7|  |\/\/\/\/|
  '--------'  '--------'
```
> Say if the next card is higher or lower. One mistake ends the streak. The ace is the lowest card and the king is the highest. The same card again counts as right.
## Do:
- if Played < 10: say Streaks left for the board today: {10 - Played}.
- if Played >= 10: say Your ten streaks for the board are played today. You can play on for fun.
## Choice:
- [Deal the cards](#scene-deal)
- [See the board](#scene-board)

# Scene: board
> The longest streaks on this station. The first ten streaks of a day count.
## Players:
## Choice:
- [Deal the cards](#scene-deal)

# Scene: deal
## Do:
- Streak = 0
- Card = random(1, 13)
- Suit = random(1, 4)
>   .--------.
>   |{Card: A |2 |3 |4 |5 |6 |7 |8 |9 |10|J |Q |K }      |
>   |  {Suit: (\/)| /\ | /\ | () }  |
>   |  {Suit:  \/ | \/ |(__)|()()}  |
>   |      {Card:  A| 2| 3| 4| 5| 6| 7| 8| 9|10| J| Q| K}|
>   '--------'
## Do:
- go #scene-table

# Scene: table
> On the table: the {Card: ace|two|three|four|five|six|seven|eight|nine|ten|jack|queen|king} of {Suit: hearts|diamonds|spades|clubs}. Your streak: {Streak}.
## Choice:
- [Higher](#scene-turn) do Up = 1
- [Lower](#scene-turn) do Up = 0

# Scene: turn
## Do:
- Old = Card
- OldSuit = Suit
- Card = random(1, 13)
- Suit = random(1, 4)
>   .--------.  .--------.
>   |{Old: A |2 |3 |4 |5 |6 |7 |8 |9 |10|J |Q |K }      |  |{Card: A |2 |3 |4 |5 |6 |7 |8 |9 |10|J |Q |K }      |
>   |  {OldSuit: (\/)| /\ | /\ | () }  |  |  {Suit: (\/)| /\ | /\ | () }  |
>   |  {OldSuit:  \/ | \/ |(__)|()()}  |  |  {Suit:  \/ | \/ |(__)|()()}  |
>   |      {Old:  A| 2| 3| 4| 5| 6| 7| 8| 9|10| J| Q| K}|  |      {Card:  A| 2| 3| 4| 5| 6| 7| 8| 9|10| J| Q| K}|
>   '--------'  '--------'
## Do:
- if Up == 1 and Card < Old: go #scene-wrong
- if Up == 0 and Card > Old: go #scene-wrong
- Streak += 1
- if Card == Old: say The same card again. That counts as right.
- if Card != Old: say Right!
- go #scene-table

# Scene: wrong
> Wrong. Your streak was {Streak}.
## Do:
- counts = Played < 10
- Played += 1
- if counts and Streak > Today: Today = Streak
- if counts and Streak > Best: Best = Streak; say That is your best streak ever.
- go #scene-after

# Scene: after
> Best today: {Today}. Best ever: {Best}.
## Do:
- if Played < 10: say Streaks left for the board today: {10 - Played}.
- if Played == 10: say That was your last streak for the board today. You can play on for fun.
## Choice:
- [Deal again](#scene-deal)
- [See the board](#scene-board)
