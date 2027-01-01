# Languages

The game speaks English and Dutch (`Game/Content/Languages/nl.txt`). German, French, Spanish, Italian and Portuguese (of Portugal and of Brazil) come later. This is how it works, and what every builder does so that no code has to change later.

## The idea

All code says everything in English. The last step before drawing looks the finished sentence up in the language of the player. So everybody in one game can have a language of their own, a translation can never make two computers different, and what is not translated yet stays in English.

`Languages/english.txt` holds every sentence, with gaps for names and numbers: `{1} arrives in {2}.`

## For builders: five rules

1. **Whole sentences.** `name + " has no way to " + place + "."` is fine: that becomes `{1} has no way to {2}.`, and a translation can turn the order around. Not fine: a sentence made of halves that only make sense in English, such as `"The " + colour + " " + thing`, an "s" added for more than one, or a word cut from a sentence.
2. **One and more.** Write both words in full: `n == 1 ? " train" : " trains"`, or `Many(n, "train", "trains")`. Never `"train" + (n == 1 ? "" : "s")`.
3. **The same word with two meanings** ("Open" on a button and "Open" as a state) is no problem on a button, title or column, because a translation can differ there. Elsewhere choose another English word.
4. **Room.** German and French are often a third longer, and short words even half. Never give a text a fixed width: let it wrap, or let the column grow. Put a picture beside a button instead of a longer word. Try it with `Pretend(sheet)`: accents everywhere, a third longer, and `[ ]` at both ends, so that a text that is cut off or put together is seen at once.
5. **After a new text:** `python3 Scripts/words.py > Languages/english.txt`. The tests `ui_words_1` to `ui_words_4` go through the windows, a quarter each. They name each text that no translation could reach, and for every file in `Game/Content/Languages` each text that still holds an English word, that shows money or numbers in the English way, or that ends with dots because it is too long for its place. So a new sentence needs its Dutch in the same change. When it is made of parts (`3 trains`, `Coal: 12`), add a line to `Languages/joints.txt` and run the script again.

Names of towns, companies and people, and what a player types, are never in these files. `Languages/same.txt`, by hand, holds what is the same in every language, such as names of models and makers: a translation need not have it.

## For the picture

```cpp
std::vector<rv::Language> all;             // One for each file in the folder Languages, and for those of add-ons.
rv::FillBases(all);                        // Once: Brazil takes from Portugal what it misses, and the other way round.
int which = rv::Suits(all, SystemLanguage); // The first time. -1: English. After that the choice of the player.
rvui::Finish(language, taste.style);       // Money, numbers, units and dates as the player likes them. Again when the style changes, on a new copy.
taste.tongue = language;                   // Then the windows leave their texts as they are, and the translation writes the numbers.

Sheet sheet = game.Make(ask);
rvui::Translate(language, sheet);          // The last thing. Also translates what its buttons answer later.
language->Say(text)                        // For every other text: messages, news, names in the world.
```

- `Style` (likes.md) comes after the translation: `$ 1,250` is found in the list, and `Finish` makes `€ 1.250` of it, with the words for units and months of that language. Without a language `Make` does it. Each language suggests a style with its lines `likes`. The player gets it with the language, unless something else was chosen before.
- Translate a window when it is made, not in each frame.
- The font Nunito has all letters of these languages (checked in both files). In French a space stands before `:` `;` `!` and `?`: use the fixed space U+00A0, because the narrow one U+202F is not in the font.
- Pictures and icons never hold words.

## For translators

`python3 Scripts/words.py nl.txt` gives what `nl.txt` does not have yet.

