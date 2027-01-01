#!/usr/bin/env python3
"""Cuts real recordings into the sounds of the game, and writes who made them.

    python3 recordings.py SOURCES OUT            OUT/pack/<name>.wav and OUT/CREDITS.md
    python3 recordings.py SOURCES OUT --only=steam3,near_     only names that begin so, which need fewer sources
    python3 recordings.py SOURCES OUT --listen   also OUT/listen/<scene>.wav: how the game plays them

SOURCES holds <number>.mp3, the preview of that sound on Freesound, and for roadhorn5 the file CITY_BUS of Wikimedia Commons. Only CC0 and CC BY: files that may be passed on. Needs numpy and ffmpeg."""
import subprocess, sys
from pathlib import Path
import numpy as np
from make_sounds import LOOPS as KNOWN_LOOPS, ONCE as KNOWN_ONCE, dull_of, finished, save
from tools import *

CC0, BY3, BY4 = 'CC0 1.0', 'CC BY 3.0', 'CC BY 4.0'
LICENSES = {CC0: 'https://creativecommons.org/publicdomain/zero/1.0/', BY3: 'https://creativecommons.org/licenses/by/3.0/', BY4: 'https://creativecommons.org/licenses/by/4.0/'}
CITY_BUS = 'WWS_CityBusMANSG220horn.ogg'  # The only one from Wikimedia Commons.
# Number: title, author, license as its own page showed it on 2026-12-29.
SOURCES = {
    54909: ('Bus Motor/Engine Sound Loop', 'qubodup', CC0),
    637514: ('engine big truck diesel combine steady or idle.flac', 'kyles', CC0),
    327925: ('Old car, start attempts with a crank, start, idling, motor shut down, Buick, a 1929 model', 'YleArkisto', BY4),
    99637: ('trolley car ride.wav', 'Tomlija', BY3),
    709740: ('tram12', 'wowaka', CC0),
    343424: ('Car passing by.wav', 'dankri2', CC0),
    176215: ('TRANSPORTATION CAR PASS BY 01.wav', 'sengjinn', CC0),
    244407: ('Car passing by.wav', '961_Studios', CC0),
    # Trains
    578759: ('Steam train passing by.wav', 'Stek59', CC0),
    234678: ('Diesel loco idling and departing', 'odilonmarcenaro', CC0),
    773336: ('Diesel Locomotive V16 GE Engine Idling (Loop)', 'WeenyBeany', BY4),
    700034: ('Electric Train Motor Idle - Loop (Queensland Rail InterCity Express).wav', 'JotrainG', CC0),
    647663: ('Electric Train Motor Idle - Loop (New Generation Rollingstock).wav', 'JotrainG', CC0),
    87317: ('Skytrain Acceleration FS.wav', 'Sailor55', BY4),
    181868: ('train screech.wav', 'cognito perceptu', CC0),
    457125: ('Railway Crossing Warning Bell / Signal', 'mycompasstv', CC0),
    575649: ('small steam locomotive hiss and honk sound effect', 'Garuda1982', CC0),
    803177: ('Steamtrain start and roll past from station', 'geoffvt', CC0),
    # Buses and trucks
    269018: ('Small Squeeze Bulb Horn.aif', 'ideaph', BY3),
    480002: ('R18-31-Old Car Ahooga Horn.wav', 'craigsmith', CC0),
    479994: ('R12-42-Old Car Horn.wav', 'craigsmith', CC0),
    435497: ('Car Horn Honk', 'etcd_09', BY3),
    CITY_BUS: ('City Bus MAN SG 220, horn', 'Work With Sounds / Technical Museum of Slovenia', BY4),
    486659: ('Diesel Horn 01.wav', 'thepodcastdoctor', CC0),
    # Trains, their horns
    591867: ('Train Horn 62 (Clean).mp3', 'FunWithSound', CC0),
    591847: ('Train Horn 41.mp3', 'FunWithSound', CC0),
    591841: ('Train Horn 28 (Whistle-Like).mp3', 'FunWithSound', CC0),
    # Ships and aircraft
    587171: ('Running ship steam engine', 'derplayer', CC0),
    264864: ('Marine diesel engine', 'AugustSandberg', CC0),
    35499: ('Diesel motor on Fishing Boat.MP3', 'Bansemer', CC0),
    155331: ('hovercarft.wav', 'Bradduhig', BY3),
    570906: ('foghorn.wav', 'bruno.auzet', CC0),
    636075: ('Ship Horn - Fog Horn - Cruise Ship Grand Princess', 'coalcon', CC0),
    440163: ('Prop Plane', 'Mozfoo', CC0),
    330816: ('Hercules C130.WAV', 'Sandermotions', CC0),
    219466: ('Jet Takeoff 1.WAV', 'bigpickle51', CC0),
    433581: ('Boeing 777 takeoff.wav', 'Sonicwave32', CC0),
    187678: ('Helicopter Loop.flac', 'qubodup', CC0),
    # Work
    144161: ('Gravel Pit.wav', 'cinevid', CC0),
    156362: ('excavator.wav', 'radiopassiveboy', CC0),
    538821: ('sawmill noises.mp3', 'C-V', CC0),
    385943: ('Ambience, Machine Factory, A.wav', 'InspectorJ (www.jshaw.co.uk)', BY4),
    390562: ('Furnace.wav', 'joe_anderson22', CC0),
    453444: ('hum electric transformer in large room1.flac', 'kyles', CC0),
    203990: ('An oil pump is squeaking in an industrial oil field in California', 'felix.blume', CC0),
    278987: ('Large Warehouse/Factory Ambience.wav', 'fimrod', CC0),
    475217: ('Ambience - Metal workshop with grinders and machinery.wav', 'jodybruchon', CC0),
    233271: ('Ambience - General Farm - 96kHz.wav', 'JarredGibb', CC0),
    441801: ('180081 Sheep Farm 01.WAV', 'FST180081', BY4),
    237364: ('seaport ambience 140428_0179.wav', 'klankbeeld', BY4),
    503672: ('Shovel in dirt', 'RavenWolfProds', CC0),
    264500: ('amb_market-lively-belgrade.aif', 'alfrd_jpn', CC0),
    # Weather and what happens
    325182: ('River, stream, creek, sound of waves, moving water', 'kentspublicdomain', CC0),
    376795: ('Gentle Waves - Quiet Beach', 'amholma', CC0),
    175020: ('AMBIENCE NIGHT FIELD CRICKET 01.wav', 'sengjinn', CC0),
    871475: ('Peruvian Amazon Jungle Sounds', 'edfrederick', CC0),
    716433: ('Strong Wind & Creaking Trees', 'eqavox', BY4),
    483318: ('R27-25-Large Fire Burning.wav', 'craigsmith', CC0),
    397952: ('Thunder Clap And Rumble #1', 'Kinoton', CC0),
    397434: ('Crowd Cheer', 'FoolBoyMedia', CC0),
    452572: ('cash register old antique open close drawer with bell ring various combinations.wav', 'kyles', CC0),
    209578: ('Cash Register Purchase', 'Zott820', CC0),
    94713: ('Printing press room.wav', 'mr101986', CC0),
    587443: ('Scrap metal dropping / crashing', 'SamsterBirdies', CC0),
    67617: ('Metal Crash Collision', 'qubodup', CC0),
    438528: ('G33-22-Falling Debris and Explosion.wav', 'craigsmith', CC0),
    829103: ('Smashed/demolished brick wall crumbling/caving in', 'Squirrel_404', CC0),
    207758: ('solid steel hammering LOOP 130903_00.wav', 'klankbeeld', BY4),
    588259: ('hammering on metal.wav', 'Fenodyrie', CC0),
    442773: ('Big Water Splash', 'qubodup', CC0),
    515313: ('timber tree falling 1', 'matt_beer', CC0),
    # Animals and water close to the camera, looked up on 2026-12-30
    744592: ('Herring Gull passing over roof', 'genghisattenborough', CC0),
    538015: ('Herring Gull 2.wav', 'Canardo55', CC0),
    188376: ('Duck_quack_1_Sweden.wav', 'calodas', CC0),
    188375: ('Duck_quack_2_Sweden.wav', 'calodas', CC0),
    470035: ('Geese honking', 'iamkaylagreen', CC0),
    573584: ('Croaking Frogs', 'Breviceps', CC0),
    513565: ('Cow moo #8', 'spurioustransients', CC0),
    210511: ('sheep bleat outdoors', 'Yuval', CC0),
    362283: ('Sheep bleating', 'zachrau', CC0),
    830091: ('Clucking Chickens', 'flumpytripod', CC0),
    456803: ('Chicken clucking', 'Breviceps', CC0),
    582624: ('Rooster crow', 'arelitron', CC0),
    568819: ('200906 Water waves lapping, lake, gentle, close, PEC 9am.flac', 'TRP', CC0),
    68471: ('Excavator work.wav', 'Ohrwurm', CC0),
    809899: ('Roadworks', 'Ultra-Edward', CC0),
    # More kinds of vehicles, looked up on 2026-12-31
    125211: ('steam-train-leaving-moor-st-station.wav', 'keithpeter', CC0),
    94216: ('Steam Train 1.wav', 'Benboncan', BY4),
    418436: ('chugging diesel (bus) and rev.MP3', 'CraftyIndividual', CC0),
    192368: ('Train: Siemens ER20 Diesel Locomotive BR 223', 'toam', BY3),
    44411: ('EV-TRAIN-MOVING-SOUNDS.MP3', 'csengeri', BY4),
    273141: ('Prague Tram', 'zachrau', CC0),
    152908: ('old red London bus (Routemaster) engine idling', 'mlteenie', BY4),
    453415: ('bus coach ext diesel truck engine idle throaty.flac', 'kyles', CC0),
    487159: ('R16-56-Loud Sputtering Engine with Squeaks.wav', 'craigsmith', CC0),
    130015: ('Truck engine running under.wav', 'abuurman', BY4),
    345336: ('RFX_Truck Engine.wav', 'willybilly1984', BY4),
    201180: ('Whitchurch Silk Mill waterwheel 1.wav', 'phonoflora', BY4),
    360684: ('VIC 32 engine room', 'BBELR', BY3),
    74915: ('ferry engine room2.wav', 'mrmayo', CC0),
    437734: ('G02-10-Rotary Biplane Engine Revs and Idles.wav', 'craigsmith', CC0),
    437834: ('G06-15a_C-47 2 Engine Prop Rev and Stop.wav', 'craigsmith', CC0),
    348991: ('Powerful helicopter sound Bell 407 OK-ALB', 'bzamecnik', CC0),
    843069: ('A light breeze, the rustle of reeds. The rustle of dry grass', 'ReflektWave', CC0),
    # Carts
    369533: ('Hevonen ohi, kaviot / Horse passing by at a trot on asphalt, hooves clattering', 'YleArkisto', BY4),
    437103: ('G38-10-Horse Walks on Pavement.wav', 'craigsmith', CC0),
}
# Name: number, first second, seconds. An engine becomes a loop.
ENGINES = {'motor': (54909, 0.8, 9.0), 'motor2': (637514, 7.5, 9.0), 'motor3': (327925, 119.5, 8.0), 'tram': (99637, 72.5, 14.0), 'tram2': (709740, 0.4, 5.2),
           'tram3': (273141, 72.0, 13.0), 'motor4': (152908, 11.0, 12.0), 'motor5': (453415, 12.0, 11.0), 'motor6': (487159, 61.0, 14.0), 'motor7': (130015, 8.0, 12.0), 'motor8': (345336, 4.0, 8.0)}
