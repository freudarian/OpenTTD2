# Working in Riverfold

For everyone who builds or reviews in this folder. It does not apply to the rest of the repository.

**Solve the whole task with the least new code.** Less code is the means. The complete feature is the goal.

## Before you write

1. Read [README.md](README.md), the parts of [Docs/borders.md](Docs/borders.md) that your change touches, and the guide of your subject in `Docs/`.
2. List every place the change must reach: callers, saving and loading, `Digest()`, multiplayer, preview, window, visible button, words in `Languages/`, tests, guide.
3. For a fault: look at every caller of the function first, then repair the cause once, in the shared code.

## Choose the first that fully works

1. Riverfold already has it: use it as the code around it does.
2. C++20 or Unreal has it, and it may be used there (`Docs/borders.md` says what `Sim/` may not use).
3. A library that is already here. Don't add one for a few lines.
4. Otherwise the least code that works and that a reader understands at a glance.

- No layer, setting or "for later" code that no task asks for. Remove what your change makes useless.
- Of two solutions of equal size, take the one that is right in the rare cases.
- Keep the structure of the code around it. No tidying outside the task: others work in the same files.
- A comment says why, not what. A shortcut with a known limit gets one: `// shortcut: <the limit>, <when to replace it>`.

## Never leave out to write less

- **A feature.** The roadmap and the gameplay descriptions are asked for, all of them. When a task is vague, they decide, not the smallest version. Every function has a visible button.
- **Looks.** Detail, variety and smooth changes between near and far are part of the task. Never trade them for fewer lines; for speed only with a measurement, and when Joris agrees.
- **A test.** New logic in the rules gets a test that fails when it breaks, and new kinds of commands go into `Wild` and `Healthy`. Never remove or loosen a test to make it pass.
- **A check** of what comes from a file, a player or the line, and care for saved games. Code that moves keeps its checks.

## Always true here

- All work is our own. No code, data or translated code from OpenTTD or from the older `riverfold/` folder: the license of Unreal forbids it.
- `Sim/` is plain C++20, without Unreal, clock, camera, files or network. Only `Do(command)` and `Step()` change the world, and a refused command changes nothing.
- The same commands and steps give the same world on every computer. Shorter code that changes a digest is a change of the rules, not a clean-up.
- Nothing may throw. The table in [Game/Check/README.md](Game/Check/README.md) says what to write instead, also where the standard way is shorter.
- The picture only reads the world. The preview shows what will be built.
- Limits at 3440 x 1440: 95% of frames within 18 ms, 99% within 25 ms, none over 50 ms.

## Checking

- While building: only the tests of what you changed (`Scripts/sim.sh PART`, or `ctest -R`). One full test for each milestone.
- Unreal code that was not built: `Game/Check/strict.sh` must find nothing.
- End your report with what you left out, what you did not check, and any risk.

The way of writing less follows the idea of [Ponytail](https://github.com/DietrichGebert/ponytail) (MIT), in our own words. The plugin and its hooks are not used here: don't install them for this project.
