"""Construit la bibliothèque d'échantillons de Tortue Génial (v0.5.0).

Entrées (non versionnées, fournies par Ghislain) :
  --oneshots  dossier « ONE SHOTS INSTRUMENTS »
  --soundfonts dossier « SOUNDFONTS PAR FAMILLE »
  --analysis  analyse de hauteur des one-shots (tools/analyze_oneshots.py)
Sorties :
  samples/            fichiers Ogg Vorbis (installés dans <install>/Samples)
  tools/sample_presets.json   presets lus par generate_factory_presets.py

Règles « léger » : notes uniques seulement (phrases/boucles écartées), Ogg Vorbis q5,
mono quand le stéréo est inutile, silences coupés, longueur plafonnée, une seule couche
de vélocité par soundfont et au plus ~24 zones par instrument.
"""
import argparse, json, os, re, subprocess, sys, collections
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from sf2 import SF2

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT = os.path.join(REPO, "samples")
SR = 44100
PEAK = 10 ** (-3 / 20)

PHRASE = re.compile(r"(bongo|synthtom|riff|\bline|loop|rhythm|bounce|climb|turnaround|bebop|melody|ballady|\bbpm|\[kb\]|chorus|rise|slide|seq\b|\barp|chord|cmajor|amaj|rec_|sonnerie|videoclip|daimaoh|drone|tabla|guzchord|bendchord|\bchop|consolidated|lang -|sevenths|subida|entradas)", re.I)
BRANDS = re.compile(r"\b(ls-hhi|lc|gmbn|bc|cptl|cymatics|diginoiz|mvp3|track|pharrell|gremino|jungle|samplepack|vol|lpsp|waka|bellini|kirby|mario|ratchet|fisher|price|baby|einstein|dehumanised|harv|btdk|afp|man|b4d|spinz|zay|ghosty|kaioken|beat|london|ritter|destiny|ponko|soudiere|memphis|fl|dhs|kit01|jj|llw|sean|op|raw|wa|evolve|tedagame|sp|sf2|smpl|f|jd|mb|drechron|by|donmoja|samba|janeiro|chico|saxon|jesus|ethan|step|lex|instrument)\b", re.I)

FAMILY = {  # dossier -> (catégorie, groupe, libellé, type de réglages)
    "Piano": ("Piano", "One-shots", "Piano", "keys"),
    "Rhodes EPiano": ("Suitcase", "One-shots", "Rhodes", "keys"),
    "Clavinet": ("Suitcase", "One-shots", "Clavinet", "pluck"),
    "Orgue": ("Organ", "One-shots", "Orgue", "sustain"),
    "Basse": ("Bass", "One-shots", "Basse", "bass"),
    "Cordes": ("Strings", "One-shots", "Cordes", "sustain"),
    "Cuivres Brass": ("Brass", "One-shots", "Cuivres", "sustain"),
    "Trompette": ("Brass", "Trompettes", "Trompette", "sustain"),
    "Trombone": ("Brass", "Trombones & tubas", "Trombone", "sustain"),
    "Saxophone": ("Winds", "Bois à anche", "Sax", "sustain"),
    "Flute": ("Winds", "Flûtes", "Flûte", "sustain"),
    "Bois Woodwind": ("Winds", "Bois à anche", "Bois", "sustain"),
    "Accordeon Harmonica": ("Winds", "Anches libres", "Accordéon", "sustain"),
    "Guitare": ("Chords", "Guitares", "Guitare", "pluck"),
    "Harpe": ("Chords", "Harpe", "Harpe", "pluck"),
    "Koto Sitar": ("Chords", "Koto & Sitar", "Koto", "pluck"),
    "Pluck": ("Synth", "Plucks", "Pluck", "pluck"),
    "Synth": ("Synth", "One-shots", "Synth", "keys"),
    "Bells": ("Mallets", "Cloches", "Cloche", "mallet"),
    "Glockenspiel": ("Mallets", "Glockenspiel", "Glock", "mallet"),
    "Kalimba Mbira": ("Mallets", "Kalimba", "Kalimba", "mallet"),
    "Marimba": ("Mallets", "Marimba", "Marimba", "mallet"),
    "Music Box": ("Mallets", "Boîte à musique", "Boîte à musique", "mallet"),
    "Vibraphone": ("Mallets", "Vibraphone", "Vibes", "mallet"),
    "Xylophone": ("Mallets", "Xylophone", "Xylo", "mallet"),
}

