# The first ten minutes of a new player

For learning one thing at a time there are lessons, which use the same strip: [lessons.md](lessons.md).

**The strip is built** since version 30 (`rvui/first.h`, `Ui/src/first.cpp`, drawn in `RvTips.cpp`), and the four words elsewhere are built for version 34. What is to decide is still only a proposal. This page says where nothing on the screen tells a new player what to do next, and the smallest help for each place.

**How it was looked at:** the text of the code for the menu, the new game and the bars was read, and all windows of a first bus line were written out, step by step, with the clicks of `rvui/trial.h` (24 steps, from the bar to the first money). Nobody has watched a real new player yet, and no picture of the game was looked at. An hour beside somebody who has never seen it is worth more than this page.

## What is good already

- "Play" in the menu goes straight into The River Bend when there is no saved game. No choice is needed first.
- Grey buttons say why they are grey. Empty lists of vehicles, orders and depots say what to do: "It has no orders yet. Click on Add stops, and then on two stations."
- The window of the depot tool says how to go on: "Then click on the depot, with no tool in your hand, to buy vehicles."
- The vehicle window opens by itself after buying. A first arrival is in the news, with a fanfare.
- Money is no danger: two stops, a depot and a bus cost about $ 275,000, and a company begins with some 9 million.

## Where a player stands still

| Moment | What the screen says | What is missing |
| --- | --- | --- |
| 1. The menu | "Play", "New game", and seven more | Nothing. |
| 2. The game begins, above the town | The money, the date, names, a list of keys at the left, rows of buttons | **What the game is about, and what to do first.** The list of keys tells how to move, not why. |
| 3. Choosing a button below | A landscape for each kind of transport, words after a short wait with the mouse | That roads and buses are the easy beginning. While the old tools are there too, two buttons do the same. |
| 4. The first stop stands | The tool stays in the hand, the window is as before | That a second stop is needed, and how far away. |
| 5. The second stop stands | The same | **That a depot comes next.** Nothing says that a bus needs one. |
| 6. The depot stands | "Then click on the depot, with no tool in your hand" | How the hand gets empty: the right button or Escape. Only the window with all keys says something about it. |
| 7. The shop | All models. The first one in the list was a truck for coal | That a bus stop needs a bus. The choice of cargo is above the list, but says "All cargo". |
| 8. The bus is bought | "Stopped in a depot. There are no orders." | Which of the ten buttons: Orders. "Start" is there and not grey, and then the bus has nowhere to go. |
| 9. Two stops are in the list | The list of orders | **That the bus still has to be started.** The button is in another window, the one of the vehicle. |
| 10. The bus drives | "On the way to ..." and the costs of the year, which only grow | **That the first money takes long.** Better since version 48, see below. |

## The first money, and who already waits (version 48)

Until 47 the first ride was always empty, because people only came to a stop after a vehicle had been there. Now people and mail wait at a stop when its first line sets out: see "Choices" in [stations.md](stations.md). Measured without Unreal, at normal speed (a month lasts 76 seconds), one vehicle and two stops in the same town (aircraft: 3.4 to 5.4 km apart), the same maps before and after, middle values:

| First line | Maps | First money before | First money now | Earned in year one, before and now | In year two, before and now |
| --- | --- | --- | --- | --- | --- |
| Bus | 17 | 8.1 minutes (4.4 to 16.6) | 2.9 minutes (1.5 to 5.7) | $ 22,400 and 37,800 | $ 38,800 and 38,000 |
| Tram | 3 | 5.2 minutes | 2.1 minutes | $ 73,000 and 100,200 | $ 113,800 and 108,300 |
| Ferry | 4 | 8.8 minutes | 3.7 minutes | $ 43,000 and 73,500 | $ 87,100 and 91,400 |
| Aircraft | 4 | 15.0 minutes | 5.1 minutes | $ 18,400 and 106,700 | $ 143,500 and 143,600 |
| Coal train | 1 | 6.3 minutes | 6.3 minutes | the same | the same |

- **Only the beginning is quicker.** From the second year on a line earns as before.
- Passenger trains follow the same rule and were not measured. Coal and other goods still wait for the first vehicle: a works has its own stock, and a truck that waits for a full load is not empty.
- What is left of the time is the ride, and the traffic in the town.

## The smallest help: one line of words

The sentences in the game are shorter and there are more of them: one for each window that is open. The table is the idea. The cross on the strip and "Help with the first line" in "Your choices" turn it off, and it ends by itself a minute after the first money. `ui_trial_*` checks after each click that the sentence asks for the click that follows; `TELL=1 ./trial bus` prints them all. A light goes around the button that is meant. `-RvNoFirstLine` leaves all of it out.

