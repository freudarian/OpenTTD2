"""Riverfold: writes the letters of the windows as C++, so that the game needs no file for them and tests draw the same ones.
python3 Ui/tools/fonts.py      after a change in Art/fonts. Nunito and Bevan are under the SIL Open Font License: Art/fonts/OFL.txt goes along with the game."""
import os, struct
HERE = os.path.dirname(os.path.abspath(__file__))
for font, file, by in (('nunito_text', 'Nunito-Text', 'Nunito, Copyright 2014 The Nunito'), ('nunito_head', 'Nunito-Head', 'Nunito, Copyright 2014 The Nunito'), ('bevan', 'Bevan', 'Bevan, Copyright 2016 The Bevan')):
    data = open(f'{HERE}/../../Art/fonts/{file}.ttf', 'rb').read()
    size = len(data); data += b'\0' * (-size % 8)
    words = struct.unpack(f'<{len(data) // 8}Q', data)
    with open(f'{HERE}/../third/fonts/{font}.inl', 'w') as f:
        f.write(f'// {by} Project Authors, SIL Open Font License 1.1: see Art/fonts/OFL.txt. Written by Ui/tools/fonts.py from Art/fonts/{file}.ttf.\n')
        f.write(f'static constexpr size_t {font.upper()}_SIZE = {size};\nstatic const uint64_t {font.upper()}[] = {{\n')
        for i in range(0, len(words), 8): f.write(','.join(f'0x{w:x}' for w in words[i:i + 8]) + ',\n')
        f.write('};\n')
