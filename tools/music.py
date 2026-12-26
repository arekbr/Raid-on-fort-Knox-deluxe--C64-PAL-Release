"""Compile the three PAL SID scores into the tables used by sound.h."""

import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

# The game sends song numbers from both C and the raster interrupt.
SONGS = [
    "bass",
    "step",
    "pickup",
    "deposit",
    "death",
    "bonus",
    "over",
    "step2",
    "title",
    "clear",
    "game_over",
    "intro",
]
WAVES = {"none": 0, "ring": 4, "tri": 16, "saw": 32, "pulse": 64, "noise": 128}
CHORDS = {
    "m": (0, 3, 7, 12),
    "M": (0, 4, 7, 12),
    "7": (0, 4, 7, 10),
    "m7": (0, 3, 7, 10),
    "M7": (0, 4, 7, 11),
    "d": (0, 3, 6, 12),
    "s4": (0, 5, 7, 12),
}


def number(value, low=0, high=255):
    n = int(value)
    if not low <= n <= high:
        raise ValueError(f"{n} outside {low}..{high}")
    return n


def pitch(text):
    # The note table reserves zero for a rest and starts with C1.
    match = re.fullmatch(r"([a-g])([#b]?)([0-9])", text)
    if not match:
        raise ValueError(f"Unknown note {text}")
    semitone = (0, 2, 4, 5, 7, 9, 11)["cdefgab".index(match[1])]
    semitone += {"": 0, "#": 1, "b": -1}[match[2]]
    return number((int(match[3]) - 1) * 12 + semitone + 1, 1, 95)


def register(hz):
    return min(65535, round(hz * (1 << 24) / 985248))


def frequency(note):
    return register(440 * 2 ** ((note - 46) / 12))


def options(parts, **defaults):
    seen = set()
    for part in parts:
        key, _, value = part.partition("=")
        if key not in defaults or key in seen or not value:
            raise ValueError(f"Invalid option {part}")
        seen.add(key)
        defaults[key] = value
    return defaults


def envelope(pair):
    a, b = pair.split(",")
    return number(a, 0, 15) * 16 + number(b, 0, 15)


def instrument(parts):
    p = options(
        parts,
        wave="",
        ad="0,0",
        sr="15,0",
        pw=128,
        pwstep=0,
        vib=0,
        vibdelay=0,
        sweep="0,0",
        gate=0,
        filter="none",
        note="",
    )
    ctrl = 0
    for wave in p["wave"].split("+"):
        if wave not in WAVES:
            raise ValueError(f"Invalid waveform {wave!r}")
        ctrl |= WAVES[wave]
    depth, time = p["sweep"].split(",")
    depth, time = number(depth, -32768, 32767), number(time)
    width = number(p["pw"], 32, 224)
    step = number(p["pwstep"], -8, 8)
    vibrato = number(p["vib"], 0, 2)
    route = attack = decay = 0
    filt = p["filter"]
    if filt == "route":
        route = 1
    elif filt.startswith("owner:"):
        a, d = filt[6:].split(",")
        route, attack, decay = 3, number(a), number(d, 1)
    elif filt != "none":
        raise ValueError(f"Invalid instrument filter {filt}")
    params = {
        "ctrl": ctrl,
        "ad": envelope(p["ad"]),
        "sr": envelope(p["sr"]),
        "pw": width,
        "pwl": width << 4,
        "pwh": width >> 4,
        "pws": step if ctrl & 64 else 0,
        "vib": vibrato,
        "vibd": number(p["vibdelay"]),
        "mode": (2 if time else 0) | (4 if vibrato else 0),
        "swlo": depth,
        "swhi": depth >> 8,
        "swn": time,
        "glen": number(p["gate"]),
        "fl": route,
        "fe": attack,
        "fd": decay,
    }
    return params, pitch(p["note"]) if p["note"] else None


@dataclass
class Track:
    low: int
    high: int
    bars: dict = field(default_factory=dict)
    order: list = field(default_factory=list)
    loop: int | None = None

    def sequence(self, names):
        if self.order or not names or names[-1] == "|" or names.count("|") > 1:
            raise ValueError("Invalid track order or loop")
        for name in names:
            if name == "|":
                self.loop = len(self.order)
            elif name in self.bars:
                self.order.append(name)
            else:
                raise ValueError(f"Unknown bar {name}")


