"""Writes Sim/src/place_names.inl: names of real places for the towns of a new map, from GeoNames (geonames.org, CC BY 4.0: it must be named in the credits).
The list of places is in the package "geonamescache" on PyPI: unpack it, and give the path of its data/cities500.json. Run it from riverfold-ue5, as `python3 -I Scripts/place_names.py cities500.json`.
The order of the styles is that of rv::NameStyle, and the names of a style must stay as they are once a version was given out: other names are another world with the same number."""
import hashlib, json, math, re, sys

EACH = 620 # Names for a style. A map has at most 400 towns. Wales and Catalonia have fewer: then the names of the style before go on.
# Style, country, part of the country, and how its names tell of the coast, a river, and height.
STYLES = [
    ('England', 'GB', {'ENG'}, r'-Sea$|mouth$|haven$|Bay$|Beach$|^Port|Sands$', r'-on-|upon|ford$|bridge$|brook$|water$|-under-', r' Hill$|ridge$|fell$|dale$|moor$|Edge$|[a-z]hill$'),
    ('Wales', 'GB', {'WLS'}, r'-Sea$|mouth$|haven$|Haven$|Bay$|^Port', r'^Aber|^Pont|bridge$|ford$|^Rhyd|^Glan', r'^Blaen|^Bryn|^Mynydd|hill$|fynydd$|^Pen'),
    ('Scotland', 'GB', {'SCT'}, r'haven$|Bay$|^Port|muir?th$|ness$|Beach$', r'bridge$|ford$|^Inver|water$|^Bridge', r'hill$|Hill$|^Ben|fell$|^Glen|^Loch'),
    ('Ireland', 'IE', None, r'haven$|Bay$|^Port|Strand$|^Dún L', r'bridge$|ford$|^Ath|river', r'hill$|Hill$|^Knock|^Glen|^Carrick|^Slie'),
    ('Netherlands', 'NL', None, r'aan Zee|haven$|zee$|duin$|strand$|^Den Helder|sluis$|sluizen$', r'aan den|aan de|voort$|brug|dam$|drecht$|^Maas|stroom|kade$|rijn', r'berg$|^Berg|heuvel$|^Heuvel'),
    ('Belgium', 'BE', {'VLG', 'WAL'}, r'bad$|haven$|^Knokke|kerke$|^De Haan|^Oostende', r'brug|^Pont|-sur-|^Maas|^Tem', r'berg$|^Mont|mont$|^Roche'),
    ('Germany', 'DE', None, r'hafen$|münde$|haven$|strand$|^Ostsee|siel$|^Timm|koog$', r'furt$|bruck$|brück$|brücken$| am | an der |bach$|^Rhein|münden$', r'berg$|stein$|fels$|^Ober|burg$|höhe$|kirchen$'),
    ('Austria', 'AT', None, r'hafen$', r'furt$|bruck$|brück| an der | am |bach$|^Bruck', r'berg$|stein$|kogel$|^Ober|^Hoch|alp$|tal$'),
    ('Switzerland', 'CH', None, r'hafen$', r'bruck$|brugg$|^Brugg|^Pont|bach$|^Aar|wil$', r'berg$|stein$|^Mont|mont$|^Ober|^Monte|egg$|wald$'),
    ('France', 'FR', None, r'-sur-Mer|-Plage|-les-Bains$|^Port|-Port$', r'-sur-(?!Mer)|^Pont|pont$|^Gué', r'^Mont|mont$|^Roc|-le-Haut|^Puy|^Haut|-Montagne'),
    ('Spain', 'ES', 'not 56', r'del Mar$|de Mar$|^Puerto|^Playa|^Cala|Costa|^Port', r'^Puente|del Río|^Vado|de Duero$|de Ebro$|de Tajo$|^Ponte|^Aranda', r'^Monte|^Sierra|de la Sierra|^Peña|^Cerro|^Alto|^Alcalá|del Monte'),
    ('Catalonia', 'ES', {'56'}, r'de Mar$|^Port|^Platja|^Cala|^Roses|^Calella', r'^Pont|^Riu|d\'Ebre$|de Ter$|de Llobregat$|de Segre$|^Ribera', r'^Mont|^Puig|^Serra|^Castell|^Roca|de Munt'),
    ('Portugal', 'PT', None, r'^Praia|^Porto|^Costa|de Mar$|^Cabo|^Póvoa|^Nazaré', r'^Ponte|^Rio|de Lima$|do Tejo$|^Ribeira|^Ribeiro', r'^Monte|^Serra|^Pena|^Alto|^Castelo|^Covilhã'),
    ('Italy', 'IT', None, r'Marina|^Porto|al Mare|Mare$|^Lido|a Mare', r'^Ponte|sul |sull\'|d\'Adda$|^Fiume|^Riva|Po$', r'^Monte|^Rocca|monte$|^Castel|^Mont|Alta$|^Serra'),
    ('Norway', 'NO', None, r'havn$|vik$|sund$|øy$|nes$|^Vik|strand$|våg$|hamn$', r'elv$|elva$|bru$|foss$|os$|øra$|^Foss|osen$', r'fjell$|ås$|berg$|haug$|dal$|dalen$|lia$|åsen$'),
    ('Sweden', 'SE', None, r'hamn$|vik$|sund$|strand$|näs$|skär$|ö$|havn$', r'å$|bro$|fors$|ström$|ån$|älv$', r'berg$|berga$|ås$|höjd$|dal$|dalen$|backa$|kulla$'),
    ('Denmark', 'DK', None, r'havn$|vig$|strand$|Strand$|sund$|næs$|Havn$|hoved$', r'å$|bro$|vad$|^Bro', r'bjerg$|høj$|bakke$|høje$|lev$'),
    ('Finland', 'FI', None, r'lahti$|satama$|ranta$|niemi$|saari$|^Hanko|salmi$', r'joki$|koski$|silta$|suu$|virta$', r'mäki$|vaara$|vuori$|harju$|kangas$'),
    ('Poland', 'PL', None, r'nad Morzem|Morskie|^Hel$|^Puck$|^Sopot$|^Ustka|^Łeba|brzeg$|^Jast', r'^Most|nad |^Brod|brod$|^Rzek|Mosty|^Bród', r'góra$|Góra|^Góra|^Góry|^Zakop|^Wysok|górze$|górki$|^Kalwaria'),
    ('Czechia', 'CZ', None, r'^$', r'^Brod|Brod$|nad |^Most|^Řeč|^Říč', r'^Hora|Hora$|Hory$|^Vrch|^Vyso|hory$|pod '),
    ('Slovakia', 'SK', None, r'^$', r'nad |^Brod|^Most|^Riečn|potok$|^Poto', r'^Vyso|Hora$|^Vrch|^Horn|hora$|pod |^Podh'),
    ('Hungary', 'HU', None, r'^Balaton|part$', r'^Tisza|^Duna|^Dráva|^Rába|híd$|patak$|^Sajó|^Körös', r'hegy$|^Hegy|^Felső|^Mátra|^Magas|domb$'),
    ('Romania', 'RO', None, r'^Constanţa|^Mangalia|^Năvodari|^Eforie|^Costineşti|^Sulina', r'^Podu|^Râu|^Vad|^Prund|^Gura|^Izvoar', r'^Dealu|^Muntel|^Piatra|^Vârf|^Măgur|^Poiana|^Câmpul'),
    ('Turkey', 'TR', None, r'iskele|^İskele|sahil|^Kıyı|liman$|^Liman|burun$', r'köprü|ırmak$|çay$|^Çay|dere$|^Dere|^Akçay|su$', r'dağ$|tepe$|^Tepe|^Yayla|yayla$|^Dağ|hisar$|kaya$'),
    ('America', 'US', None, r'Beach$|Harbor$|^Port |^Ocean|Bay$| Cove$|by-the-Sea|Shores$', r'River$|Ford$|Bridge$|Falls$|Creek$|^River|ford$|Springs$|bridge$|Rapids$', r'Hill$|Hills$|Mountain|Ridge$|Heights$|^Mount |Summit|^High|Peak'),
    ('Latin America', ('MX', 'AR', 'CL', 'CO', 'PE', 'EC', 'UY', 'PY', 'BO', 'VE', 'CR', 'GT'), None, r'^Puerto|^Playa|del Mar|^Bahía|^Costa|^Mar ', r'^Río|del Río|^Puente|^Paso|^Arroyo|^Vado|Ríos', r'^Cerro|^Sierra|^Monte|^Loma|^Alto|^La Cumbre|^Peña|^Cuesta'),
    ('Brazil', 'BR', None, r'^Praia|^Porto|^Cabo|do Mar$|^Ilha|^Barra|^Santos$', r'^Rio|do Rio|^Ponte|^Cachoeir|das Águas|^Ribeir', r'^Serra|^Monte|^Morro|^Alto|da Serra|^Pico'),
    ('Australia', 'AU', None, r'Beach$|^Port|Bay$|Heads$|Harbour$|Cove$|Point$|^Cape|Island', r'River$|ford$|Bridge$|Creek$|Ford$|Falls$|brook$', r'Hill$|Hills$|^Mount|Heights$|Ridge$|Mountain|Range$|Gully$'),
    ('Japan', 'JP', None, r'hama$|ura$|^Minato|minato$|shima$|saki$|zaki$|^Hama', r'kawa$|gawa$|hashi$|bashi$|^Kawa|se$', r'yama$|oka$|mine$|^Yama|^Taka|dake$|saka$|zaka$'),
    ('Indonesia', 'ID', None, r'^Pantai|^Labuan|^Tanjung|^Teluk|^Pelabuhan|^Pulau|^Muara', r'^Sungai|^Muara|^Ci[a-z]|^Kali|^Banjar', r'^Gunung|^Bukit|^Ujung|^Lembang|^Wono'),
]
# As people there write it. The list has some of them in English.
OWN = {'Munich': 'München', 'Nuremberg': 'Nürnberg', 'Cologne': 'Köln', 'Hanover': 'Hannover', 'The Hague': 'Den Haag', 'Almere Stad': 'Almere', 'Antwerp': 'Antwerpen', 'Ostend': 'Oostende', 'Vienna': 'Wien', 'Geneva': 'Genève', 'Biel/Bienne': 'Biel',
    'Gasteiz / Vitoria': 'Vitoria', 'Donostia / San Sebastián': 'San Sebastián', 'Lisbon': 'Lisboa', 'Rome': 'Roma', 'Milan': 'Milano', 'Naples': 'Napoli', 'Turin': 'Torino', 'Genoa': 'Genova', 'Florence': 'Firenze', 'Venice': 'Venezia', 'Padua': 'Padova', 'Syracuse': 'Siracusa',
    'Gothenburg': 'Göteborg', 'Copenhagen': 'København', 'Elsinore': 'Helsingør', 'Hyvinge': 'Hyvinkää', 'Warsaw': 'Warszawa', 'Bielsko-Biala': 'Bielsko-Biała', 'Prague': 'Praha', 'Pilsen': 'Plzeň', 'Bucharest': 'Bucureşti', 'Istanbul': 'İstanbul', 'New York City': 'New York', 'Umraniye': 'Ümraniye',
    'Mexico City': 'Ciudad de México', 'Jambi City': 'Jambi', 'Halle (Saale)': 'Halle', 'Droichead Nua': 'Newbridge', 'An Muileann gCearr': 'Mullingar', 'Cluain Meala': 'Clonmel', 'Logan City': 'Logan', 'Klagenfurt am Wörthersee': 'Klagenfurt', 'Brussels': 'Brussel', 'Ghent': 'Gent', 'Bruges': 'Brugge', 'Århus': 'Aarhus', 'Meikle Earnock': '', 'Eisenzicken': '', 'Hötting': '', 'Klinteby Frihed': '', 'Petržalka': '', 'East Helsinki': '', 'Pest': '', 'Buda': '', 'Brooklyn': '', 'Queens': '', 'Manhattan': '', 'Marne La Vallée': '', 'Staré Mesto': '', 'Karlova Ves': ''}