# Name: what is mixed, each as number, first second, seconds and how loud. Then the lowest tone that stays, and whether the loudness is made even.
LOOPS = {
    'steam2': ([(578759, 16.0, 11.0, 1)], 45, True),
    'diesel': ([(234678, 139.0, 12.0, 1)], 35, True), 'diesel2': ([(773336, 0.1, 8.4, 1)], 35, True),
    'electric2': ([(87317, 44.0, 12.0, 1)], 60, True),
    'squeal': ([(181868, 0.0, 13.0, 1)], 420, False), 'crossing': ([(457125, 6.0, 12.0, 1)], 200, False),
    'steamship': ([(587171, 0.1, 9.2, 1)], 30, False), 'motorship': ([(264864, 42.0, 14.0, 1)], 30, True), 'motorship2': ([(35499, 14.5, 12.0, 1)], 40, True),
    'hovercraft': ([(155331, 32.0, 12.0, 1)], 90, True),
    'propeller': ([(440163, 59.0, 12.0, 1)], 45, True), 'propeller2': ([(330816, 3.0, 8.5, 1)], 40, True),
    'jet': ([(219466, 8.2, 6.5, 1)], 45, True), 'jet2': ([(433581, 19.0, 10.0, 1)], 45, True),
    'helicopter': ([(187678, 0.0, 5.8, 1)], 35, False),
    'steam3': ([(125211, 58.4, 6.2, 1)], 60, True), 'diesel3': ([(418436, 72.0, 12.0, 1)], 35, True), 'diesel4': ([(192368, 40.0, 13.0, 1)], 35, True),
    'electric3': ([(44411, 354.0, 14.0, 1)], 90, True),
    'steamship2': ([(587171, 0.1, 9.2, 0.6), (201180, 3.0, 9.6, 0.8)], 40, False), 'steamship3': ([(360684, 3.0, 15.0, 1)], 35, False), 'motorship3': ([(74915, 20.0, 14.0, 1)], 30, True),
    'propeller3': ([(437734, 26.5, 10.0, 1)], 45, True), 'propeller4': ([(437834, 18.0, 14.0, 1)], 45, True), 'helicopter2': ([(348991, 23.0, 12.0, 1)], 120, True),
    'mine': ([(144161, 2.0, 21.0, 0.6), (278987, 0.5, 21.0, 0.8)], 90, True), 'quarry': ([(156362, 86.0, 22.0, 1)], 60, True),
    'saw': ([(538821, 24.0, 28.0, 1)], 60, False), 'mill': ([(385943, 22.0, 28.0, 1)], 45, True),
    'furnace': ([(390562, 1.0, 22.0, 1)], 40, True), 'power': ([(453444, 1.5, 24.0, 1)], 60, True),
    'pumps': ([(203990, 29.0, 24.0, 0.35), (278987, 0.5, 21.0, 0.9)], 90, False), 'workshop': ([(475217, 48.0, 30.0, 1)], 80, False),
    'animals': ([(233271, 60.0, 45.0, 1), (441801, 100.0, 45.0, 0.5)], 120, True), 'harbour': ([(237364, 95.0, 48.0, 1)], 150, False), 'market': ([(264500, 60.0, 40.0, 1)], 90, True),
    'river': ([(325182, 1.0, 29.0, 1)], 120, True), 'waves': ([(376795, 30.0, 60.0, 1)], 80, False), 'crickets': ([(175020, 5.0, 50.0, 1)], 900, True), 'jungle': ([(871475, 3.0, 54.0, 1)], 150, True),
    'storm': ([(716433, 14.0, 40.0, 1)], 60, False), 'fire': ([(483318, 12.0, 24.0, 1)], 50, False),
    'near_lap': ([(568819, 13.5, 32.0, 1)], 140, False), 'near_reeds': ([(843069, 0.5, 18.0, 1)], 260, True),
    'near_digger': ([(68471, 15.0, 34.0, 1)], 70, False),
    'hooves': ([(369533, 31.0, 7.6, 1)], 110, True), 'hooves2': ([(437103, 24.0, 12.0, 1)], 130, True),  # A trot and a walk.
}
# Of buses and trucks, as Joris heard and chose them: number, first second, seconds, what cleans it, and seconds to fade.
HORNS = {
    'roadhorn': (269018, 1.68, 1.04, '', 0.1), 'roadhorn2': (480002, 0.40, 2.22, 'afftdn=nr=12:nf=-50,', 0.25),
    'roadhorn3': (479994, 4.06, 1.14, 'afftdn=nr=10:nf=-50,', 0.25), 'roadhorn4': (435497, 0, 1.0, 'afftdn=nr=8:nf=-50,', 0.15),
    'roadhorn5': (CITY_BUS, 4.70, 0.88, 'lowpass=f=5500,equalizer=f=3350:t=h:w=1800:g=-16,equalizer=f=6500:t=h:w=5000:g=-14,equalizer=f=416:t=h:w=200:g=4,', 0.06),  # Less shrill.
    'roadhorn6': (486659, 12.78, 1.27, 'afftdn=nr=14:nf=-38,lowpass=f=4500,', 0.12),
}
SHORT = {'electric': 700034, 'monorail': 647663}  # Even hums of two seconds. They become longer out of many pieces.
# Name: number, first second, seconds, how loud, and when it begins.
ONCE = {
    'whistle': [(94216, 14.85, 2.4, 1, 0)],
    'whistle2': [(575649, 11.45, 1.3, 1, 0), (575649, 16.6, 1.3, 1, 1.35)], 'whistle3': [(803177, 2.7, 1.55, 1, 0), (803177, 3.35, 0.9, 1, 1.7)],
    'horn': [(591867, 0, 2.6, 1, 0)], 'horn2': [(591847, 0, 2.1, 1, 0)], 'horn3': [(591841, 0, 1.75, 1, 0)],
    'shiphorn': [(570906, 15.1, 5.4, 1, 0)], 'shiphorn2': [(636075, 0, 5.4, 1, 0)],
    'thunder': [(397952, 0.35, 15, 1, 0)], 'applause': [(397434, 0, 7.5, 1, 0)], 'press': [(94713, 5, 2.6, 1, 0)],
    'till': [(452572, 5.7, 2.6, 1, 0)], 'sell': [(209578, 0.08, 2.0, 1, 0)], 'buy': [(209578, 0.36, 1.2, 1, 0)],
    'crash': [(67617, 0, 0.6, 1, 0), (587443, 0, 2.0, 0.8, 0.12), (587443, 4.35, 3.0, 0.5, 0.9)], 'rumble': [(438528, 17.0, 8.5, 1, 0)], 'demolish': [(829103, 0.15, 3.3, 1, 0)],
    'laytrack': [(207758, 0.05, 1.25, 1, 0), (207758, 1.33, 1.1, 0.8, 0.5)], 'hammer': [(588259, 1.05, 1.2, 1, 0)],
    'dig': [(503672, 1.4, 1.4, 1, 0)], 'plant': [(503672, 3.95, 1.25, 1, 0)], 'layroad': [(144161, 12, 1.7, 0.45, 0), (503672, 2.75, 1.25, 1, 0.1)],
    'splash': [(442773, 0, 2.1, 1, 0)], 'fell': [(515313, 1.2, 4.2, 1, 0)],
    # What the game calls near_... plays only close to the camera: rvart/nature.h.
    'near_gull': [(744592, 2.6, 1.3, 1, 0)], 'near_gull2': [(744592, 4.6, 3.15, 1, 0)], 'near_gull3': [(538015, 2.55, 1.25, 1, 0)],
    'near_duck': [(188376, 1.05, 2.9, 1, 0)], 'near_duck2': [(188376, 14.3, 3.0, 1, 0)], 'near_duck3': [(188375, 5.0, 2.9, 1, 0)],
    'near_goose': [(470035, 0.27, 1.73, 1, 0)], 'near_goose2': [(470035, 31.4, 1.5, 1, 0)],
    'near_frog': [(573584, 6.6, 1.2, 1, 0)], 'near_frog2': [(573584, 9.0, 1.2, 1, 0)], 'near_frog3': [(573584, 11.5, 1.6, 1, 0)],
    'near_cow': [(513565, 3.0, 2.0, 1, 0)], 'near_cow2': [(513565, 6.9, 2.5, 1, 0)],
    'near_sheep': [(210511, 1.2, 1.2, 1, 0)], 'near_sheep2': [(210511, 5.9, 1.2, 1, 0)], 'near_sheep3': [(362283, 11.6, 1.45, 1, 0)],
    'near_hen': [(830091, 9.9, 3.4, 1, 0)], 'near_hen2': [(456803, 5.6, 2.1, 1, 0)], 'near_rooster': [(582624, 0.42, 1.85, 1, 0)],
    'near_drill': [(809899, 11.4, 3.4, 1, 0)], 'near_drill2': [(809899, 37.45, 4.6, 1, 0)],  # A pneumatic drill in the road.
}
PASSES = [(343424, 9.0, 13.0), (176215, 1.0, 11.5), (244407, 0.1, 7.0)]  # The seconds in which a car comes and goes.


