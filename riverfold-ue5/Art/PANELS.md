# The look of all windows

One calm style for every window: warm paper, a title bar in the colour of the company that the window is about, soft clay buttons, icons first and few words. `rvart/panel.h` gives the colours, the sizes and the pictures. There are no assets. Picture: project file `riverfold-art/unreal-windows/style.png`.

## Rules

1. **One window, one question.** The answer stands at the top left and is the largest text. Details come below or in another window.
2. **Icons before words.** A button has an icon, and a word when there is room. A button with only an icon always has a `Tip` with its name, its key and one short sentence. Names, numbers and dates stay text.
3. **One `Main` button at most**, for what most players want here. `Danger` only for what cannot be undone. `ButtonOn` (amber) is what is chosen. The company's colour never means "chosen".
4. **Colour never alone.** Less money has a minus, more a plus, each line in a graph its own sign, a choice its place.
5. **Not possible now** is `ButtonOff`, with the icon at 35%. Its `Tip` says why, with the message that the rules give.
6. **Amounts stand at the right** of their column. All digits of the font have the same width.
7. **Same place, same thing.** Close is at the top right, tabs are below the title, actions in a row at the bottom left, and `Place` (show it on the map) is always the pin.
8. An empty list says in one line what would fill it.

## Sizes

All in units: the height of the screen is 1080 units, like `S = ClipY / 1080` in the game, times the player's own setting. See `rv::art::ui`.

| What | Units |
|---|---|
| Steps between things: close, normal, from the edge | 8, 16 (`GAP`, `PAD`) |
| Title bar; row of a table; tab | 40; 32 to 34; 40 |
| Button; large button; button on the bar | 34; 40 to 42; 46 |
| Icon in a row or button; in a large button | 26; 34 |
| Text: small, normal, name or number, title, large number | 13.5; 16; 17 bold; 19 bold; 24 to 26 bold |
| Widths of windows (the default) | 400, 560, 620 or 770 |

At 3440 x 1440, normal text is 21 pixels high and small text 18. Nothing is smaller than `SMALL`.

## Colours

`PaletteOf(Mood::Day)` is light paper, `Mood::Evening` is dark, as a choice of the player or for the night in the game. `ink` for text, `soft` for names of rows, `good`, `bad`, `gold`. All of them have a contrast of at least 4.5 on `paper` and `card` (tested), so never use others for text. On a title or `Main` take `InkOn(accent)`.

`PaintOf(n)` and `NameOfPaint(n)` are the 16 colours for `rv::Company::colours`. Use the same ones for vehicles, buildings, the map, faces and windows.

## Pictures

```cpp
SkinPicture p = DrawSkin({Skin::Button, S, Mood::Day, PaintOf(company.colours[0])});   // Once for each skin, size of the screen, mood and accent. Keep the texture.
```

- A picture in nine parts: four corners of `p.corner` pixels, the rest is stretched. Draw it `p.out` pixels larger on each side than the button or window: that is the shadow. Clicks only count inside. Where something is smaller than two corners, shorten the corners.
- Only `Title`, `Main…` and `Fill` depend on `accent`. The others are the same for all companies.
- `Tab…` stand on a `Card`: the chosen one goes 2 units further down, over the edge of the card.
- `Fill` lies on `Track`, at least as wide as it is high. A slider is `Track`, `Fill` and `Thumb`.
- `RowOver` and `RowOn` are half clear. Between rows there is a line of one pixel in `line`.
- **Graphs:** `DrawGraph` gives lines or bars, and in `ticks` where the numbers at the left belong. Draw it again only when the numbers, the size or the chosen line change. `DrawGraphSign` is the sign of a line for the list of names beside it.
- **Glyphs:** `DrawGlyph` for arrows and pause on light buttons, where the icons are too pale.
- **Icons on paper:** make the texture of icons with `edge = PaletteOf(mood).edge`, one for each mood.
- **Faces:** `DrawFace` with `{PaintOf(colours[0]), PaintOf(colours[1])}`, in a `Field` that is 4 units larger on each side.