def refine(fam, name):
    """corrige la famille d'après le nom (fichiers rangés dans le mauvais dossier)"""
    n = name.lower()
    cat, grp, lab, typ = FAMILY[fam]
    if re.search(r"808", n): return ("808", "One-shots", "808", "bass")
    if fam in ("Basse", "Koto Sitar") and re.search(r"\bsub\b", n): return ("Sub", "One-shots", "Sub", "bass")
    if "guitar bass" in n: return ("Bass", "One-shots", "Basse électrique", "bass")
    if re.search(r"agogo|cowbell|sleighbell|triangle|claves|synthtom", n): return ("Mallets", "Percussions", "Percu", "mallet")
    if "harpsichord" in n or "harpsy" in n: return ("Chords", "Clavecin", "Clavecin", "pluck")
    if "jaws harp" in n or "jaw_harp" in n: return ("Chords", "Guimbarde", "Guimbarde", "pluck")
    if fam == "Cordes" and re.search(r"santur|bozouki", n): return ("Chords", "Koto & Sitar", "Santour", "pluck")
    if fam == "Cordes" and re.search(r"fanfare|\bhor\d|hrn", n): return ("Brass", "Sections", "Cuivres", "sustain")
    if fam == "Cordes" and re.search(r"mute_string|k01stacou", n): return ("Strings", "One-shots", "Cordes pincées", "pluck")
    if fam == "Vibraphone" and "piano" in n: return ("Piano", "One-shots", "Piano", "keys")
    if fam == "Synth" and re.search(r"lead|voix", n): return ("Leads", "One-shots", "Lead", "sustain")
    return (cat, grp, lab, typ)

PARAMS = {
    "keys":   {"amp.attack": 1, "amp.decay": 4000, "amp.sustain": 1.0, "amp.release": 500, "voice.mode": "poly"},
    "pluck":  {"amp.attack": 0.5, "amp.decay": 4000, "amp.sustain": 1.0, "amp.release": 250, "voice.mode": "poly"},
    "mallet": {"amp.attack": 0.5, "amp.decay": 4000, "amp.sustain": 1.0, "amp.release": 600, "voice.mode": "poly", "reverb.mix": 0.15},
    "sustain": {"amp.attack": 8, "amp.decay": 400, "amp.sustain": 1.0, "amp.release": 280, "voice.mode": "poly", "reverb.mix": 0.12},
    "bass":   {"amp.attack": 0.5, "amp.decay": 4000, "amp.sustain": 1.0, "amp.release": 120, "voice.mode": "mono", "reverb.on": False},
    "piano_loop": {"amp.attack": 1, "amp.decay": 4000, "amp.sustain": 0.2, "amp.release": 650, "voice.mode": "poly", "reverb.mix": 0.14},
}
# variantes « synthé à base d'échantillons » (aucun fichier en plus : mêmes samples, autres réglages)
VARIANTS = {
    "keys": [("Lo-Fi", {"filter": 3200, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.35, "chorus.on": True, "chorus.mix": 0.2}),
             ("Ambient", {"amp.attack": 180, "amp.release": 2200, "reverb.mix": 0.45, "reverb.size": 0.85, "reverb.decay": 4.5, "width": 1.4})],
    "pluck": [("Echo", {"delay.on": True, "delay.mix": 0.25, "delay.time": 0.375, "reverb.mix": 0.2})],
    "mallet": [("Dream", {"reverb.mix": 0.4, "reverb.size": 0.8, "delay.on": True, "delay.mix": 0.18, "chorus.on": True, "chorus.mix": 0.25})],
    "sustain": [("Pad", {"amp.attack": 450, "amp.release": 1800, "filter": 4200, "reverb.mix": 0.4, "reverb.size": 0.8, "chorus.on": True, "chorus.mix": 0.3})],
    "bass": [],
    "piano_loop": [("Lo-Fi", {"filter": 3000, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.35, "chorus.on": True, "chorus.mix": 0.2}),
                   ("Ambient", {"amp.attack": 160, "amp.sustain": 0.5, "amp.release": 2400, "reverb.mix": 0.45, "reverb.size": 0.85, "reverb.decay": 4.5, "width": 1.4})],
}