def load(folder, number):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(Path(folder) / f'{number}.mp3'), '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)


def honk(folder, number, start, long, clean, fade):
    """One press of a horn. All are equally loud, which their peaks are not."""
    how = f'aformat=channel_layouts=mono:sample_rates={RATE},volume=0.5,atrim={start}:{start + long},asetpts=PTS-STARTPTS,{clean}highpass=f=110,lowpass=f=9000,afade=t=in:d=0.01,areverse,afade=t=in:d={fade},areverse'
    x = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', str(Path(folder) / (number if number == CITY_BUS else f'{number}.mp3')), '-af', how, '-f', 'f32le', '-'], capture_output=True, check=True).stdout, '<f4').astype(float)
    power = np.array([np.mean(x[i:i + 960] ** 2) for i in range(0, len(x) - 960, 960)])
    x = x * 0.2 / np.sqrt(np.mean(power[power > power.max() / 30]))
    return np.where(np.abs(x) > 0.7, np.sign(x) * (0.7 + 0.19 * np.tanh((np.abs(x) - 0.7) / 0.19)), x)


def calm(x, seconds=0.8):
    """Takes slow changes of loudness away, so that nobody hears a loop come round."""
    n = int(seconds * RATE)
    power = np.convolve(np.pad(x * x, n, mode='reflect'), np.hanning(2 * n + 1) / n, 'same')[n:-n]
    return x * np.clip(np.sqrt(np.mean(x * x) / np.maximum(power, 1e-9)), 0.4, 2.5)


