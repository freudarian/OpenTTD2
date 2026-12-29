# Faces of company managers

Founders and tycoons with a character of their own, since 2026-12-29, as Joris asked: natural proportions and closed mouths, with bold suits and patterns, dyed hair, striking glasses, jewellery and beards on a bright background in the colour of the company. The ten numbers mean the same parts as before, with the same number of choices, so rules and saves don't change. Only the pictures do.

- The colours and patterns of the clothes and the jewellery follow from the choice of clothes, the glasses and the head. Cloth always stands out against the background, so it also changes with the colours of the company.
- The background has waves, rays, bands or arcs in two flat colours over the whole picture, without a gradient, as Joris asked. The rays and arcs start at a lower corner. Nothing is centred on the head, because Joris saw a halo in it.
- Colours of hair 5, 6 and 7 are dyed (pink, teal, violet): eyebrows and beard then keep a natural colour.

`rvart/face.h` draws a small picture from the ten numbers in `rv::Company::face`. There are no meshes and no assets: `DrawFace` gives the pixels, and the game makes a texture from them.

```cpp
FaceArt art;
art.parts = company.face;
art.colours[0] = ...; art.colours[1] = ...;    // Of the company: behind the head, and mixed into the pattern behind it. Linear.
art.width = 256; art.height = 320;
std::vector<uint8_t> pixels = DrawFace(art);   // Worker thread, about .15 s at this size. RGBA, sRGB, from the top row down.
```

- In Unreal: `UTexture2D::CreateTransient(width, height, PF_R8G8B8A8)` with `SRGB` on, then copy the pixels. Draw it at the size of the window on the screen, or larger with mips. Keep it until the face, the colours or the size change. One picture serves the company window, the newspaper and the message of a rival.
- For the newspaper before the time of colour, take the colour away in the widget.
- `FACE_CHOICES` says how many choices each part has, and `NameOf` gives its name. The parts in their order: skin (8), head (6), hair (20, with a headscarf and a turban), colour of the hair (10), eyes (12), eyebrows (6), nose (8), mouth (8), beard and freckles (9), clothes and glasses (32: eight sets of clothes, each without glasses, with large round ones, with bold ones with raised corners and with gold ones with coloured glass).
- **For a window where players make a face:** begin with `Settled(company.face)`, let two arrows step through each part from 0 to its number of choices, and send the result with the command. A button for chance fills ten numbers from 0 to 255.
- **Chance:** a number of at least the number of choices comes from chance. Then `Settled` picks a choice that goes well with the rest: no beard with long hair or painted lips, and half of the faces without glasses. `DrawFace` does this by itself, so the numbers that the rules draw work as they are. A number below that is always exactly that choice.
- New choices would change the faces of old games, except at the end of a part and with a new version of the rules.
