# The look of all windows

Warm paper with clay buttons, as `Art/PANELS.md` describes, or its dark evening version (`Taste::dark`). One place decides all of it, so every window, build bar, picker, question and note beside the mouse is alike. Pictures: `riverfold-windows/paper-*.jpg` in the project files, made without Unreal.

## Three steps

1. **What** is in a window: `rvui::Sheet`, as before ([windows.md](windows.md)).
2. **Where** it stands: `Lay(sheet, look, kit)` in `page.h` gives a `Page`: things to draw, and places that listen to the mouse. All sizes are units: the screen is 1080 units high, times `Taste::size`.
3. **Pixels**: `Atlas` in `paint.h` holds all panels, icons and letters in one picture. `Weave(page)` gives rectangles that take pieces from it. A big window is about 2,200 rectangles in one draw call.

`RvPaper.cpp` is the only Unreal code of this: one texture, triangles, and what a click does. The tests draw the same pages with a small canvas of their own, so a picture of a test is what a player will see.

## To change something

| What | Where |
|---|---|
| A colour | `PaletteOf` in `Art/src/panel.cpp`, for light and dark |
| The shape of a panel or button | `DrawSkin`, same file |
| Which skin and ink a button gets | `Felt`, `InkOf` and `SkinOf` in `page.cpp` |
| Sizes and distances | `page.cpp` |
| The width of a window | `WideOf` in `page.cpp` |
| Colours of the game's own panels (money, map, music, keys) | `GRvInks` in `RvPaper.h`, made from the same palette |

## Rules

- **Readable first.** The test `ui_page_contrast` measures every text on its ground, light and dark: at least 4.5 to 1, also for buttons that can't be used. Company colours are made darker or lighter until the title can be read.
- **Colour alone never tells.** What can't be used is paler and its reason stands in the note. What is chosen is amber and pressed in. What is wrong is red and has a stripe.
- **Nothing is laid over something else.** Each window that a test keeps is laid out four times (wide, narrow, and while something is dragged) and `Crooked()` looks for texts over each other and buttons that are missing.
- A text that is too long goes on in a second line, then ends with dots. The whole text is in the note.
- A window that is higher than the screen gets a scroll bar. The long list has its own.
- A graph has other signs for each line, not only other colours.

## The cost

Measured without Unreal, on one core of the cloud machine: 0.43 ms to lay out a big window, 0.09 ms to weave it. That only happens when something in it changed: new numbers, another thing below the mouse, scrolling. In all other frames the triangles are drawn as they are. While the numbers stay the same and the mouse is elsewhere, a window that the library made again is not laid out again. New icons take at most 3 ms in a frame, so a window can show its last icons a frame or two later.

## Letters

Nunito in two weights, and Bevan for the signs of the main menu (`Element::head` is `SIGNS`), inside the program (`Ui/third/fonts`, made by `Ui/tools/fonts.py`). It has Latin with all its signs, also those of Vietnamese, and Cyrillic, but no Greek and no Chinese, Japanese or Korean. `Atlas::AddFont` takes another TrueType file for what is missing: needed when such a language comes. `Atlas::Has(letter)` tells.

Licenses: Nunito and Bevan are under the SIL Open Font License 1.1 (`Art/fonts/OFL.txt` goes along with the game, and it stands in the credits window). `stb_truetype.h` by Sean Barrett is in the public domain, or MIT: no thanks are required.

## Choices

- Light is usual and dark is a setting: chosen by Joris on 29 December 2026. The landscapes on the bars too.
- Dark also makes the landscapes of the bars darker.
- The size changes the windows, not the bars at the edges, the map and the panel with the money.
- Names over the land stay small dark labels: light paper everywhere would hide the land.