def looped(x, fade=0.6):
    """The end runs into the beginning, where both are most alike."""
    n, reach = int(fade * RATE), int(0.25 * RATE)
    head = x[:n]
    best = max(range(0, reach, 6), key=lambda k: float(head[::6] @ x[len(x) - n - k:len(x) - k][::6]))
    x = x[:len(x) - best]
    t = np.linspace(0, np.pi / 2, n)
    alike = np.clip(np.corrcoef(head, x[-n:])[0, 1], 0, 1)
    a, b = np.sin(t), np.cos(t)
    even = np.sqrt(a * a + b * b + 2 * alike * a * b)
    out = x[:-n].copy()
    out[:n] = (head * a + x[-n:] * b) / even
    return out


def engine(folder, number, at, long):
    x = load(folder, number)[int(at * RATE):int((at + long) * RATE)]
    return looped(calm(shaped(x, (20, -40), (45, -6), (70, 0), (9000, 0), (15000, -12))))


def traffic(folder):
    """Cars that pass one after the other, some of them further away."""
    rng, out = dice('recorded traffic'), np.zeros(int(36 * RATE))
    for i in range(11):
        number, at, long = PASSES[i % 3]
        x = load(folder, number)[int(at * RATE):int((at + long) * RATE)]
        t = np.linspace(0, 1, len(x))
        x = x / np.sqrt(np.mean(x * x)) * np.minimum(1, np.minimum(t, 1 - t) * 5) ** 1.5
        rate, far = rng.uniform(0.9, 1.08), rng.uniform(0, 1)
        x = np.interp(np.arange(0, len(x) - 1, rate), np.arange(len(x)), x)
        put(out, i * 36 / 11 + rng.uniform(-0.8, 0.8), x * (1 - far) + dull_of(x) * far, 1 - 0.65 * far)
    return out


