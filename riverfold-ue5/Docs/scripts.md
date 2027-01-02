# Stories and rivals written by players

A player can write a story for a scenario, or the thoughts of a computer rival, as a text. Two examples: [the long winter](../Scripted/long-winter.txt), a story with a choice, and [the coal baron](../Scripted/coal-baron.txt), a rival. Code: `script.h`, `script.cpp` (the language), `script_world.cpp` (what the words do), `rival_world.cpp` (for rivals). Test: `script_test`.

## Why a language of its own

- **Safe.** A text can come from a stranger. It knows only numbers, texts, lists and the words below. It cannot reach files, the internet or the program.
- **Never stuck.** Each call has 20,000 units of work, about a millisecond. A call that needs more ends with a fault, and the game goes on. After 20 faults the script stops, and the host can let it go on.
- **The same on every computer.** There are only whole numbers and one row of chance in each script. Every computer in a multiplayer game works the script out by itself, so nothing goes over the line.
- **Saved.** What a script keeps, what it still has to hear and its text are in the saved game. Somebody who joins gets them with the copy.
- **Fair.** A rival gives the commands of a player and pays the same prices. It knows what a player can see. Only a story can give money or change a mine.

## How it looks

```
story first-steps
name First steps
maker Your name
about One or two sentences for the list.

keep carried = 0            # stays, also in a saved game

on start
    carried = goal("carry", 100, cargo: "coal", days: 365, points: 50)
    page("Welcome", ["The first paragraph.", "The second one."], ["Let us begin"])
end

on done(company, goal)
    if goal == carried
        win(company)
    end
end
```

- The first line is `story` or `rival` with a key. Then come `name`, `maker`, `about` and `version`.
- `on` begins what happens at a moment, `function` something of your own, `keep` a thing that stays. Each `on`, `function`, `if`, `while` and `for` has its `end`.
- `let x = 1` makes a name for this call only. After that, `x = 2` changes it.
- `if`, `else if`, `else`, `while`, `for x in list`, `break`, `next` (the next round), `return`.
- `+ - * / %`, `== != < > <= >=`, `and or not`, `yes` and `no` (1 and 0). `/` leaves out what is behind the comma. `+` also joins texts.
- All that a script keeps may take 250,000: each thing counts for 4 and its letters. What goes over that is a fault, and the old thing stays. So a saved game stays small, also for those who join.
- `[1, 2, 3]` is a list, and `list[1]` its first thing. A list holds numbers and texts, no other lists. At most 1,000 things.
- `random(below: 6)` and `random(6)` are the same. With names the order is free, and what has a normal value can be left out.
- `#` begins a note. Between brackets a line can go on.
- Money is in whole units, as in the windows. A place is a number that comes from `towns()`, `industries()` and the like. 0 means none, or everybody. Keys such as `coal` and `coal-mine` are those of add-ons.md: `rv_addon list cargo`. An add-on brings its own.

## Trying it

- `rv_script story.txt` says what is wrong and in which line.
- `rv_script play story.txt 5` plays five years in a small game, and shows the notes, pages and news.
- `rv_script words story` writes the tables below.
- `log("...")` writes a note. `World::Written()` has the notes and faults of each script. A window for makers can show them.

## In a game

- `PutScript{LinesOf(text)}` puts one in, or gives a new text to one that is there (`id`). `DropScript` takes it away, `StopScript` stops it or lets it go on. Only for the host. At most 16 in a game.
- A story waits for `BeginStory` (scenarios.md) and begins again with each one. Then save the game: that file is the scenario.
- A rival gets the next computer company that starts, at once with `StartCompany{true}`. When its company is gone it waits for another one. Without `on think`, or after too many faults, the company goes on as an ordinary rival.
- Goals of a script are never needed to win: the script says who wins, with `win()` and `lose()`.
- Pages come in the usual way (`Career::open`, `PressButton`). A page that everybody has closed goes away by itself.
- In each step at most one script hears one thing. When 100 things wait, new ones are lost.
- **For the picture:** a list of files in a folder, the first lines of each (`ReadScript` gives name, maker and about, or the fault with its line), and a button that sends `PutScript`. `NewsKind::Message` is the news of a story.

## For who changes the rules

Never take a word or an event away, and give it no other meaning: older games hold texts that use it. New ones go at the end of `Word` and `Event`. A new parameter goes behind the others, with a normal value.

## When something happens

| When | Gives | |
| --- | --- | --- |
| `on start` |  | The scenario begins, or the rival gets its company. |
| `on day` |  | Each day of the calendar. |
| `on month` |  | The first day of each month. |
| `on year` |  | The first day of each year. |
| `on button` | company page button | Somebody closed a page of this story. The first button is 1. Only stories. |
| `on done` | company goal | A company reached a goal of this story. Only stories. |
| `on failed` | company goal | Too late for a goal of this story. Only stories. |
| `on joins` | company | There is a new company. Only stories. |
| `on think` |  | About every 20 seconds while the rival builds nothing. Only here it can ask for ideas. Only rivals. |
| `on built` | line | A new line is ready, with its first vehicles. Only rivals. |
| `on gave_up` |  | What it chose did not work. The next ideas will not have it. Only rivals. |
| `on closed` | line | A line is gone. Only rivals. |