def slug(s):
    s = s.lower().replace("é", "e").replace("è", "e").replace("ê", "e").replace("à", "a").replace("û", "u").replace("ô", "o").replace("î", "i").replace("â", "a").replace("ç", "c")
    return re.sub(r"[^a-z0-9]+", "_", s).strip("_")

def load_any(path):
    r = subprocess.run(["ffmpeg", "-v", "quiet", "-i", path, "-f", "f32le", "-ac", "2", "-ar", str(SR), "-"], capture_output=True)
    return np.frombuffer(r.stdout, dtype=np.float32).reshape(-1, 2).copy()

def encode(audio, sr, rel):
    """audio : (n, ch) float32. Écrit samples/<rel>.ogg, renvoie le nombre d'échantillons."""
    assert rel not in WRITTEN, "fichier écrit deux fois : " + rel
    WRITTEN.add(rel)
    path = os.path.join(OUT, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    ch = audio.shape[1]
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(sr), "-ac", str(ch), "-i", "-",
                    "-c:a", "libvorbis", "-q:a", "5", path], input=np.ascontiguousarray(audio, dtype=np.float32).tobytes(), check=True)
    return len(audio)

def to_mono_if_possible(a):
    if a.shape[1] == 2:
        l, r = a[:, 0], a[:, 1]
        if np.std(l) > 0 and np.std(r) > 0 and np.corrcoef(l, r)[0, 1] > 0.995 and abs(np.std(l) / np.std(r) - 1) < 0.1:
            return a.mean(1, keepdims=True)
        if np.std(r) == 0 or np.std(l) == 0:
            return a.mean(1, keepdims=True)
    return a

def trim(a, sr, cap_s, fade_s=0.15):
    env = np.abs(a).max(1)
    peak = env.max() if len(env) else 0
    if peak <= 0: return a[:0]
    nz = np.nonzero(env > peak * 10 ** (-50 / 20))[0]
    s = max(0, nz[0] - int(0.002 * sr))
    tail = np.nonzero(env > peak * 10 ** (-60 / 20))[0][-1]
    e = min(len(a), tail + int(0.02 * sr), s + int(cap_s * sr))
    a = a[s:e].copy()
    f = min(len(a), int(fade_s * sr))
    if f > 0: a[-f:] *= np.linspace(1, 0, f)[:, None]
    return a

def series_key(name):
    k = name.lower()
    k = re.sub(r"^\d+\[kb\]", "", k)
    k = re.sub(r"\.(wav|mp3|aif|aiff)", "", k)
    k = re.sub(r"\(\d+\)", " ", k).strip()
    k = re.sub(r"(?<=[a-z])[a-g](#|s|b)?-?\d$", "", k)
    k = re.sub(r"(?<![a-z])[a-h](#|b|s)?\s?-?\d(?![a-z0-9])", " ", k)
    k = re.sub(r"(?<![a-z])[a-h](#|b)?(?![a-z0-9])", " ", k)
    k = re.sub(r"rr\d+|\d+", " ", k)
    return re.sub(r"[^a-z]+", " ", k).strip()