def tyres(folder):
    """The loudest moment of a passing car, made longer from many short pieces: rubber on asphalt."""
    rng, x = dice('tyres'), load(folder, 343424)
    middle = int(np.argmax(np.convolve(x * x, np.ones(4800), 'same')))
    x = calm(x[middle - int(0.9 * RATE):middle + int(0.9 * RATE)], 0.2)
    out, n = np.zeros(int(8 * RATE)), int(0.5 * RATE)
    for i in range(64): at = rng.integers(0, len(x) - n); put(out, i / 8, x[at:at + n] * np.hanning(n))
    return out


def texture(x, seconds=8, piece=0.7):
    """A longer sound without a seam out of many pieces of a short one."""
    rng, out, n = dice('pieces'), np.zeros(int(seconds * RATE)), int(piece * RATE)
    for i in range(int(seconds * 6)): at = rng.integers(0, len(x) - n); put(out, i / 6, x[at:at + n] * np.hanning(n))
    return out


def goes_on(folder, parts, low, even):
    layers = []
    for number, at, long, loud in parts:
        x = load(folder, number)[int(at * RATE):int((at + long) * RATE)]
        x = shaped(x, (low * 0.4, -40), (low * 0.75, -8), (low, 0), (11000, 0), (17000, -15))
        x = looped(calm(x) if even else x)
        layers.append(x / np.sqrt(np.mean(x * x)) * loud)
    n = min(len(x) for x in layers)  # All as long as the shortest, or there would be a seam.
    return sum(np.interp(np.arange(n) * len(x) / n, np.arange(len(x) + 1), np.append(x, x[0])) for x in layers)