@dataclass
class Song:
    speed: int
    rows: int
    resonance: int
    cutoff: int
    lfo: bool
    tempo: tuple
    tracks: dict = field(default_factory=dict)

    @classmethod
    def parse(cls, name, parts):
        p = options(parts, speed=6, rows=16, res=0, filter="", gspeed="")
        filt = p["filter"]
        if filt.startswith("const:"):
            cutoff = number(filt[6:])
        elif filt in ("", "lfo"):
            cutoff = 0
        else:
            raise ValueError(f"Invalid song filter {filt}")
        tempo = tuple(number(t, 1) for t in p["gspeed"].split(",")) if p["gspeed"] else ()
        if (name == "bass" and len(tempo) != 3) or (name != "bass" and tempo):
            raise ValueError("Only the bass uses three guard tempos")
        return cls(
            number(p["speed"], 1),
            number(p["rows"], 1),
            number(p["res"], 0, 15),
            cutoff,
            filt == "lfo",
            tempo,
        )


class Score:
    def __init__(self):
        self.instruments = {}
        self.ids = {}
        self.songs = {}

    def bar(self, tokens, song, track):
        events = []
        current = None
        for token in tokens:
            if token.startswith("@"):
                current = token[1:]
                if current not in self.instruments:
                    raise ValueError(f"Unknown instrument {current}")
                continue
            key, _, duration = token.partition(":")
            rows = number(duration, 1)
            if rows * max(song.tempo or (song.speed,)) > 255:
                raise ValueError("Event exceeds 255 frames")
            if key.startswith("!"):
                current = key[1:]
            if current is None:
                if key == "r":
                    events.append((0, 0, rows, 0))
                    continue
                raise ValueError("Select an instrument before playing a note")
            if current not in self.instruments:
                raise ValueError(f"Unknown instrument {current}")
            index = self.ids.setdefault(current, len(self.ids))
            params, fixed = self.instruments[current]
            if key == "r":
                events.append((0, index, rows, 0))
                continue
            if key.startswith("!"):
                if fixed is None:
                    raise ValueError(f"No fixed pitch for {current}")
                note = fixed
            else:
                if key.startswith("^"):
                    match = re.fullmatch(r"\^([a-g][#b]?[0-9])(.+)", key)
                    if not match or match[2] not in CHORDS:
                        raise ValueError(f"Invalid arpeggio {key}")
                    root = pitch(match[1])
                    note = tuple(root + n for n in CHORDS[match[2]])
                else:
                    note = pitch(key)
                for n in note if isinstance(note, tuple) else (note,):
                    if not track.low <= n <= track.high or frequency(n) >= 32768:
                        raise ValueError(f"Note outside the track range or vibrato limit: {key}")
            if song.tempo and params["glen"]:
                raise ValueError("Dynamic bass events cannot have fixed gates")
            events.append((note, index, rows, params["glen"]))
        if sum(e[2] for e in events) != song.rows:
            raise ValueError(f"Expected {song.rows} rows per bar")
        return events

    def read(self, source):
        song = track = None
        for lineno, line in enumerate(source.read_text().splitlines(), 1):
            # A sharp inside a note name is part of the pitch.
            parts = re.sub(r"(^|\s)#.*", "", line).split()
            if not parts:
                continue
            try:
                op, name, *args = parts
                if op == "instr":
                    if name in self.instruments:
                        raise ValueError(f"Repeated instrument {name}")
                    self.instruments[name] = instrument(args)
                elif op == "song":
                    if name not in SONGS or name in self.songs:
                        raise ValueError(f"Unknown or repeated song {name}")
                    song = self.songs[name] = Song.parse(name, args)
                    track = None
                elif op == "track" and song is not None:
                    voice = number(name, 1, 3)
                    limits = options(args, range="")["range"]
                    low, high = map(pitch, limits.split(".."))
                    if low > high or voice in song.tracks:
                        raise ValueError("Invalid range or duplicate track")
                    track = song.tracks[voice] = Track(low, high)
                elif op == "bar" and track is not None and args[:1] == [":"]:
                    if name in track.bars or name == "|":
                        raise ValueError(f"Invalid or repeated bar {name}")
                    track.bars[name] = self.bar(args[1:], song, track)
                elif op == "order:" and track is not None:
                    track.sequence([name, *args])
                else:
                    raise ValueError(f"Unexpected directive {op}")
            except ValueError as exc:
                raise ValueError(f"{source}:{lineno}: {exc}") from exc

    def encode(self):
        missing = set(SONGS) - self.songs.keys()
        if missing:
            raise ValueError(f"Missing songs: {sorted(missing)}")
        if not 1 <= len(self.ids) <= 63:
            raise ValueError("Expected 1 to 63 instruments")

        arps = {}
        stream = bytearray()
        starts, loops = [], []
        songs = [self.songs[name] for name in SONGS]
        for name, song in zip(SONGS, songs):
            # The driver adjusts only the third voice when guard speed changes.
            if name == "bass" and set(song.tracks) != {3}:
                raise ValueError("The guard bass must use voice 3 alone")
            if not song.tracks:
                raise ValueError(f"No tracks in {name}")
            for voice in range(1, 4):
                if voice not in song.tracks:
                    starts.append(0xFF00)
                    loops.append(0)
                    continue
                track = song.tracks[voice]
                if not track.order:
                    raise ValueError(f"Missing order for {name} voice {voice}")
                starts.append(len(stream))
                loops.append(len(stream))
                last = None
                for pos, bar in enumerate(track.order):
                    if pos == track.loop:
                        loops[-1] = len(stream)
                    for note, instrument_id, rows, gate in track.bars[bar]:
                        # Rests retain the old waveform when the gate closes.
                        duration = rows if song.tempo else rows * song.speed
                        if not note:
                            index = last if last is not None else instrument_id
                            stream.extend((0, index, duration, 255))
                            continue
                        last = instrument_id
                        if isinstance(note, tuple):
                            note = 128 + arps.setdefault(note, len(arps))
                        # The bass driver computes gate time from guard speed.
                        off = 0 if song.tempo else max(1, min(gate or 255, duration - 1))
                        stream.extend((note, last, duration, off))
                if track.loop is None:
                    stream.append(255)
                else:
                    # Bit 7 of the final instrument selects the loop pointer.
                    stream[-3] |= 128
        if len(arps) > 63 or len(stream) > 0xFF00:
            raise ValueError("Music exceeds the player limits")

        tables = {}

        def split(low, high, values):
            tables[low] = [value & 255 for value in values]
            tables[high] = [value >> 8 for value in values]

        split("mus_note_lo", "mus_note_hi", [0] + [frequency(n) for n in range(1, 96)])
        # Convert the three VIC tone dividers used by the siren to SID words.
        vic = bytearray()
        for shift in (4, 3, 2):
            for x in range(128):
                divisor = (127 - x or 128) * (1 << shift) * 16
                vic.extend(register(1108405 / divisor).to_bytes(2, "little"))
        tables["mus_vic"] = vic
        tables["mus_arp"] = [note for chord in arps for note in chord] or [0] * 4
        voices = [self.instruments[name][0] for name in self.ids]
        for key in voices[0]:
            tables["mi_" + key] = [v[key] & 255 for v in voices]
        tables["mp_data"] = stream
        split("sg_slo", "sg_shi", starts)
        split("sg_llo", "sg_lhi", loops)
        tables["sg_speed"] = [s.speed for s in songs]
        tables["sg_res"] = [s.resonance for s in songs]
        tables["sg_fb"] = [s.cutoff for s in songs]
        tables["sg_dyn"] = [int(bool(s.tempo)) for s in songs]
        tables["sg_lfo"] = [int(s.lfo) for s in songs]
        slow, normal, fast = self.songs["bass"].tempo
        tables["snd_gsp"] = [fast, fast, normal, slow]
        return tables


def compile_score(source, output):
    score = Score()
    for part in ("bass", "jingles", "title"):
        score.read(source / (part + ".mus"))
    tables = score.encode()
    output.mkdir(parents=True, exist_ok=True)

    def header(kind, lines):
        guard = f"RFK_GEN_MUSIC_{kind.upper()}_H"
        body = [f"#ifndef {guard}", f"#define {guard}", "", *lines, "#endif", ""]
        (output / f"music_{kind}.h").write_text("\n".join(body))

    data = []
    for name, values in tables.items():
        data.append(f"__export const char {name}[{len(values)}] = {{")
        for i in range(0, len(values), 16):
            data.append("\t" + ",".join(map(str, values[i : i + 16])) + ",")
        data.extend(["};", ""])
    header("data", data)
    header("decl", [f"extern const char {name}[];" for name in tables] + [""])
    ids = [f"#define SONG_{name.upper()} {i}" for i, name in enumerate(SONGS)]
    header("ids", ids + ["", f"#define MUS_N_INSTR {len(score.ids)}"])


if __name__ == "__main__":
    try:
        compile_score(Path("assets/music"), Path(sys.argv[1]) / "music")
    except (ValueError, OSError) as exc:
        sys.exit(str(exc))
