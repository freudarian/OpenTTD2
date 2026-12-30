# Languages

The game will speak English, Dutch, German, French, Spanish, Italian and Portuguese (of Portugal and of Brazil). Nothing is translated yet. This is how it works, and what every builder does so that no code has to change later.

## The idea

All code says everything in English. The last step before drawing looks the finished sentence up in the language of the player. So everybody in one game can have a language of their own, a translation can never make two computers different, and what is not translated yet stays in English.

`Languages/english.txt` holds every sentence, with gaps for names and numbers: `{1} arrives in {2}.`

## For builders: five rules

1. **Whole sentences.** `name + " has no way to " + place + "."` is fine: that becomes `{1} has no way to {2}.`, and a translation can turn the order around. Not fine: a sentence made of halves that only make sense in English, such as `"The " + colour + " " + thing`, an "s" added for more than one, or a word cut from a sentence.
2. **One and more.** Write both words in full: `n == 1 ? " train" : " trains"`, or `Many(n, "train", "trains")`. Never `"train" + (n == 1 ? "" : "s")`.
3. **The same word with two meanings** ("Open" on a button and "Open" as a state) is no problem on a button, title or column, because a translation can differ there. Elsewhere choose another English word.
4. **Room.** German and French are often a third longer, and short words even half. Never give a text a fixed width: let it wrap, or let the column grow. Put a picture beside a button instead of a longer word. Try it with `Pretend(sheet)`: accents everywhere, a third longer, and `[ ]` at both ends, so that a text that is cut off or put together is seen at once.
5. **After a new text:** `python3 Scripts/words.py > Languages/english.txt`. The test `ui_words` goes through the windows and names each text that no translation could reach. When it is made of parts (`3 trains`, `Coal: 12`), add a line to `Languages/joints.txt` and run the script again.

Names of towns, companies and people, and what a player types, are never in these files.

## For the picture

```cpp
std::vector<rv::Language> all;             // One for each file in the folder Languages, and for those of add-ons.
rv::FillBases(all);                        // Once: Brazil takes from Portugal what it misses, and the other way round.
int which = rv::Suits(all, SystemLanguage); // The first time. -1: English. After that the choice of the player.

Sheet sheet = game.Make(ask);
rvui::Translate(language, sheet);          // The last thing. Also translates what its buttons answer later.
language->Say(text)                        // For every other text: messages, news, names in the world.
```

- `Style` (likes.md) is done already in what comes from `Make`, and always before the translation. Each language suggests a style: a comma or a point in numbers, the order of a date.
- Translate a window when it is made, not in each frame.
- The font Nunito has all letters of these languages (checked in both files). In French a space stands before `:` `;` `!` and `?`: use the fixed space U+00A0, because the narrow one U+202F is not in the font.
- Pictures and icons never hold words.

## For translators

`python3 Scripts/words.py nl.txt` gives what `nl.txt` does not have yet.

```
language pt-BR              the language, with a region when it matters
name Português (Brasil)
base pt-PT                  what is missing here comes from there. Without this line another "pt" is found by itself
ones 0 1                    numbers that count as one thing. Without this line only 1

en There are {1} trains in this depot.
to Há {1} trens neste depósito.
one Há {1} trem neste depósito.

en Open
to Offen
in button Öffnen            another word on a button. Also: in title, in column

en coal
to Kohle
kind f                      a mark of your own, here for the gender
form of der Kohle           a form that sentences can ask for

en {1} is full.
to {1} ist voll.
when 1 f Die {1} ist voll.  when the word in gap 1 has the mark f

en the price of {1}
to der Preis {1.of}         asks for the form. A word without it comes as it is
```

- Gaps may change their order. What stands in a gap is translated by itself.
- `few` is for languages with another word after 2, 3 and 4.
- A sentence can also be translated for one word: `en Coal is full.` goes before `en {1} is full.`, because the sentence with the most letters of its own is used.
- A small word gets a capital at the beginning by itself.