def once(folder, name, parts):
    out = np.zeros(int(max(at + long for _, _, long, _, at in parts) * RATE) + 1)
    for number, start, long, loud, at in parts:
        x = load(folder, number)[int(start * RATE):int((start + long) * RATE)]
        i = np.arange(len(x)) / RATE
        x = x * np.minimum(1, i / 0.004) * np.minimum(1, (len(x) / RATE - i) / min(0.5, long * 0.3)) ** 2 / np.max(np.abs(x)) * loud
        k = int(at * RATE); out[k:k + len(x)] += x[:len(out) - k]
    low = 420 if name.startswith('near_frog') else 330 if name.startswith(('near_gull', 'near_duck', 'near_sheep', 'near_hen', 'near_rooster', 'near_goose')) else 110 if name in ('till', 'sell', 'buy', 'demolish', 'near_cow', 'near_cow2', 'near_drill', 'near_drill2') else 40  # Bumps against the microphone.
    return shaped(out, (low / 2, -40), (low, 0), (12000, 0), (18000, -12))


def credits(path, used):
    lines = ['# Recordings by others', '', 'Changed for the game: cut, made even in loudness, turned into loops, and mixed. Those under CC BY must be named in the credits of the game.', '', '| Used for | Title | Author | License | Link |', '|---|---|---|---|---|']
    for number, names in used.items():
        title, author, license_ = SOURCES[number]
        lines.append(f'| {", ".join(names)} | {title} | {author} | [{license_}]({LICENSES[license_]}) | {"https://commons.wikimedia.org/wiki/File:" + number if number == CITY_BUS else f"https://freesound.org/s/{number}/"} |')
    path.write_text('\n'.join(lines) + '\n')


