# Rules for AI agents in OpenTTD2

OpenTTD2 (`freudarian/OpenTTD2`) is Joris's own game, started from [OpenTTD](https://github.com/OpenTTD/OpenTTD) in December 2026. It is developed separately and does not follow upstream.
AI-written changes are welcome **in this fork only**.

This file replaces upstream's AGENTS.md. Where it conflicts with an inherited document, such as "Use of AI" in [CONTRIBUTING.md](./CONTRIBUTING.md), this file wins inside the fork.
Rules marked *(guess)* are not confirmed by Joris yet. Follow them, but ask before relying on one for a large change.

## Never send AI-written work upstream

Upstream OpenTTD does not accept AI-generated contributions, and may block people who submit them.

- Never open a pull request, issue, comment or review on `OpenTTD/OpenTTD`, and never push there. This also covers work that is only partly AI-written.
- Pull requests from a fork can default to the upstream repository. Always name the target: `gh pr create --repo freudarian/OpenTTD2 --base master`. On the website, check that the base repository is `freudarian/OpenTTD2`.
- Do not write `OpenTTD/OpenTTD#123` or link upstream issues in commits, pull requests or comments. GitHub shows such mentions on the upstream issue.
- If a bug also exists upstream, tell Joris. Do not report it yourself.

## Build

Full instructions are in [COMPILING.md](./COMPILING.md). Build in a `build*` folder, which git ignores. The compiler must support C++20.

Linux, without graphics. This is the quickest way to check a change:

```bash
cmake -S . -B build -GNinja -DOPTION_DEDICATED=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOPTION_USE_ASSERTS=ON
cmake --build build -j "$(nproc)"
```

Leave out `-DOPTION_DEDICATED=ON` to get the playable game. That also needs the SDL, FreeType, Fontconfig, HarfBuzz and ICU development packages.

Windows, with Visual Studio 2026 and [vcpkg](https://github.com/microsoft/vcpkg):

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -DCMAKE_TOOLCHAIN_FILE="<vcpkg folder>\scripts\buildsystems\vcpkg.cmake" -DVCPKG_TARGET_TRIPLET="x64-windows-static"
cmake --build build --config RelWithDebInfo
```

The `-G` name must match the installed Visual Studio. For Visual Studio 2022, use `"Visual Studio 17 2022"`.

Keep asserts on while developing. They catch problems early.

## Test

```bash
ctest --test-dir build --output-on-failure --timeout 120
```

On Windows, add `-C RelWithDebInfo`.

- Unit tests are in `src/tests/` and use Catch2. Add new test files to `src/tests/CMakeLists.txt`.
- The `regression_*` tests run scripts in a real game and compare the output with `regression/*/result.txt`. They need a base graphics set such as OpenGFX in the `baseset` folder, see [directory_structure.md](./docs/directory_structure.md).
- Only change a `result.txt` when the new output is intended, and explain why in the pull request.
- Add a unit test for new logic that can be tested without a running game.
- Before a pull request, also run `python3 .github/unused-strings.py` and `python3 .github/script-missing-mode-enforcement.py`.
  On Windows, use `py` or `python` if `python3` is not found. `unused-strings.py` reports false errors there, because it expects `/` in paths and needs `g++`. Rely on the "Unused strings" check on the pull request instead.
- Report what you ran and what failed. Say so if you could not build or test.

## Coding style

Keep upstream's style, described in [CODINGSTYLE.md](./CODINGSTYLE.md). The existing code already follows it, so one style keeps everything readable. *(guess)* The points that are missed most often:

- Indent with tabs. No trailing whitespace.
- `CamelCase` functions, `lower_case` variables, `_leading_underscore` for globals, `this->` for own members.
- A function's `{` goes on its own line. For `if`, `for` and `while` it stays on the same line.
- Write `Type *name`, not `Type* name`. Compare pointers with `nullptr` explicitly.
- Use `/* */` for comments on their own line and `//` only after code.
- Every source file needs a Doxygen `@file` comment. Document functions, parameters and return values.
- Match the code around you. Do not reformat lines you are not changing.

## Game rules that are easy to break

- **Multiplayer sync:** player actions that change the game state go through the command system (`*_cmd.cpp`). Game logic must give the same result on every computer, so use `Random()` there and never `InteractiveRandom()`, the system clock or local settings. See [desync.md](./docs/desync.md).
- **Savegames:** changing saved data needs a new `SaveLoadVersion` entry in `src/saveload/saveload.h`, added just before `MaxVersion`. Never reorder that list. Keep older saves loading. *(guess)* Saves and multiplayer do not have to stay compatible with the original OpenTTD.
- **Text:** add or change text in `src/lang/english.txt`. The other languages no longer get updates from upstream's translators, so leave them alone unless Joris asks for a translation. *(guess)*

## Separate from upstream

- Do not merge, rebase onto or regularly sync with `OpenTTD/OpenTTD`. Do not use GitHub's "Sync fork" button.
- Code may be restructured freely when the task calls for it. Staying close to upstream is not a reason to avoid a change.
- Upstream fixes, including security fixes, do not arrive by themselves. If you come across an important one, tell Joris and bring it over only when asked. Keep the original author's credit.

## Commits and pull requests

- Work on a branch and open a pull request against this fork's `master`. Joris reviews and merges. *(guess)*
- One subject per pull request. Explain what changes for the player and how you tested it.
- Commit messages follow [CODINGSTYLE.md](./CODINGSTYLE.md#commit-message): `<Keyword>: [<Component>] <Details>`, for example `Fix: [Network] Client list shows the wrong company`. Use `Feature`, `Add`, `Change`, `Fix`, `Remove`, `Revert` or `Doc` for players, and `Codechange`, `Cleanup` or `Codefix` for code only.
- Say in the commit message that a change was AI-written, for example with a `Co-Authored-By` line.
- Do not run or edit the release and upload workflows in `.github/workflows/` unless Joris asks. They were made for upstream's servers and stores.

## Licence

The fork stays under GPL v2, see [COPYING.md](./COPYING.md). Keep existing copyright notices and credits. Do not copy in code or artwork with an incompatible or unknown licence.
