# Keys and dragging

Everything that a key does stands in one table, in `Ui/src/keys.cpp`. The player can change all of it in the window `Keys` (319), also in the main menu. The usual keys are those that the game had already; new ones got a free key. Dragging in windows is in `Ui/src/drag.cpp`. Both know nothing about Unreal.

## Keys, for the game

1. One `rvui::Keyboard` for the player. In each picture: `for (name : keyboard.Watch(taste))`, look at `FKey(name)`: is it down, or was it just pressed? Those go into `down`. The names are the ones of Unreal.
2. `Now now = keyboard.Step(taste, down, scopes, typing)`. `scopes` says what is in the hand: `WITH_NOTHING`, `WITH_ROAD`, `WITH_TRACK`, `WITH_BRUSH` or `WITH_PLACE` (`Bench::Scopes()` knows it). `typing` is true while a field has the keyboard. When the program loses the keyboard, give an empty `down`.
3. `now.Held(Deed::Forward)` holds as long as the key is down. `now.hit` are those that were pressed just now.
4. For each deed in `now.hit` ask `ActOf(deed, ask)` first. When it gives an `Act`, carry it out as a click: a window (close it when it is open already), undo, redo, or the music. The others are the game's own: tools, pause, speed, saving, names, places of the camera. `Deed::Map`, `Deed::Credits` and `Deed::CloseAll` are the game's too. `Window::Chat` comes from `Together`.
5. Escape, the left button, the wheel and Alt + F4 stay as they are. Which button turns the camera is a choice of its own: [likes.md](likes.md).
6. Keep the player's keys with the settings: `TextOfKeys(taste)` and `ReadKeys(taste, text)`. Only what differs from usual is in there, so later versions can bring new keys. A strange file does no harm.
7. A button with `Need::Key`: show `input.question`, then call `keyboard.Catch(down)` in each picture instead of `Step`, with the state of `AllKeys()`. When it gives a text, that is `given.text`. Escape closes the question.
   F1 is `Deed::Help`, the page of the help about what the player does now ([help.md](help.md)); this list is `Deed::KeyList`, Shift + F1.
8. On tips and buttons of the game: `KeyText(taste, Deed::Road)` gives "5", or what the player chose.
9. `KeyHelp(taste, scopes)` is a short list for the corner of the picture, in place of the fixed one.

New for the game, when it has them: `NorthUp`, `KeepPlace1` to `4` and `GoPlace1` to `4`, `Nearer`, `Farther`, `HideAll`, `CloseAll`, `Price` (while it is held a click builds nothing; `Preview` has the price), and `Glass` with one for each `Thing` (the `held` of `Fader::Step`). What the game does not have yet simply does nothing.

**Rules.** One deed can have two keys. The same key can do two things only when these never work at the same time, such as X while drawing a road and X for a brush. Whoever takes a key that is in use gets it, and the window says who lost it. When a usual key becomes free again, its first owner gets it back. Ctrl + S saves and does not move the camera, although S does. With Shift held for moving faster all other keys go on working.

## Dragging, for the game

`Ui/include/rvui/drag.h` shows the calls: `Lift` when the button goes down, `Over` while the mouse moves and once more when it is let go.

| From | What | To |
|---|---|---|
| `Fleet`, a row | The vehicle, or all chosen ones of its kind | A row of `Groups` (also "In no group"), or anywhere in a `Fleet` that shows one group |
| `Groups`, a row | The group with everything inside | Another group, or the first row: out of it |
| `Orders`, a row | The order | Before or after another one in the same list |
| `Shed`, a wagon | The wagon with what belongs to it, or all chosen ones | Any gap of any train there, the end of a train, or the buttons "New train", "Turn round", "Refit" and "Sell" |

- It begins after 5 pixels. A shorter pull is an ordinary click, so nothing else changes.
- Beside the mouse: `load.icon`, `load.text`, and `landing.tip`: green when `ok`, otherwise the reason. An empty tip: show nothing.
- `landing.where` says what to light up: a row, a line before or after it, a gap, a button, or the whole window.
- `Spot::after` is the lower half of a row, or the right half of a cell.
- Near the upper or lower edge of a list, let `ask.from` go on slowly. Two windows must be able to stand beside each other.
- Letting go: if `landing.ask` is there, ask it, as for a button; else carry out `landing.act`. The `Ask` in `go` is for the window below the mouse.
- It is made of the same commands as the buttons, and `Over` reads the world anew each time. So nothing goes wrong when somebody else sells the vehicle meanwhile.

## Tests

`ui_keys_table` (4,000 changes by chance, never two that clash), `ui_keys_keyboard`, `ui_keys_window` (each key for a window opens one), `ui_keys_drag` (each promise is kept by the rules; no wagon is lost).

## In the game

`Private/RvKeys.cpp`: `TakeKeys` (all keys), `DoDeed` (what a key does once), `MoveByKeys` and `HoldMouse` (camera), `LiftAt`, `HoldLoad` and `DrawLoad` (dragging), `RvKeepLikes` (the settings file: `Keys` and `Likes`, beside the volumes). For a new button write `RvWithKey(TEXT("Map"), rvui::Deed::Map)`, never the key itself.

- `DoDeed` has a short table `Own` of the game's own windows. When group 2 replaces one, take its line away: then the key opens the window of `Ui`.
- The tools for stations, depots and signals keep their letters (B C F R V X Y, `ToolKey`) until the ones of `Ui` replace them (group 3).
- A row or cell that can be dragged does its click when the button comes up. All other buttons work at once.
- `-RvKeys`, `-RvShots` and `-RvTest=` neither read nor write the player's choices.
- Not yet: `Price` and `Glass` do nothing, `Picture` and `Chat` wait for groups 7 and 6.