## Words for both

| Word | | Work |
| --- | --- | --- |
| `count(list)` | How many things are in a list, or letters in a text. | 1 |
| `add(list, thing)` | The list with one more thing at the end. | 1 |
| `has(list, thing)` | Whether it is in the list. | 1 |
| `least(a, b)` | The smaller number. | 1 |
| `most(a, b)` | The larger number. | 1 |
| `size(a)` | Without the minus. | 1 |
| `root(a)` | The square root, rounded down. | 1 |
| `random(below)` | A number from 0 up to, but not including, this one. | 1 |
| `pick(list)` | Something from the list, by chance. | 1 |
| `money(amount)` | A text such as $ 1,250,000. Each player sees it in the own money. | 5 |
| `year()` | Of the calendar. | 2 |
| `month()` | From 1 to 12. | 2 |
| `today()` | The number of this day. Tomorrow is one more. | 1 |
| `date(year, month=1, day=1)` | The number of that day. | 2 |
| `companies()` | All of them. | 5 |
| `towns()` | The places of all towns, the largest first. | 100 |
| `industries(kind="")` | The places of all industries, or of one kind such as "coal-mine". | 100 |
| `name(place)` | Of a town, an industry or a company. | 5 |
| `people(town=0)` | How many live there, or on the whole map. | 10 |
| `distance(from, to)` | Metres between two places. | 5 |
| `makes(industry, cargo)` | Units that it made in the last month. | 5 |
| `taken(industry, cargo)` | Units of that which vehicles took away. | 5 |
| `cargos_of(industry)` | A list of what it makes. | 5 |
| `takes(place, cargo)` | Whether an industry or a town takes this cargo. | 5 |
| `opinion(town, company)` | What a town thinks of a company, from -1,000 to 1,000. | 5 |
| `cash(company)` | Its money. | 2 |
| `loan(company)` | What it owes the bank. | 2 |
| `worth(company)` | The value of the company. | 500 |
| `performance(company)` | From 0 to 1,000. | 500 |
| `is_computer(company)` | Whether the computer leads it. | 2 |
| `log(text)` | Writes a note that only makers see. | 20 |

## Only for stories

| Word | | Work |
| --- | --- | --- |
| `goal(kind, amount, cargo="", from=0, to=0, days=0, reward=0, points=0, company=0, again=0, text="")` | Gives a goal to a company, or to all. Kinds: carry, connect, value, cash, people, performance. Gives back its number. | 200 |
| `drop_goal(goal)` | Takes it away. | 100 |
| `have(goal, company)` | How far a company is. | 5 |
| `page(title, text, buttons=[], company=0, place=0)` | Shows a page to a company, or to all. Text: one paragraph, or a list of them. Gives back its number. | 200 |
| `news(text, company=0, place=0)` | A line in the news. | 100 |
| `give(company, amount)` | Gives money, or takes it with a minus. | 20 |
| `win(company)` | This company has won. | 50 |
| `lose(company)` | This company cannot win any more. | 50 |
| `production(industry, percent)` | How much a mine or farm makes from now on, from 10 to 400 per cent. | 20 |

## Only for rivals

| Word | | Work |
| --- | --- | --- |
| `me()` | The company of this rival. | 1 |
| `call_me(name)` | Another name for the company. | 20 |
| `ideas(kind="", cargo="", from=0, to=0, most=20)` | Lines that could earn money and can be paid, the best first. Kinds: town, coach, truck, train, ship, air, tram. | 500 |
| `idea_kind(idea)` | How it goes. | 1 |
| `idea_cargo(idea)` | What it carries. | 1 |
| `idea_from(idea)` | The place where it begins. | 1 |
| `idea_to(idea)` | The place where it goes. | 1 |
| `idea_length(idea)` | Metres. | 1 |
| `idea_cost(idea)` | About what it costs, with vehicles. | 1 |
| `idea_profit(idea)` | About what it earns in a year. | 1 |
| `choose(idea)` | Builds it. After that the rival thinks again when it is ready. | 50 |
| `lines()` | All lines of this rival. | 5 |
| `line_kind(line)` | How it goes. | 5 |
| `line_cargo(line)` | What it carries. | 5 |
| `line_from(line)` | The place where it begins. | 5 |
| `line_to(line)` | The place where it goes. | 5 |
| `line_profit(line)` | What its vehicles earned this year and last year. | 50 |
| `line_vehicles(line)` | How many. | 5 |
| `buy_for(line)` | One more vehicle. Gives back whether that worked. | 1000 |
| `close_line(line)` | Sells everything of this line. | 100 |
| `borrow(amount)` | From the bank, rounded up to what it lends. Gives back whether that worked. | 50 |
| `repay(amount)` | To the bank, rounded down. Gives back whether that worked. | 50 |
| `can_spend()` | Its money and what the bank still lends. | 5 |