# No part of a city, no estate, nothing that is an office word, nothing that makes people blush, and no place that stands for a crime against people.
NOT = re.compile(r"Kreis|Quarter|Industr|Estate|Neighbo|Centrum|Centre$|Center$|Siedlung|Cartier|Sector|District|County|Township|Municip|Colonia |Fracc|Ejido|Ampliaci|Unidad |Conjunto|Barrio|Urbaniz|Circoscr|Circoisc|Arrondiss|Village$|CDP|^City of|^South Dublin|Borough|Airport|Army|Base$|Prison|Correct|University|Universit|kerület|střed|^Praha |^Metro|^Región|Dua$|Satu$|Tiga$|Krajan|Lor$|Kidul$|^RT|Dusun|Kulon$|Wetan$|Tengah$|Plant|Camp$|Mine$|Resort|"
    r"cunt|cock|dick|shit|fuck|fugg|twat|arse|slut|tits|penis|rape|negr|nazi|hitler|wank|bastard|cum$|^Anal|"
    r"Dachau|Auschw|Oświęcim|Brzezinka|Mauthausen|Gusen|Buchenwald|Belsen|Sobib|Treblin|Bełżec|Terezín|Flossenb|Majdanek|Jasenovac|Uvalde|Columbine|Sandy Hook|Dunblane|Utøya|Matanza", re.I)