DESC = [(r"bright", "Brillant"), (r"dark", "Sombre"), (r"lo-?fi", "Lo-Fi"), (r"vintage", "Vintage"), (r"grand", "Grand"), (r"wah", "Wah"),
        (r"party", "Fête"), (r"fanfare", "Fanfare"), (r"trap", "Trap"), (r"rave", "Rave"), (r"stab", "Stab"), (r"\bhit", "Hit"),
        (r"mute", "Sourdine"), (r"orch", "Orchestre"), (r"ensemble", "Ensemble"), (r"violin", "Violon"), (r"horn|hrn|\bhor\d", "Cor"),
        (r"short", "Court"), (r"long", "Long"), (r"acou", "Acoustique"), (r"ethnic", "Ethnique"), (r"wood", "Bois"), (r"tutti", "Tutti"),
        (r"distr?or|overdrive|_dist", "Saturé"), (r"church|chuch", "Église"), (r"tubular", "Tubulaire"), (r"triangle", "Triangle"),
        (r"sleigh", "Grelots"), (r"agogo", "Agogo"), (r"cowbell", "Cloche à vache"), (r"claves", "Claves"), (r"spanish", "Espagnole"),
        (r"electric", "Électrique"), (r"erhu", "Erhu"), (r"sitar", "Sitar"), (r"koto", "Koto"), (r"santur", "Santour"), (r"bozouki", "Bouzouki"),
        (r"recorder", "Flûte à bec"), (r"spit", "Souffle"), (r"flutey", "Synth"), (r"analog", "Analog"), (r"saw", "Saw"), (r"square", "Square"),
        (r"glitch", "Glitch"), (r"alto", "Alto"), (r"tenor", "Ténor"), (r"solo", "Solo"), (r"drill", "Drill"), (r"clean", "Clean"),
        (r"funk", "Funk"), (r"tuba", "Tuba"), (r"toy", "Jouet"), (r"laut", "Fort"), (r"trojan|regea", "Reggae"), (r"oscillator", "Oscillateur"),
        (r"release", "Release"), (r"mellorgan", "Mello"), (r"guitar bass", ""), (r"synth", "Synth")]

def nice_label(name, fallback):
    n = name.lower(); out = []
    for rx, word in DESC:
        if re.search(rx, n) and word and word not in out and word != fallback: out.append(word)
        if len(out) == 2: break
    return " ".join(out)

def note_name(m):
    return ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"][m % 12] + str(m // 12 - 1)

def zones_from_roots(items, extend=12):
    """items triés par root -> lo/hi aux points médians"""
    items.sort(key=lambda z: z["root"])
    for i, z in enumerate(items):
        z["lo"] = 0 if i == 0 else (items[i - 1]["root"] + z["root"]) // 2 + 1
        z["hi"] = 127 if i == len(items) - 1 else (z["root"] + items[i + 1]["root"]) // 2
    items[0]["lo"] = max(0, items[0]["root"] - extend)
    items[-1]["hi"] = min(127, items[-1]["root"] + extend)
    return items

def thin(items, maxz):
    if len(items) <= maxz: return items
    step = len(items) / maxz
    return [items[int(i * step)] for i in range(maxz)]