```
language pt-BR              the language, with a region when it matters
name Português (Brasil)
base pt-PT                  what is missing here comes from there. Without this line another "pt" is found by itself
likes thousands = 1         how numbers and money are written there: 0 a comma between the thousands, 1 a point, 2 a space
likes sign = €              also: days, sign-behind, units, as in likes.md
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
- Of several that fit, the one that leaves the least English wins. A text is said line by line, and when it is not in the list as a whole, sentence by sentence. A full stop at the end may be missing.
- Do not make a sentence of two halves to save a line: a whole sentence always sounds better.
- At this moment the game does not tell where a text stands, so `in button`, `in title` and `in column` only work for who calls `Say` with a place. Choose a word that fits everywhere.
- A small word gets a capital at the beginning by itself.

## How to write a translation

Asked by the owner of the game on 2027-01-01, for every language: think from what the option does, not from the English words. The first Dutch was correct and still read like translated English. So:

1. **One window at a time, with its picture open.** A copy of `Ui/tests/words.cpp` that writes each window as a picture is in the project files: `riverfold-dutch/parts/pics.cpp`. Read the code of the button when its purpose is not clear.
2. **Say first in your own words what it does**: what happens when I click, what does this number tell me? Then write what a game, or a transport company, in that country calls it. Only after that look at the English again, to check that nothing is missing.
3. **A button is an action**, in the form that programs in that language use: in Dutch and German the infinitive (`Verkopen`, `Haltes toevoegen`), not an order to the player.
4. **One thing, one word**, in every window, tip, message and page of the help. Keep a list while you work, and change all places when a word changes. A text that names a button uses the word that is on the button.
5. **Use the words of the trade**: gate, runway, platform, timetable, load factor, depreciation. Explain nothing with a longer description when the language has a word for it.
6. **Settings**: a short name for what it is, then one line that says what you get. No "whether" and no "how".
7. **Look at all windows again as pictures when you are ready.** A wrong word is seen at once between the others, and hardly ever in a list.

Examples of the second Dutch round:

| English | First, too literal | Now | Why |
|---|---|---|---|
| Last year | Laatste jaar | Vorig jaar | The year before this one |
| Books of {1} | Boeken van {1} | Financiën van {1} | Income and costs |
| Add stops | Haltes erbij | Haltes toevoegen | An action |
| Empty | Leeg | Lijst wissen | It deletes all orders |
| Driver's seat | Bestuurdersstoel | Meerijden in cabine | What you get to see |
| Room | Ruimte | Capaciteit | How much fits in |
| Every | Elke | Interval | Time between two vehicles |
| Went away | Weggegaan | Verloren | Travellers that gave up |
| Beside the line | Naast de lijn | Aankleding | Trees, fences and paths along it |
| As it comes, By itself | Zoals het komt, Vanzelf | Automatisch | The game chooses |

### English words with two meanings

The translation can't see where a word stands, so these get one word where the language needs two. Since version 48 each has another English word in the code. The Dutch for it is ready at the end of `nl.txt`.

| English | Where | Better English | Dutch now, and then |
|---|---|---|---|
| Last year | setting for the year of the final result (`Sim/src/economy.cpp`) | Final year | Vorig jaar: wrong. Laatste jaar |
| Service | tab of the map (`map.cpp`) | Coverage | Onderhoud: wrong. Bereik |
| Flows | tab of the map | Transport flows | Doorstroming. Vervoersstromen |
| Building | over the bays of a yard (`bars.cpp`, `stops.cpp`) | Roof over bays | Bouwen: wrong. Overkapping |
| People | line of departed travellers in the graph of a town (`towns.cpp`) | Passengers | Inwoners: wrong. Reizigers |
| Number | sorting vehicles (`fleet.cpp`) | Vehicle number | Aantal: wrong. Voertuignummer |
| Road | tab of lists of vehicles (`fleet.cpp`, `groups.cpp`, `shed.cpp`) | Road vehicles | Weg, which also means "gone". Wegvoertuigen |
| What it does | title of a column in the list of vehicles | Status | Status, but in the settings it should be Uitleg |
| Take away | switch in the building bars, beside Remove | Remove mode | Slopen. Sloopmodus |
| Picture | button of a vehicle (`vehicle.cpp`) | Camera window | Beeld. Cameravenster |
| Name | button to change a name | Rename | Naam. Naam wijzigen |

## What stays English for now

Looked through on 2027-01-01. Everything that `WriteText` draws, the windows, the tips, the news, the newspaper and the ticker are translated. These are not:

| What | Where | What it needs |
|---|---|---|
| Names on the boards of great works and waypoints in the world | `RvNearShow.cpp`, `FRvWords` | `RvBare(W.Text)` there, on the game thread, but not for the signs that players write. The boards must be made again after another language |
| The two example stories and the example add-ons | `Scripted/*.txt`, `AddOns/*` | An add-on can bring its own words: `file language nl` in add-ons.md |
| A report that a player sends | `RvFillReports` | Nothing: who makes the game reads it |
| The log, and answers of the server without a window | `UE_LOG`, `Server` | Nothing |
| Names of companies, towns, models and makers; licences in the credits | `Languages/same.txt` | Nothing: they are names |
