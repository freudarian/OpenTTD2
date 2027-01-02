# The help window

Window 350, `Ui/include/rvui/help.h` and `Ui/src/help.cpp`, drawn as all windows. 20 short pages, each with one picture, a search, and links between them. A page tells how something works and shows its button. The strip for a new player ([first-minutes.md](first-minutes.md)) leads step by step; the help is for looking things up.

## How a player gets there

- The question mark at the right end of the small buttons at the top left, "Help" in the main menu, and F1. Shift + F1 has the list of all keys.
- The question mark in the title of each window that has a page (`TopicOf`). Windows without one have no mark.
- With a tool in the hand F1 opens the page about that tool (`HelpHere`), and the tool stays in the hand. When something was refused, a "?" stands beside the words.
- **Show me:** a button on a page opens the build bar, and a gold light shows the right button on it for ten seconds (`Act::show`, `Pointer`, `ARvHud::DrawFirstLight`). It goes before the light of the strip.

- **Lesson:** six pages have a button that opens the lesson about the same thing: [lessons.md](lessons.md).

There is one help window at a time. Another page takes the place of the one that is open.

## Rules for the texts

1. **No number, price, year or key in a sentence.** They stand in the list below it, and come from the world, `tuning.h`, the models and the player's keys: `Costs`, `Far`, `Cheapest`, `Key`. So they are never out of date. In the main menu there is no world, so no prices.
2. A sentence that only holds with a setting asks for that setting: `if (!w || p.Of(Setting::Councils))`.
3. Names of buttons and windows are written as they stand there. Who renames a button looks here too.
4. Each sentence is a text of its own for the translation, at most about 110 letters. Nothing is joined out of halves.
5. At most six sentences. What needs more is a page of its own.
6. Every sentence was compared with the code or the guides of this game. Never take one from another game or its manual.

## A new page

A value in `Topic` before `COUNT`, a line in `LeafOf` (picture, icon, name, what else somebody may search for), a `case` in `Write`, and the windows it belongs to in `TopicOf`. A picture of its own: `Art/CHOICES.md`. `ui_help` fails when a picture is used twice, when no page leads to the new one, or when a "Show me" finds no button.

To open a page from elsewhere: `Go(HelpOn(ask, Topic::Signals))`.

## The search

It looks in names, other words, sentences and facts, in English and in the language of the player (`Taste::tongue`, which the game fills in and nobody keeps). The result shows the sentence that was found.

## Tests

`ui_help`: pages, links, "Show me" on every bar, prices after a change of the rules, the search also in Dutch, and the question mark. In Unreal: `-RvTest=keys` presses F1.