def yin(x,sr=SR,fmin=27,fmax=2100):
    n=len(x); W=2048 if fmin>40 else 4096
    best=[]
    # analyse several frames after attack
    starts=[int(sr*t) for t in (0.08,0.15,0.25,0.4)]
    for s in starts:
        if s+2*W>n: continue
        f=x[s:s+2*W].astype(np.float64)
        if np.sqrt(np.mean(f**2))<1e-3: continue
        tmax=int(sr/fmin); tmin=int(sr/fmax); tmax=min(tmax,W-1)
        d=np.array([np.sum((f[:W]-f[t:t+W])**2) for t in range(tmax+1)])
        cm=d.copy(); cm[1:]=d[1:]*np.arange(1,tmax+1)/np.maximum(np.cumsum(d[1:]),1e-12); cm[0]=1
        idx=None
        for t in range(tmin,tmax):
            if cm[t]<0.15 and cm[t]<=cm[t+1]: idx=t;break
        if idx is None:
            t=tmin+int(np.argmin(cm[tmin:tmax])); 
            if cm[t]>0.35: continue
            idx=t
        a,b,c=cm[idx-1],cm[idx],cm[idx+1]; den=a-2*b+c; off=0.5*(a-c)/den if den!=0 else 0
        best.append((sr/(idx+off),cm[idx]))
    if not best: return None,1
    fs=np.array([b[0] for b in best]); m=np.median(fs)
    midi=69+12*np.log2(m/440); spread=np.max(np.abs(12*np.log2(fs/m)))
    return float(midi), float(spread+min(b[1] for b in best))

def refine_tune(a, sr, root, tune_cents, looped, ls, le):
    """affine la justesse d'une zone de soundfont par mesure (à ±1 demi-ton de la note annoncée)"""
    x = a.mean(1)
    if looped and le > ls:
        reps = int(sr * 1.2 / max(1, le - ls)) + 1
        x = np.concatenate([x[:le]] + [x[ls:le]] * reps)
    if sr != SR:
        r = subprocess.run(["ffmpeg", "-v", "quiet", "-f", "f32le", "-ar", str(sr), "-ac", "1", "-i", "-", "-f", "f32le", "-ar", str(SR), "-"],
                           input=x.astype(np.float32).tobytes(), capture_output=True)
        x = np.frombuffer(r.stdout, dtype=np.float32)
    m, conf = yin(x, fmin=25)
    if m is None or conf > 0.3: return tune_cents, None
    exp = root + tune_cents / 100
    d = ((m - exp) + 6) % 12 - 6
    LOG.append((round(exp, 2), round(m, 2), round(conf, 3)))
    if abs(m - exp) > 1.0 and conf < 0.12:      # le fichier SF2 se trompe (souvent d'une octave) : la mesure fait foi
        return round((m - root) * 100, 1), round(m, 2)
    if abs(d) <= 1.0: return round(tune_cents + d * 100, 1), round(m, 2)
    return tune_cents, round(m, 2)
LOG = []

PRESETS = []
WRITTEN = set()
NAMES = set()
STATS = collections.Counter()
COUNT = collections.Counter()

def add_preset(name, cat, group, tags, sound, ptype, variants=True, desc=""):
    base = name
    i = 2
    while name in NAMES: name = f"{base} {i}"; i += 1
    NAMES.add(name)
    params = dict(PARAMS[ptype])
    PRESETS.append({"name": name, "category": cat, "group": group, "tags": tags, "sound": sound, "params": params})
    if variants:
        for vname, extra in VARIANTS[ptype]:
            n2 = f"{name} {vname}"
            if n2 in NAMES: continue
            NAMES.add(n2)
            PRESETS.append({"name": n2, "category": cat, "group": group, "tags": tags + [vname.lower(), "synthé à base d'échantillons"],
                            "sound": sound, "params": {**params, **extra}})

