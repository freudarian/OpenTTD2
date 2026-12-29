# Headquarters

`rvart/head.h` draws `rv::Headquarters` in its five sizes: a cottage with a garden, a house of brick, a palace with a dome, a palace with a tower, and a skyscraper. Run `RvMakeAssets` again: `Head_Badge`, `Head_Board`, `Head_Banner` and `Head_Frame` are new (965 pieces). The rest comes from the kit of the town.

```cpp
HeadArt art;
art.size = head.size;
art.seed = company.id;
art.frame = Frame{{head.x / 1000.0, head.y / 1000.0, head.z}}.Turned(head.turn);
art.colours[0] = ...; art.colours[1] = ...;    // The two colours of the company, linear.
art.landing = /* a slab with `roof` == company.id exists */;
art.year = /* the year in which it reached this size */;
art.base = /* floor minus the lowest land on the site */;
TownLook look = BuildHead(art);                // still, moving (flags, a lift) and marks (lamps), as for BuildTown.
```

- Make it again when `size`, the colours or the landing change.
- The door looks along x. All of it stays within the site of 26 x 26 m, apart from the crowns of trees and the ends of flags.
- `landing` includes the pad, a windsock and lamps, with the pad at `HEAD_PAD` = 11 m, as `ROOF_TOP` in the rules. Don't draw another one for that slab. Small buildings get a steel frame with stairs around them. The largest two have their towers at the back corners then, so that the air above the pad is free.
- The largest size is of stone before 1955 and of glass later. Keep the year of the last growth, or a standing tower changes when 1955 comes.
- The badge, a sun above a track, is our own design. Its field takes the colour of the company.

Samples: `rvart_export out.obj -1700` to `-1704`, `-1705` to `-1709` with a landing, `-1710` the stone tower, `-1711` all in a row.
