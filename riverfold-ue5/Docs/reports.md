# When the game stops: reports

`Ui/include/rvui/black_box.h`, test `ui_black_box`. In Unreal: `RvReports.cpp`.

**Nothing leaves the computer by itself.** The game writes what happens to a small file, and that is all. The player can open the folder and send a report to somebody.

- While the game runs, `Saved/Reports/running-1.txt` gets one line for each thing: the program and the computer, windows that open, each command before it runs, why one was refused, loading and saving, and once in a minute the day, the time of a picture and the memory. Each line is given to the system at once, so it is there also when the program is killed.
- A game that ends well removes the file. When one is still there at the next start, it becomes `Riverfold report 2026-12-30 14-03-22.txt` (UTC), and the window "Reports" opens once over the menu. That can also be a computer that was switched off, and the window says so.
- When the rules asked for something that was not there (`rv::Missed()`, `rv/safe.h`), a line says how often and where first. Such a game goes on with an empty value, so it can be wrong without anybody seeing it. A saved game or a world of a host that does so while loading is refused as damaged.
- The handler of a crash (`FCoreDelegates::OnHandleSystemError`) adds the text of the engine (`GErrorHist`). It asks for no memory: the name of the file is ready since the start.
- The window is also behind "Reports" in "Your choices". "Write one now" is for something strange that did not stop the game.
- At most ten reports, each at most 400 kB. The older half of a long evening is dropped.

**Private.** Folders of the computer are taken out, because a name can stand in them: only what lies below the folder of the game or of the engine stays (`WithoutPaths`). Messages to others and addresses are never written. Names of companies, stations and vehicles can be in it, because they are in the commands. The report says so at its top.

**For who gets a report.** A line such as `Company 3: NameCompany 0207...` holds the whole command, as it goes to other computers. `CommandOf()` gives it back, so the last commands can be done again in the last saved game. Longer than 600 bytes, and it is cut off.

Unreal has its own Crash Report Client. It is not in a package by default, and must stay out: `IncludeCrashReporter` is not in `DefaultGame.ini`.