def build_oneshots(root, analysis):
    data = json.load(open(analysis, encoding="utf-8"))
    by_series = collections.defaultdict(list)
    for x in data:
        if "err" in x or x.get("midi") is None: STATS["os_rejets"] += 1; continue
        if PHRASE.search(x["file"]) or x["conf"] >= 0.25 or x["dur"] > 12 or x["dur"] < 0.08: STATS["os_rejets"] += 1; continue
        cat, grp, lab, typ = refine(x["fam"], x["file"])
        x["cat"], x["grp"], x["lab"], x["typ"] = cat, grp, lab, typ
        by_series[(x["fam"], cat, series_key(x["file"]))].append(x)
    for (fam, cat, key), items in sorted(by_series.items()):
        items.sort(key=lambda x: x["conf"])
        distinct = {}
        for x in items: distinct.setdefault(round(x["midi"]), x)
        x0 = items[0]
        label = nice_label(x0["file"], x0["lab"])
        if x0["lab"] == "Percu": x0 = dict(x0, lab=label.split()[0] if label else "Percu"); label = " ".join(label.split()[1:])
        tags = [x0["lab"].lower(), fam.lower(), "sample"]
        if len(distinct) >= 4:   # instrument multi-échantillonné
            sel = thin(sorted(distinct.values(), key=lambda x: x["midi"]), 24)
            zs = []
            ns = slug(f"{fam}_{key or 'set'}")
            for x in sel:
                a = load_any(os.path.join(root, fam, x["file"]))
                a = to_mono_if_possible(trim(a, SR, 6.0))
                if len(a) < 64: continue
                a *= PEAK / max(1e-6, np.abs(a).max())
                r = round(x["midi"])
                rel = f"OS/{ns}/{note_name(r).replace('#', 's')}.ogg"
                encode(a, SR, rel)
                zs.append({"file": rel, "root": r, "tune": round((x["midi"] - r) * 100, 1)})
            if len(zs) < 2: continue
            zs = zones_from_roots(zs, 6 if x0["typ"] == "bass" else 12)
            STATS["os_multi"] += 1; STATS["os_fichiers"] += len(zs)
            nm = f"{cat} - {x0['lab']}{' ' + label if label else ''} Multi"
            add_preset(nm, cat, x0["grp"] if x0["grp"] != "One-shots" else "Multi-échantillons", tags + ["multi"],
                       {"source": "multi", "rootNote": -1, "transpose": 0, "zones": zs}, x0["typ"])
        else:                    # one-shots isolés : au plus 3 par série
            for n, x in enumerate(items[:3]):
                a = load_any(os.path.join(root, fam, x["file"]))
                a = to_mono_if_possible(trim(a, SR, 8.0))
                if len(a) < 64: continue
                a *= PEAK / max(1e-6, np.abs(a).max())
                r = round(x["midi"])
                rel = f"OS/{slug(fam)}/{slug(key or 'son')}_{n + 1}_{note_name(r).replace('#', 's')}.ogg"
                encode(a, SR, rel)
                STATS["os_single"] += 1; STATS["os_fichiers"] += 1
                COUNT[(cat, x["lab"], label)] += 1
                add_preset(f"{cat} - {x['lab']}{' ' + label if label else ''} {COUNT[(cat, x['lab'], label)]:02d}", cat, x["grp"], tags,
                           {"source": "file:" + rel, "rootNote": r, "tune": round((x["midi"] - r) * 100, 1), "transpose": 0},
                           x["typ"], variants=(n == 0))