One strip of paper above the build bars, with one sentence, and a cross to close it. **It looks at the world and not at the clicks**, so it is never behind, also when the player does things in another order, and it needs nothing in a saved game.

| The company has | The strip says |
| --- | --- |
| Nothing | Bring people from one place to another, and earn money with it. A bus line is the easiest beginning: click on Roads, and then on Bus stop. |
| One stop | Now a second stop, some streets away in the same town. |
| Two stops, no depot | Buses are bought in a depot. Click on Depot, and then beside a road. |
| A depot, and still a tool in the hand | Put the tool away with the right button. Then click on the depot. |
| A depot, no vehicle | Click on the depot, then on Buy, and choose a bus for passengers. |
| A vehicle without orders | Click on Orders, then on Add stops, and then on your two stops. |
| Orders, but it stands in the depot | Click on Start in the window of the bus. |
| A vehicle on its way, no money yet | The first people wait at the stops already, goods come after a vehicle was there. The button Fast makes the time go quicker. |
| Its first money | Well done, this line works. Longer ways pay more, and more buses bring more people. (Goes away after a minute, and does not come again.) |

- The words Roads, Bus stop and Depot in the sentence are the names on the buttons, and that button gets a soft light around it. No arrows, and no window that stops the game.
- A player who begins with a truck or a train gets the same strip: the sentences for depot, orders and start only change the name of the vehicle.
- It never comes back after the first money of the player, in any game. That is one more value in `rvui::Taste`, "Help for the first line", with a switch in "Your choices" to see it again.
- It can be written without Unreal: `rvui::NextStep(world, ask, hand)` gives the sentence and the button, and `trial.cpp` can check after each of its steps that the sentence asks for the step that follows.

Size at first: about 60 lines in Ui, a test in `trial.cpp`, and 20 lines in the game to draw it. Nine sentences to translate.

## Fewer clicks

With buttons only, a first bus line took 19 clicks from the start to a bus that drives. For version 34 it takes 15:

| Before | Now | Clicks less |
| --- | --- | --- |
| Put the tool for depots away, and then click on the depot | A click on a depot that stands there opens it, also with that tool in the hand, and the tool goes away. The words beside the mouse say so | 1 |
| In the shop: "All cargo", and then "Passengers" | The shop begins with passengers when the nearest own stop is one for passengers | 2 |
| Put the tool "Add stops" away, and look for Start in the window of the bus | Start is in the window of the orders and in that of "Add stops". It also puts that tool away | 1 |
| Start could be clicked before the bus had orders, and then it drove nowhere | It is grey, and says why. "Start all" leaves such vehicles in the depot | 1, for who did that |

Nothing opens by itself after a depot was built, as in the rule file about the build menus. `ui_trial_bus` and `ui_trial_tram` go the new way, the others still put each tool away by hand, so both ways stay tested. The line of help follows both.

## Four words elsewhere, without the strip (built for version 34)

1. **The window Orders:** when it has two stops and the vehicle still stands in the depot, the button Start is there too.
2. **The vehicle window:** Start is grey without orders: "First give it orders: it has nowhere to go."
3. **The shop, opened from a depot near a stop:** it begins with the cargo of the nearest own stop: passengers beside a bus stop.
4. **Every window of a building tool:** its last line says "The right button puts the tool away."

Number 1 and 4 help also those who know the game.

## To decide

- **Is it good that a first bus line brings so little so late?** The strip explains it, but does not change it. A small change of the rules would help more, for example that some people already wait when a stop is built in a town. That is for the maps and vehicles threads, and changes what a game is like, so Joris should say yes first.

## The second lesson: a railway

Since the version after 37 the strip goes on when the first line earns and it was no railway: "Now a railway: a train can bring grain from the farm to the mill." It names the industries of the player's own map: near the first stops, 0.9 to 5 km apart, grain first. With real stocks it also prefers who goes on taking it: a power station or a bank does so for ever, a mill is full after one to three years when nobody fetches the food, and a steelworks or kite works needs a second thing that the player does not bring. Played in sixteen worlds, four of each climate: before, the train of 4 of them still earned in its fifth year, now of 9, and none stops because something else is missing. In toy land no works takes one thing for ever, so there it is always the jam kitchen. In The River Bend it is always the farm and the mill (`ui_trial_lesson` builds both lines there with clicks). A light on the land shows both ends while the track is drawn.

- It ends when a train earns, or when the company has six vehicles: whoever has those knows how. The cross ends it at once, as before.
- A world without such industries ends after the first line, as before.
- It needs nothing in a saved game. In a game that is opened later, it goes on while there are fewer than six vehicles and no train that earns.
- Unreal needs no new code: `FirstLine::Look` says it.