def base(name):
    """The calculated sound that says how loud this one is, and whether it goes on."""
    if name == 'tyres': return 'motor'
    if name.startswith('hooves'): return 'travellers'  # Hard knocks with silence between them: as loud on average as an engine would be far too loud.
    if name in ('near_lap', 'near_reeds', 'near_digger'): return 'river'
    return name if name in KNOWN_LOOPS or name in KNOWN_ONCE else name.rstrip('0123456789')


if __name__ == '__main__':
    folder, out = sys.argv[1], Path(sys.argv[2])
    only = next((tuple(a[7:].split(',')) for a in sys.argv if a.startswith('--only=')), ('',))
    make = {name: lambda what=what: engine(folder, *what) for name, what in ENGINES.items()}
    make |= {'traffic': lambda: traffic(folder), 'tyres': lambda: tyres(folder)}
    make |= {name: lambda what=what: goes_on(folder, *what) for name, what in LOOPS.items()}
    make |= {name: lambda number=number: texture(shaped(load(folder, number), (30, -30), (60, 0))) for name, number in SHORT.items()}
    make |= {name: lambda name=name, what=what: once(folder, name, what) for name, what in ONCE.items()}
    pack = {name: finished(base(name), cut()) for name, cut in make.items() if name.startswith(only)}
    pack |= {name: honk(folder, *what) for name, what in HORNS.items() if name.startswith(only)}
    for name, x in pack.items(): save(out / 'pack' / f'{name}.wav', x)
    used = {number: [] for number in SOURCES}
    for name, what in ENGINES.items(): used[what[0]].append(name)
    for number, _, _ in PASSES: used[number].append('traffic')
    used[343424].append('tyres')
    for name, number in SHORT.items(): used[number].append(name)
    for name, what in HORNS.items(): used[what[0]].append(name)
    for name, parts in [(name, what[0]) for name, what in LOOPS.items()] + list(ONCE.items()):
        for part in parts:
            if name not in used[part[0]]: used[part[0]].append(name)
    credits(out / 'CREDITS.md', {number: names for number, names in used.items() if names})
    if '--listen' in sys.argv:
        def fade(x, long=0.6): i = np.arange(len(x)) / RATE; return x * np.minimum(1, np.minimum(i / long, (len(x) / RATE - i) / long))[:, None]
        def wide(x, seconds, at=0): x = np.roll(np.resize(x, max(len(x), int(seconds * RATE))), -int(at * RATE))[:int(seconds * RATE)]; return np.stack([x, np.roll(x, 7919)], 1) * 0.7
        def spot(name, seconds, at, loud, where=0.0):
            y = np.zeros(int(seconds * RATE)); put(y, at, pack[name], loud); a = (where + 1) * np.pi / 4
            return np.stack([y * np.cos(a), y * np.sin(a)], 1)
        def passes(name, seconds, speed, far, rate=1.0, call=None, more=None):
            """It comes by, with the pitch that falls as it passes."""
            t = np.arange(int(seconds * RATE)) / RATE; along = (t - seconds / 2) * speed; away = np.sqrt(far ** 2 + along ** 2); near = np.clip(far / away, 0, 1) ** 0.9
            def go(x, k): at = np.cumsum((1 - speed * along / away / 340) * k); i = at.astype(int); return x[i % len(x)] * (1 - at % 1) + x[(i + 1) % len(x)] * (at % 1)
            x = go(pack[name], rate) + (go(pack[more], 1.0) * 0.6 if more else 0); x = (x * near + dull_of(x) * (1 - near)) * near
            side = (np.clip(along / far / 2, -1, 1) + 1) * np.pi / 4
            return np.stack([x * np.cos(side), x * np.sin(side)], 1) + (spot(call, seconds, 0.8, 0.25, -0.6) if call else 0)
        def line(*parts): return np.concatenate([fade(x) * 0.11 / np.sqrt(np.mean(x ** 2)) for x in parts])
        def said(*names):
            out = np.zeros(int((sum(len(pack[n]) for n in names) / RATE + 0.5 * len(names) + 0.3) * RATE)); at = 0.2
            for n in names: put(out, at, pack[n], 0.9); at += len(pack[n]) / RATE + 0.5
            return np.stack([out, out], 1) * 0.75
        scenes = {
            'trains': line(passes('steam2', 10, 12, 25, 1, 'whistle2'), passes('diesel', 10, 16, 25, 1.15, 'horn'), passes('diesel2', 9, 22, 25, 1.15), passes('electric', 9, 18, 25, 1.05, 'horn2'), passes('electric2', 8, 28, 25, 1.15), wide(pack['squeal'], 5) * 0.6, wide(pack['crossing'], 6) * 0.6),
            'ships-and-aircraft': line(wide(pack['harbour'], 14) + passes('steamship', 14, 5, 40, 1, 'shiphorn'), wide(pack['waves'], 10) + passes('motorship2', 10, 6, 25), passes('motorship', 9, 6, 40, 1, 'shiphorn2'), passes('hovercraft', 8, 20, 50, 1), passes('propeller', 9, 45, 120), passes('propeller2', 9, 55, 130), passes('jet', 9, 65, 160), passes('jet2', 9, 70, 160), passes('helicopter', 9, 30, 70)),
            'industries': line(*(wide(pack[n], 7) for n in ('mine', 'quarry', 'saw', 'mill', 'furnace', 'power', 'pumps', 'workshop'))),
            'nature': line(wide(pack['animals'], 14), wide(pack['market'], 8), wide(pack['river'], 7), wide(pack['waves'], 12), wide(pack['crickets'], 8), wide(pack['jungle'], 10), wide(pack['storm'], 16) + spot('thunder', 16, 2, 0.8, 0.2), wide(pack['fire'], 7)),
            'building-and-news': said('laytrack', 'layroad', 'hammer', 'dig', 'plant', 'fell', 'splash', 'demolish', 'buy', 'sell', 'till', 'press', 'applause', 'crash', 'rumble')}
        for scene, x in scenes.items(): save(out / 'listen' / f'{scene}.wav', x * 0.8 / np.max(np.abs(x)))
        def stop_and_go(name, top, far=9, rolling=0.55):
            """It comes, stops, and drives away. The pitch of the engine never goes above 1.45."""
            t = np.arange(20 * RATE) / RATE
            v = np.interp(t, [0, 4, 7, 11, 16, 20], [1, 0.85, 0, 0, 0.8, 1]) * top
            gears = np.interp(t, [0, 4, 7, 11, 11.5, 13.3, 13.7, 15.8, 16.2, 20], [1.25, 1.15, 1, 1, 1.12, 1.42, 1.18, 1.42, 1.2, 1.4]) if name[0] == 'm' else 0.92 + 0.3 * v / top
            gas = np.interp(t, [0, 4, 5, 11, 11.6, 16, 20], [0.8, 0.5, 0.35, 0.4, 1, 1, 0.85])
            if name[0] == 't': gas = np.interp(v / top, [0, 0.1, 1], [0.12, 0.6, 1])
            where = np.cumsum(v) / RATE; where -= where[9 * RATE]
            away = np.sqrt(far ** 2 + where ** 2); near = np.clip(far / away, 0, 1) ** 0.9
            def go(x, speed): at = np.cumsum(np.ones(len(t)) * speed); i = at.astype(int); return x[i % len(x)] * (1 - at % 1) + x[(i + 1) % len(x)] * (at % 1)
            x = go(pack[name], gears) * gas + go(pack['tyres'], 0.9 + 0.2 * v / top) * rolling * (v / top) ** 1.4
            x = (x * near + dull_of(x) * (1 - near)) * near
            side = (np.clip(where / 40, -1, 1) + 1) * np.pi / 4
            x = np.stack([x * np.cos(side), x * np.sin(side)], 1) * np.minimum(1, np.minimum(t / 0.8, (20 - t) / 1.2))[:, None]
            return x * 0.75 / np.max(np.abs(x))
        for scene, what in {'road-1-bus': ('motor', 11), 'road-2-truck': ('motor2', 11), 'road-3-vehicle-from-1929': ('motor3', 8), 'road-4-old-tram': ('tram', 9), 'road-5-new-tram': ('tram2', 12)}.items():
            save(out / 'listen' / f'{scene}.wav', stop_and_go(*what, rolling=0.0 if what[0][0] == 't' else 0.5))
        x = pack['traffic'][:30 * RATE]; x = np.stack([x, np.roll(pack['traffic'], 9 * RATE)[:30 * RATE]], 1); i = np.arange(len(x)) / RATE
        x = x * np.minimum(1, np.minimum(i, (30 - i)))[:, None]
        save(out / 'listen' / 'road-6-cars.wav', x * 0.75 / np.max(np.abs(x)))