# --- soundfonts : fichier, preset SF2, nom, catégorie, groupe, type, zones max, durée max (s)
SF = [
    ("Cuivres Brass/MB Brass Section.sf2", "BrassSect", "Brass - Section Studio", "Brass", "Sections", "sustain"),
    ("Cuivres Brass/PYREX BRASS.sf2", "Trombones 8vb W", "Brass - Trombones Cinéma", "Brass", "Trombones & tubas", "sustain"),
    ("Cuivres Brass/ZSF_Brass_Ensemble_SE.sf2", "061", "Brass - Ensemble Stéréo", "Brass", "Sections", "sustain"),
    ("Glockenspiel/glockenspiel 2.sf2", None, "Mallets - Glockenspiel Cristal", "Mallets", "Glockenspiel", "mallet"),
    ("Guitare/702-BuenaStrat_Marshall.SF2", None, "Chords - Guitare Électrique Crunch", "Chords", "Guitares", "sustain"),
    ("Piano/AI-APiano02trans.SF2", None, "Piano - Grand Studio", "Piano", "Pianos à queue", "keys"),
    ("Piano/Drama Piano.sf2", None, "Piano - Lo-Fi Drama", "Piano", "Pianos lo-fi", "piano_loop"),
    ("Piano/Electric Grand HQ.sf2", None, "Piano - Electric Grand HQ", "Piano", "Pianos électriques", "keys"),
    ("Piano/Electro Piano 3.sf2", "Elect Piano", "Suitcase - Electro Piano", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Piano/FM Piano.sf2", None, "Suitcase - FM Piano 80s", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Piano/Fantasy Piano.sf2", None, "Piano - Fantasy", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/Fazioli Grand Piano .SF2", "Fazioli Grand Bri", "Piano - Grand Italien", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/Full Grand Piano.sf2", "Grand", "Piano - Full Grand", "Piano", "Pianos à queue", "keys"),
    ("Piano/Giga Piano.sf2", None, "Piano - Grand B Concert", "Piano", "Pianos à queue", "keys"),
    ("Piano/Grand Piano.sf2", None, "Piano - Lo-Fi Grand", "Piano", "Pianos lo-fi", "piano_loop"),
    ("Piano/Kawai Grand Piano.sf2", "Kawai Grand 1", "Piano - Grand Japonais", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/Motif Piano.SF2", "Grand Piano.", "Piano - Workstation Grand", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/Piano Bass.sf2", None, "Bass - Piano Bass", "Bass", "Multi-échantillons", "bass"),
    ("Piano/Piano Korg Triton.SF2", None, "Piano - Workstation 2000", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/SC55 Piano V2.sf2", "Piano 1", "Piano - GM Rack", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/Stereo Piano.sf2", None, "Piano - Lo-Fi Stéréo", "Piano", "Pianos lo-fi", "piano_loop"),
    ("Piano/Tight Piano.sf2", None, "Piano - Lo-Fi Tight", "Piano", "Pianos lo-fi", "piano_loop"),
    ("Piano/West Coast Piano.sf2", "Piano 3", "Piano - West Coast", "Piano", "Pianos à queue", "piano_loop"),
    ("Piano/West Coast Piano.sf2", "E.Piano 1", "Suitcase - West Coast EP", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Rhodes EPiano/Electric Piano 1.sf2", None, "Suitcase - Electric Piano Vintage", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Rhodes EPiano/Electric Piano 2.sf2", None, "Suitcase - Tine Rhodes", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Rhodes EPiano/Electric Piano 4.SF2", "Epiano 2", "Suitcase - Epiano Stéréo", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Rhodes EPiano/Electric Piano 5.sf2", None, "Suitcase - Tec Piano", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Rhodes EPiano/Electric Piano 6.SF2", None, "Suitcase - Epiano Classic", "Suitcase", "Pianos électriques", "piano_loop"),
    ("Synth/Crunk [moog]2007.with.sustain.sf2", None, "Synth - Crunk Analog", "Synth", "Multi-échantillons", "sustain"),
    ("Synth/SquarishLead.sf2", None, "Leads - Squarish", "Leads", "Multi-échantillons", "sustain"),
]

def build_soundfonts(root):
    for rel, pname, name, cat, grp, ptype in SF:
        sf = SF2(os.path.join(root, rel))
        idx = 0
        if pname:
            idx = next(i for n, _, _, i in sf.presets() if n == pname)
        regs = sf.instrument_regions(idx)
        # une couche de vélocité : celle qui contient 100
        regs = [r for r in regs if r["vlo"] <= 100 <= r["vhi"]] or regs
        by_key = collections.OrderedDict()
        for r in regs: by_key.setdefault((r["lo"], r["hi"]), []).append(r)
        keys = sorted(by_key, key=lambda k: k[0])
        groups = [by_key[k] for k in keys]
        groups = thin(groups, 24)
        ns = slug(name.split(" - ", 1)[1])
        zs = []
        raw = []
        for g in groups:
            left = next((r for r in g if r["typ"] & 4), None)
            right = next((r for r in g if r["typ"] & 2), None)
            mono = next((r for r in g if r["typ"] & 1), None)
            chans = [left, right] if left and right else [mono or left or right]
            r0 = chans[0]
            n = min(c["end"] - c["start"] for c in chans)
            cap = int((8.0 if r0["root"] < 60 else 6.0) * r0["sr"])
            looped = r0["loop"] and r0["le"] - r0["ls"] > 64 and r0["ls"] >= r0["start"] and r0["le"] <= r0["end"]
            stop = min(n, (r0["le"] - r0["start"] + 8) if looped else cap)
            a = np.stack([sf.data(c["start"], c["start"] + stop) for c in chans], 1)
            gain = 10 ** (-r0["atten"] * 0.4 / 20)   # atténuation SF2 (en cB, échelle « EMU » ≈ 0.4)
            a *= gain
            if not looped:
                a = trim(a, r0["sr"], cap / r0["sr"], 0.25)
            raw.append((a, r0, looped))
        peak = max(np.abs(a).max() for a, _, _ in raw)
        for zi, (a, r0, looped) in enumerate(raw):
            if len(a) < 64: continue
            a = to_mono_if_possible(a * (PEAK / max(peak, 1e-6))) if not looped else a * (PEAK / max(peak, 1e-6))
            relf = f"SF/{ns}/{zi:02d}_{note_name(r0['root']).replace('#', 's')}.ogg"
            encode(a, r0["sr"], relf)
            t, meas = (round(-r0["tune"] * 100, 1), None) if ptype == "mallet" else refine_tune(a, r0["sr"], r0["root"], round(-r0["tune"] * 100, 1), looped, int(r0["ls"] - r0["start"]), int(r0["le"] - r0["start"]))
            if meas is not None: STATS["sf_mesures"] += 1
            z = {"file": relf, "root": r0["root"], "tune": t, "lo": r0["lo"], "hi": r0["hi"]}
            if looped:
                z["loopStart"] = int(r0["ls"] - r0["start"]); z["loopEnd"] = int(r0["le"] - r0["start"])
            zs.append(z)
        # bouche les trous laissés par l'allègement
        zs.sort(key=lambda z: z["lo"])
        for i in range(len(zs) - 1):
            if zs[i + 1]["lo"] > zs[i]["hi"] + 1:
                mid = (zs[i]["hi"] + zs[i + 1]["lo"]) // 2
                zs[i]["hi"] = mid; zs[i + 1]["lo"] = mid + 1
        bad = [l for l in LOG if abs(l[1] - l[0]) > 1.0]
        if bad: print(name, "zones corrigées/douteuses :", bad[:6], "sur", len(LOG))
        LOG.clear()
        STATS["sf_instruments"] += 1; STATS["sf_fichiers"] += len(zs)
        add_preset(name, cat, grp, [cat.lower(), "soundfont", "multi"], {"source": "multi", "rootNote": -1, "transpose": 0, "zones": zs}, ptype)

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--oneshots", required=True)
    ap.add_argument("--soundfonts", required=True)
    ap.add_argument("--analysis", required=True)
    a = ap.parse_args()
    if os.path.isdir(OUT):
        import shutil; shutil.rmtree(OUT)
    build_soundfonts(a.soundfonts)
    build_oneshots(a.oneshots, a.analysis)
    with open(os.path.join(HERE, "sample_presets.json"), "w", encoding="utf-8") as f:
        json.dump(PRESETS, f, ensure_ascii=False, indent=1)
    size = sum(os.path.getsize(os.path.join(d, x)) for d, _, fs in os.walk(OUT) for x in fs)
    print(dict(STATS), "presets", len(PRESETS), "taille", round(size / 1e6, 1), "Mo")
