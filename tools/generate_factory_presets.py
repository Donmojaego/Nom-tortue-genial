"""Génère les presets d'usine (sons synthétisés) de Tortue Génial.
Usage : python tools/generate_factory_presets.py
Chaque preset = un fichier JSON dans presets/factory/<Catégorie>/.
"""
import json, os, re, shutil

ROOT = os.path.join(os.path.dirname(__file__), "..", "presets", "factory")

def preset(name, cat, tags, source, params, root=-1, transpose=0):
    return {"name": name, "category": cat, "tags": tags,
            "sound": {"source": source, "rootNote": root, "transpose": transpose},
            "params": params}

KEYS = {"amp.attack": 3, "amp.decay": 1800, "amp.sustain": 0.35, "amp.release": 420, "voice.mode": "poly"}
P = []
# --- Suitcase / EP (provisoires en FM, à remplacer par de vrais samples)
P += [
 preset("Suitcase - Roshi Warm Rhodes", "Suitcase", ["rhodes", "warm", "rnb"], "factory:ep:0", {**KEYS, "filter": 6500, "chorus.on": True, "chorus.mix": 0.25, "reverb.mix": 0.18}),
 preset("Suitcase - Roshi Tremolo Rhodes", "Suitcase", ["rhodes", "tremolo"], "factory:ep:0", {**KEYS, "lfo.rate": 5.5, "lfo.depth": 0.25, "lfo.shape": "sine", "filter": 5200, "reverb.mix": 0.2}),
 preset("Suitcase - Roshi Saturated Rhodes", "Suitcase", ["rhodes", "saturé", "lo-fi"], "factory:ep:0", {**KEYS, "drive.on": True, "drive.gain": 0.45, "drive.mix": 0.5, "filter": 5000}),
 preset("Suitcase - Shell Wurli Warm", "Suitcase", ["wurlitzer", "warm"], "factory:wurli:0", {**KEYS, "filter": 6000, "reverb.mix": 0.15}),
 preset("Suitcase - Shell Wurli Dirty", "Suitcase", ["wurlitzer", "dirty"], "factory:wurli:1", {**KEYS, "drive.on": True, "drive.gain": 0.35, "drive.mix": 0.4}),
 preset("Suitcase - Clav Funk Turtle", "Suitcase", ["clavinet", "funk"], "factory:clav:0", {**KEYS, "amp.decay": 600, "amp.sustain": 0.2, "amp.release": 90, "reverb.on": False}),
 preset("Suitcase - Vintage EP Lagoon", "Suitcase", ["ep", "vintage"], "factory:ep:0", {**KEYS, "filter": 3800, "chorus.on": True, "chorus.mix": 0.4, "delay.on": True, "delay.mix": 0.12, "delay.time": 0.33}),
]
# --- Piano
P += [
 preset("Piano - Felt Kame Night", "Piano", ["feutré", "lo-fi", "doux"], "factory:felt:0", {**KEYS, "amp.release": 900, "reverb.mix": 0.3, "reverb.size": 0.6}),
 preset("Piano - Cinematic Shell Grand", "Piano", ["cinématique"], "factory:felt:0", {**KEYS, "amp.release": 2200, "reverb.mix": 0.45, "reverb.size": 0.85, "reverb.decay": 4.5, "width": 1.4}),
]
# --- Bass
BASS = {"voice.mode": "mono", "glide": 40, "amp.attack": 2, "amp.decay": 900, "amp.sustain": 0.6, "amp.release": 120, "reverb.on": False}
P += [
 preset("Bass - Capsule Finger Bass", "Bass", ["fingered", "afro", "rnb"], "factory:fbass:0", {**BASS}),
 preset("Bass - Picked Carapace", "Bass", ["picked"], "factory:fbass:0", {**BASS, "transient.punch": 5, "transient.mix": 1, "filter": 9000}),
 preset("Bass - Slap Carapace", "Bass", ["slap", "funk"], "factory:fbass:0", {**BASS, "transient.punch": 9, "transient.attack": 3, "transient.hold": 25, "eq.mid": -3, "eq.high": 4}),
 preset("Bass - Upright Lagoon", "Bass", ["upright", "jazz"], "factory:fbass:0", {**BASS, "filter": 1800, "amp.release": 300, "reverb.on": True, "reverb.mix": 0.08}),
]
# --- Sub
SUB = {"voice.mode": "legato", "glide": 90, "amp.attack": 4, "amp.decay": 400, "amp.sustain": 1, "amp.release": 160, "sample.loop": True, "reverb.on": False}
P += [
 preset("Sub - Turtle Deep Sub", "Sub", ["clean", "trap"], "factory:sub:1", {**SUB}),
 preset("Sub - Dark Shell Sub", "Sub", ["dark", "drill"], "factory:sub:0", {**SUB, "filter": 220}),
 preset("Sub - Cinematic Abyss", "Sub", ["cinématique"], "factory:sub:0", {**SUB, "amp.attack": 250, "amp.release": 1800, "reverb.on": True, "reverb.mix": 0.15, "reverb.decay": 4}),
 preset("Sub - Analog Kame Sub", "Sub", ["analog"], "factory:sub:3", {**SUB, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.3}),
]
# --- 808
B808 = {"voice.mode": "legato", "glide": 120, "amp.attack": 1, "amp.decay": 3000, "amp.sustain": 1, "amp.release": 140, "reverb.on": False}
P += [
 preset("808 - Kame Clean", "808", ["clean", "trap"], "factory:808:0", {**B808, "808.decay": 1400}),
 preset("808 - Kame Saturated Glide", "808", ["saturé", "glide", "trap"], "factory:808:2", {**B808, "808.decay": 1200, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.35}),
 preset("808 - Drill Shell Long", "808", ["long", "drill", "glide"], "factory:808:1", {**B808, "808.decay": 3200, "glide": 180}),
 preset("808 - Trap Short Punch", "808", ["court", "trap"], "factory:808:4", {**B808, "voice.mode": "mono", "808.decay": 400, "transient.punch": 4}),
 preset("808 - Distorted Lava", "808", ["distordu"], "factory:808:3", {**B808, "808.decay": 1600, "drive.on": True, "drive.gain": 0.6, "drive.mix": 0.5, "filter": 9000}),
]
# --- Drums (kits : notes C1 à G1)
KIT = {"amp.attack": 0, "amp.release": 60, "reverb.mix": 0.06}
P += [
 preset("Drums - Turtle Trap Kit", "Drums", ["trap", "kit"], "factory-kit:0", {**KIT}),
 preset("Drums - Drill Shell Kit", "Drums", ["drill", "kit"], "factory-kit:1", {**KIT, "eq.high": 2}),
 preset("Drums - Afro Shell Kit", "Drums", ["afrobeat", "kit"], "factory-kit:2", {**KIT, "reverb.mix": 0.12}),
 preset("Drums - Lo-fi Lagoon Kit", "Drums", ["lo-fi", "kit"], "factory-kit:3", {**KIT, "filter": 5200, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.3}),
]
# --- Synth
P += [
 preset("Synth - Lagoon Pad", "Synth", ["pad"], "factory:pad:0", {"amp.attack": 600, "amp.decay": 1500, "amp.sustain": 0.8, "amp.release": 1800, "sample.loop": True, "chorus.on": True, "reverb.mix": 0.35, "reverb.size": 0.7}),
 preset("Synth - Shell Pluck", "Synth", ["pluck"], "factory:pluck:0", {"amp.attack": 1, "amp.decay": 400, "amp.sustain": 0, "amp.release": 200, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.2}),
 preset("Synth - Golden Bell", "Synth", ["bell"], "factory:bell:0", {"amp.attack": 1, "amp.decay": 2500, "amp.sustain": 0, "amp.release": 1200, "reverb.mix": 0.3}),
 preset("Synth - Kame Lead", "Synth", ["lead"], "factory:lead:0", {"voice.mode": "legato", "glide": 60, "amp.attack": 5, "amp.sustain": 0.9, "sample.loop": True, "delay.on": True, "delay.mix": 0.15}),
]
# --- FX
P += [
 preset("FX - Rising Shell", "FX", ["riser", "transition"], "factory:riser:0", {"reverb.mix": 0.3}),
 preset("FX - Impact Carapace", "FX", ["impact"], "factory:impact:0", {"reverb.mix": 0.35, "reverb.size": 0.8}),
]

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

if __name__ == "__main__":
    if os.path.isdir(ROOT): shutil.rmtree(ROOT)
    for p in P:
        d = os.path.join(ROOT, p["category"])
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, slug(p["name"]) + ".json"), "w", encoding="utf-8") as f:
            json.dump(p, f, ensure_ascii=False, indent=2)
    # même liste pour l'aperçu en ligne (ui/presets.js)
    ui = os.path.join(os.path.dirname(__file__), "..", "ui", "presets.js")
    with open(ui, "w", encoding="utf-8") as f:
        f.write("// Généré par tools/generate_factory_presets.py — ne pas modifier à la main\n")
        f.write("window.TG_FACTORY=" + json.dumps(P, ensure_ascii=False) + ";\n")
    print(len(P), "presets")