## The bars at the bottom and the top

Joris chose the small landscapes (2026-12-29): each group of tools has its own bit of the world. `rvart/bar.h` draws them, no assets. Picture: project file `riverfold-art/unreal-bar/bars.png`.

```cpp
BarPicture p = DrawBarButton({Scene::Ways, Press::On, S, 1, Mood::Day, PaintOf(company.colours[0])});  // Keep the texture: one for each scene, state and size. Only On depends on the colour.
draw p at (button.x - p.x, button.y - p.y);  draw the icon, p.icon pixels, at (p.icon_x, p.icon_y) in that picture;  the number of the key at (p.key_x, p.key_y).
```

- **Bottom bar:** `size` 1, buttons of 62 x 64 units, 4 between them and 14 between groups, the lower edge 24 units above the edge of the screen. Behind them goes `DrawBarLedge` from the first button to the last, 22 units longer than they are.
- **Top bar and other small buttons on the map:** `size` .62, buttons of 38 x 40. Inside windows keep the `Skin::Button…` ones: many pictures below each other make a window restless.
- **States:** `Over` rises 3 units and gets lighter, `Down` is pressed in, `On` rises 7 units with a sunset and the company's colour around it, `Off` is grey. Draw the icon of `Off` in grey at 42%. Clicks count in the same place in every state.
- **Icons** need the rim for paper: `edge = PaletteOf(mood).edge`.

| Scene | For |
|---|---|
| `Land` | raise, lower, smooth, flatten, plant, rocks |
| `Ways` | roads, tracks, bridges, tunnels, footpaths |
| `Town` | stations, stops, depots; at the top: towns, industries, stations, companies |
| `Rails` | signals, waypoints, trains and all other vehicles |
| `Earth` | remove, undo, redo, clear |
| `Water` | canals, locks, docks, shipyards, ships, buoys |
| `Air` | airports, helipads, aircraft |
| `Desk` | money, news, graphs, settings and other windows |
| `Time` | pause, play, faster |
| `Streets` | trams: all tools of the tram bar |

**The five bars to build with** (railways, roads, trams, waterways, airports): `tools/build_bars.py` draws an example of each with its scenes and icons. The first button, always `On`, says which bar it is: `Train`, `Bus`, `Tram`, `Ship`, `Aircraft`. The pictures for the choice windows are in [CHOICES.md](CHOICES.md).

`tools/bar_sheet.py` draws both bars over a picture of the game, and is an example of the placement.

## Text

`fonts/Nunito-Text.ttf` and `fonts/Nunito-Head.ttf` (bold): Nunito by The Nunito Project Authors, SIL Open Font License 1.1, see `fonts/OFL.txt`. It must stand in the credits, and the license goes along with the game. They are two fixed weights (600 and 800) of the original, because a font with a sliding weight shows its thinnest one in many programs. In Unreal, a `FSlateFontInfo` can take the path of the file, and `FCanvasTextItem` can draw with it (not tried).

`fonts/Bevan.ttf`: the letters of the logo, for the signs of the main menu. Bevan by The Bevan Project Authors, the same license.

`Skin::Sign`, `SignOver`, `SignDown`, `SignMain` and `SignMainOver` are those signs: green with a gold rim and round bites out of the corners. At least 52 units high, and the same by day and in the evening.

## Try a window without Unreal

`tools/windows.py` draws windows with exactly these pictures: `Board(program, 3440, 1440)` with `window`, `button`, `text`, `icon`, `face`, `bar`, `graph` and so on. `tools/windows_sheet.py` makes the sheet with the style and is an example for each part. Both need `rvart_panels` from CMake, and Pillow.

`panel.cpp` runs in the game, like `icon.cpp` and `face.cpp`.