FITS = re.compile(r"^[^\W\d_][^\d/()\.,|~=^*\"]{2,19}$")

def far(a, b):
    k = math.cos(math.radians(a[0]))
    return math.hypot(a[0] - b[0], (a[1] - b[1]) * k) * 111.2

def main():
    places = list(json.load(open(sys.argv[1], encoding='utf8')).values())
    lines, sizes = [], []
    for style, country, part, coast, river, hill in STYLES:
        land = (country,) if isinstance(country, str) else country
        mine = [p for p in places if p['countrycode'] in land and (part is None or (p['admin1code'] in part if isinstance(part, set) else p['admin1code'] != part[4:]))]
        mine.sort(key=lambda p: (-p['population'], p['geonameid']))
        large = [p for p in mine if p['population'] >= 60000]
        good, known = [], set()
        for p in mine:
            name = OWN.get(p['name'], p['name']).replace('’', "'").replace('ʼ', "'").strip()
            if style == 'Romania': name = name.translate(str.maketrans('şţŞŢ', 'șțȘȚ'))
            if p['population'] < 500 or not FITS.match(name) or NOT.search(name) or name.lower() in known or name.upper() == name: continue
            at = (p['latitude'], p['longitude'])
            # A quarter of a city nearby, which the list counts as a place too.
            if any(o['population'] > 4 * p['population'] and o is not p and abs(o['latitude'] - at[0]) < .5 and far((o['latitude'], o['longitude']), at) < 2.5 + math.sqrt(o['population']) / 90 for o in large): continue
            known.add(name.lower())
            good.append((name, p))
        # The best known ones, and the others by chance: the same ones each time.
        first = good[:200]
        rest = sorted(good[200:], key=lambda g: hashlib.md5(str(g[1]['geonameid']).encode()).digest())[:EACH - 200]
        out, count = [], {'*': 0, '~': 0, '=': 0, '^': 0, '': 0}
        for i, (name, p) in enumerate(first + rest):
            sign = '~' if re.search(coast, name) else '=' if re.search(river, name) else '^' if re.search(hill, name) else ''
            if i < 40 and p['population'] >= 20000: sign = '*'
            count[sign] += 1
            out.append(sign + name)
        sizes.append((style, len(out), count))
        text, pieces = '', []
        for name in out:
            if len(text) > 170: pieces.append(text); text = ''
            text += name + '|'
        pieces.append(text)
        lines.append('\t/* %s */\n' % style + '\n'.join('\t"%s"' % p.replace('\\', '').replace('"', '') for p in pieces) + ',\n')
    with open('Sim/src/place_names.inl', 'w', encoding='utf8', newline='\n') as f:
        f.write('/* Made by Scripts/place_names.py from GeoNames (geonames.org), CC BY 4.0. Do not change it by hand.\n'
            '   A style of NameStyle each, from England on. * a large city, ~ only at the coast, = only at a river, ^ only in the hills. */\n' + ''.join(lines))
    for s in sizes: print(*s)

main()
