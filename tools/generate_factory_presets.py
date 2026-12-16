"""Génère les presets d'usine (sons synthétisés) de Tortue Génial.
Usage : python tools/generate_factory_presets.py
Chaque preset = un fichier JSON dans presets/factory/<Catégorie>/.
"""
import json, os, re, shutil

ROOT = os.path.join(os.path.dirname(__file__), "..", "presets", "factory")

def preset(name, cat, tags, source, params, root=-1, transpose=0, group=None):
    return {"name": name, "category": cat, "tags": tags, **({"group": group} if group else {}),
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
 preset("Bass - Capsule Finger Bass", "Bass", ["fingered", "afro", "rnb"], "factory:ksbass:0", {**BASS}),
 preset("Bass - Picked Carapace", "Bass", ["picked"], "factory:ksbass:1", {**BASS, "transient.punch": 5, "transient.mix": 1, "filter": 9000}),
 preset("Bass - Slap Carapace", "Bass", ["slap", "funk"], "factory:ksbass:2", {**BASS, "transient.punch": 9, "transient.attack": 3, "transient.hold": 25, "eq.mid": -3, "eq.high": 4}),
 preset("Bass - Upright Lagoon", "Bass", ["upright", "jazz"], "factory:ksbass:3", {**BASS, "filter": 1800, "amp.release": 300, "reverb.on": True, "reverb.mix": 0.08}),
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

# ===== v0.1.1 : +20 presets d'instruments =====
P += [
 preset("Suitcase - Neo Soul Rhodes", "Suitcase", ["rhodes", "neo soul", "rnb"], "factory:ep:0", {**KEYS, "filter": 4800, "chorus.on": True, "chorus.rate": 0.5, "chorus.mix": 0.35, "reverb.mix": 0.22, "eq.low": 2}),
 preset("Suitcase - Lo-fi Tape Rhodes", "Suitcase", ["rhodes", "lo-fi"], "factory:ep:0", {**KEYS, "filter": 3000, "lfo.rate": 0.6, "lfo.depth": 0.12, "drive.on": True, "drive.gain": 0.25, "drive.mix": 0.3, "reverb.mix": 0.2}),
 preset("Suitcase - Afro Wurli Groove", "Suitcase", ["wurlitzer", "afrobeat"], "factory:wurli:0", {**KEYS, "amp.decay": 900, "amp.sustain": 0.25, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.14}),
 preset("Piano - Felt Bedroom", "Piano", ["feutré", "lo-fi", "pop"], "factory:felt:0", {**KEYS, "filter": 2600, "amp.release": 700, "reverb.mix": 0.25}),
 preset("Piano - Trap Bell Piano", "Piano", ["trap", "mélodie"], "factory:felt:0", {**KEYS, "eq.high": 3, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.2, "reverb.mix": 0.3}),
 preset("Piano - Drill Dark Keys", "Piano", ["drill", "sombre"], "factory:felt:0", {**KEYS, "filter": 1800, "pitch": -12, "reverb.mix": 0.35, "reverb.size": 0.75, "width": 1.3}),
 preset("Bass - RnB Smooth Finger", "Bass", ["fingered", "rnb"], "factory:ksbass:0", {**BASS, "filter": 2400, "glide": 70}),
 preset("Bass - Funk Pick Punch", "Bass", ["picked", "funk"], "factory:ksbass:1", {**BASS, "transient.punch": 6, "transient.attack": 4, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
 preset("Bass - Fretless Lagoon", "Bass", ["fretless", "jazz"], "factory:ksbass:4", {**BASS, "voice.mode": "legato", "glide": 160, "filter": 1500, "chorus.on": True, "chorus.mix": 0.2}),
 preset("Sub - Afro Round Sub", "Sub", ["afrobeat", "clean"], "factory:sub:1", {**SUB, "glide": 60, "amp.release": 220}),
 preset("Sub - Wobble Shell Sub", "Sub", ["wobble"], "factory:sub:2", {**SUB, "filter": 400, "lfo.rate": 3, "lfo.depth": 0.35}),
 preset("808 - UK Drill Slide", "808", ["drill", "glide", "long"], "factory:808:1", {**B808, "808.decay": 2600, "glide": 220, "drive.on": True, "drive.gain": 0.25, "drive.mix": 0.3}),
 preset("808 - Afro Knock", "808", ["afrobeat", "court"], "factory:808:4", {**B808, "voice.mode": "mono", "808.decay": 600, "transient.punch": 5}),
 preset("808 - Plugg Bounce", "808", ["plugg", "trap"], "factory:808:0", {**B808, "808.decay": 900, "glide": 90, "eq.high": 3}),
 preset("808 - Rage Distortion", "808", ["rage", "distordu"], "factory:808:3", {**B808, "808.decay": 1800, "drive.on": True, "drive.gain": 0.8, "drive.mix": 0.6, "filter": 7000}),
 preset("Synth - Glass Pluck Afro", "Synth", ["pluck", "afrobeat"], "factory:pluck:0", {"amp.attack": 1, "amp.decay": 300, "amp.sustain": 0, "amp.release": 150, "chorus.on": True, "chorus.mix": 0.3, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.18}),
 preset("Synth - Dream Pad Tortue", "Synth", ["pad", "ambient"], "factory:pad:0", {"amp.attack": 1200, "amp.sustain": 0.9, "amp.release": 3000, "sample.loop": True, "chorus.on": True, "chorus.mix": 0.4, "reverb.mix": 0.5, "reverb.size": 0.9, "reverb.decay": 5, "width": 1.6}),
 preset("Synth - Music Box Bell", "Synth", ["bell", "lo-fi"], "factory:bell:0", {"amp.attack": 1, "amp.decay": 1800, "amp.sustain": 0, "amp.release": 900, "pitch": 12, "reverb.mix": 0.35, "filter": 6000}),
 preset("Synth - Sawtooth Lead Kame", "Synth", ["lead", "trap"], "factory:lead:0", {"voice.mode": "mono", "glide": 40, "amp.attack": 2, "amp.sustain": 0.85, "sample.loop": True, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.3, "delay.on": True, "delay.mix": 0.2}),
 preset("FX - Reverse Shell Swell", "FX", ["reverse", "transition"], "factory:impact:0", {"sample.reverse": True, "reverb.mix": 0.4, "reverb.size": 0.8}),
]

# ===== v0.1.2 : +20 presets d'instruments =====
P += [
 preset("Suitcase - Gospel Rhodes Church", "Suitcase", ["rhodes", "gospel"], "factory:ep:0", {**KEYS, "amp.release": 900, "chorus.on": True, "chorus.mix": 0.3, "reverb.mix": 0.35, "reverb.size": 0.7}),
 preset("Suitcase - Bright Stage EP", "Suitcase", ["ep", "pop"], "factory:ep:0", {**KEYS, "eq.high": 4, "eq.mid": 1, "reverb.mix": 0.15}),
 preset("Suitcase - Wurli Phaser Funk", "Suitcase", ["wurlitzer", "funk"], "factory:wurli:0", {**KEYS, "flanger.on": True, "flanger.rate": 0.3, "flanger.mix": 0.35}),
 preset("Suitcase - Clav Wah Kame", "Suitcase", ["clavinet", "funk"], "factory:clav:0", {**KEYS, "amp.decay": 500, "amp.sustain": 0.2, "amp.release": 80, "lfo.rate": 4, "lfo.depth": 0.4, "filter": 2500, "filter.res": 0.5, "reverb.on": False}),
 preset("Piano - Soft Lullaby", "Piano", ["feutré", "doux"], "factory:felt:0", {**KEYS, "amp.attack": 15, "filter": 2200, "reverb.mix": 0.4, "reverb.size": 0.7}),
 preset("Piano - Afro Highlife Keys", "Piano", ["afrobeat", "highlife"], "factory:felt:0", {**KEYS, "eq.high": 2, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.12}),
 preset("Piano - Epic Octave Grand", "Piano", ["cinématique", "épique"], "factory:felt:0", {**KEYS, "pitch": -12, "amp.release": 2500, "reverb.mix": 0.5, "reverb.decay": 5, "width": 1.5}),
 preset("Bass - Motown Thump", "Bass", ["fingered", "soul"], "factory:ksbass:0", {**BASS, "filter": 1200, "amp.decay": 600, "amp.sustain": 0.4}),
 preset("Bass - Slap Pop Bright", "Bass", ["slap"], "factory:ksbass:2", {**BASS, "transient.punch": 10, "transient.attack": 2, "transient.hold": 20, "eq.high": 5, "eq.mid": -4}),
 preset("Bass - Upright Walking", "Bass", ["upright", "jazz"], "factory:ksbass:3", {**BASS, "voice.mode": "poly", "filter": 1400, "amp.decay": 700, "amp.sustain": 0.2, "amp.release": 250}),
 preset("Sub - Drill Pressure Sub", "Sub", ["drill", "dark"], "factory:sub:0", {**SUB, "glide": 140, "drive.on": True, "drive.gain": 0.15, "drive.mix": 0.2}),
 preset("Sub - Pure Sine 30Hz", "Sub", ["clean", "sine"], "factory:sub:1", {**SUB, "filter": 160}),
 preset("808 - Long Cloud Trap", "808", ["long", "trap"], "factory:808:1", {**B808, "808.decay": 3800, "reverb.on": True, "reverb.mix": 0.08}),
 preset("808 - Punchy Drill Short", "808", ["drill", "court"], "factory:808:4", {**B808, "808.decay": 350, "transient.punch": 7}),
 preset("808 - Saturated Jersey", "808", ["jersey", "saturé"], "factory:808:2", {**B808, "808.decay": 700, "drive.on": True, "drive.gain": 0.45, "drive.mix": 0.45}),
 preset("Synth - Afro Log Drum Pluck", "Synth", ["afrobeat", "amapiano", "pluck"], "factory:pluck:0", {"pitch": -12, "amp.attack": 1, "amp.decay": 250, "amp.sustain": 0, "amp.release": 120, "filter": 1800, "filter.res": 0.4}),
 preset("Synth - Warm Analog Pad", "Synth", ["pad", "analog"], "factory:pad:0", {"amp.attack": 400, "amp.sustain": 0.85, "amp.release": 1500, "sample.loop": True, "filter": 3000, "lfo.rate": 0.3, "lfo.depth": 0.15, "reverb.mix": 0.3}),
 preset("Synth - Arp Bell Space", "Synth", ["bell", "ambient"], "factory:bell:0", {"amp.attack": 1, "amp.decay": 2000, "amp.sustain": 0, "amp.release": 1500, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.3, "reverb.mix": 0.4}),
 preset("Synth - Stutter Lead Rhythm", "Synth", ["lead", "stutter"], "factory:lead:0", {"voice.mode": "mono", "amp.sustain": 0.9, "sample.loop": True, "stutter.on": True, "stutter.division": "1/16", "stutter.mix": 0.7}),
 preset("FX - Tape Stop Impact", "FX", ["impact", "transition"], "factory:impact:0", {"pitch": -7, "drive.on": True, "drive.gain": 0.4, "drive.mix": 0.4, "reverb.mix": 0.3}),
]

# ===== v0.1.3 : +20 presets d'instruments =====
P += [
 preset("Suitcase - Dusty Vinyl Rhodes", "Suitcase", ["rhodes", "lo-fi", "boom bap"], "factory:ep:0", {**KEYS, "filter": 2600, "filter.hp": 120, "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.35, "reverb.mix": 0.18}),
 preset("Suitcase - Chorus Dream EP", "Suitcase", ["ep", "rnb", "ambient"], "factory:ep:0", {**KEYS, "chorus.on": True, "chorus.depth": 0.7, "chorus.mix": 0.5, "reverb.mix": 0.3, "width": 1.5}),
 preset("Suitcase - Wurli Soul Ballad", "Suitcase", ["wurlitzer", "soul"], "factory:wurli:0", {**KEYS, "amp.release": 800, "reverb.mix": 0.28}),
 preset("Piano - Pop Ballad Felt", "Piano", ["pop", "ballade"], "factory:felt:0", {**KEYS, "filter": 3500, "eq.high": 2, "reverb.mix": 0.3}),
 preset("Piano - Dark Cinema Low", "Piano", ["cinématique", "sombre"], "factory:felt:0", {**KEYS, "pitch": -24, "amp.release": 3000, "reverb.mix": 0.55, "reverb.decay": 6}),
 preset("Piano - Amapiano Keys", "Piano", ["amapiano", "afro"], "factory:felt:0", {**KEYS, "eq.mid": 2, "chorus.on": True, "chorus.mix": 0.2, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.15}),
 preset("Bass - Afrobeat Groove", "Bass", ["afrobeat", "fingered"], "factory:ksbass:0", {**BASS, "filter": 2000, "transient.punch": 3}),
 preset("Bass - Synth Pluck Bass", "Bass", ["synth", "pop"], "factory:pluck:0", {**BASS, "pitch": -24, "filter": 3000, "amp.decay": 500, "amp.sustain": 0.3}),
 preset("Bass - Fretless Mwah", "Bass", ["fretless"], "factory:ksbass:4", {**BASS, "voice.mode": "legato", "glide": 220, "filter": 1100, "filter.res": 0.4}),
 preset("Sub - Cinematic Rumble", "Sub", ["cinématique"], "factory:sub:0", {**SUB, "pitch": -12, "amp.attack": 400, "amp.release": 2500, "reverb.on": True, "reverb.mix": 0.12}),
 preset("Sub - Grime Square Sub", "Sub", ["grime", "uk"], "factory:sub:3", {**SUB, "drive.on": True, "drive.gain": 0.35, "drive.mix": 0.4, "filter": 900}),
 preset("808 - Detroit Hard Slide", "808", ["detroit", "glide"], "factory:808:2", {**B808, "808.decay": 1500, "glide": 70, "drive.on": True, "drive.gain": 0.5, "drive.mix": 0.45}),
 preset("808 - Sub Clean Long", "808", ["clean", "long"], "factory:808:1", {**B808, "808.decay": 4000}),
 preset("808 - Afro Swing Short", "808", ["afrobeat", "court"], "factory:808:4", {**B808, "voice.mode": "mono", "808.decay": 500, "eq.high": 2}),
 preset("808 - Fuzz Rage Glide", "808", ["rage", "distordu", "glide"], "factory:808:3", {**B808, "808.decay": 2200, "glide": 160, "drive.on": True, "drive.gain": 0.9, "drive.mix": 0.65}),
 preset("Synth - Pluck Island", "Synth", ["pluck", "dancehall"], "factory:pluck:0", {"amp.attack": 1, "amp.decay": 350, "amp.sustain": 0, "amp.release": 200, "pitch": 12, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.2, "reverb.mix": 0.2}),
 preset("Synth - Wide Strings Pad", "Synth", ["pad", "cordes"], "factory:pad:0", {"amp.attack": 700, "amp.sustain": 0.9, "amp.release": 2000, "sample.loop": True, "chorus.on": True, "chorus.mix": 0.45, "width": 1.8, "reverb.mix": 0.35}),
 preset("Synth - Chime Bell Trap", "Synth", ["bell", "trap"], "factory:bell:0", {"amp.attack": 1, "amp.decay": 1500, "amp.sustain": 0, "amp.release": 900, "pitch": 12, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.22}),
 preset("Synth - Square Lead Retro", "Synth", ["lead", "retro"], "factory:lead:0", {"voice.mode": "mono", "glide": 30, "amp.sustain": 0.9, "sample.loop": True, "filter": 5000, "chorus.on": True, "chorus.mix": 0.25}),
 preset("FX - Riser Sweep Long", "FX", ["riser", "transition"], "factory:riser:0", {"filter.hp": 200, "delay.on": True, "delay.mix": 0.25, "reverb.mix": 0.4}),
]

# ===== v0.2.0 : nouvelles sections — cordes, cuivres & saxophones, flûtes, mallets, vraies basses =====
BOW = {"amp.attack": 60, "amp.decay": 500, "amp.sustain": 1, "amp.release": 450, "voice.mode": "poly", "reverb.mix": 0.28, "reverb.size": 0.65}
BLOW = {"amp.attack": 15, "amp.decay": 400, "amp.sustain": 1, "amp.release": 220, "voice.mode": "poly", "reverb.mix": 0.18}
MAL = {"amp.attack": 0, "amp.decay": 4000, "amp.sustain": 1, "amp.release": 1200, "voice.mode": "poly", "reverb.mix": 0.2}
P += [
 # Cordes
 preset("Strings - Lagoon Ensemble", "Strings", ["cordes", "ensemble", "cinématique"], "factory:strings:0", {**BOW, "amp.attack": 250, "width": 1.5}),
 preset("Strings - Dark Cinema Section", "Strings", ["cordes", "sombre", "cinématique"], "factory:strings:1", {**BOW, "amp.attack": 400, "amp.release": 1500, "reverb.mix": 0.45, "reverb.decay": 4.5}),
 preset("Strings - Drill Staccato", "Strings", ["cordes", "drill", "staccato"], "factory:strings:0", {**BOW, "amp.attack": 8, "amp.decay": 180, "amp.sustain": 0, "amp.release": 120, "reverb.mix": 0.2}),
 preset("Strings - Solo Violin Shell", "Strings", ["violon", "solo"], "factory:violin:0", {**BOW, "amp.attack": 90, "voice.mode": "legato", "glide": 60}),
 preset("Strings - Violin Afro Hook", "Strings", ["violon", "afrobeat"], "factory:violin:0", {**BOW, "amp.attack": 40, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.15}),
 preset("Strings - Cello Low Deep", "Strings", ["violoncelle"], "factory:cello:0", {**BOW, "amp.attack": 120, "voice.mode": "legato", "glide": 80}),
 preset("Strings - Pizzicato Pluck", "Strings", ["pizzicato", "cordes"], "factory:pizz:0", {**MAL, "amp.release": 300, "reverb.mix": 0.22}),
 preset("Strings - Trap Orchestra Hit", "Strings", ["cordes", "trap", "épique"], "factory:strings:0", {**BOW, "amp.attack": 5, "amp.decay": 400, "amp.sustain": 0.1, "transient.punch": 6, "reverb.mix": 0.35}),
 # Cuivres & saxophones
 preset("Brass - Kame Section Stabs", "Brass", ["cuivres", "stab", "funk"], "factory:brass:1", {**BLOW, "amp.decay": 260, "amp.sustain": 0.2, "amp.release": 160, "transient.punch": 4}),
 preset("Brass - Warm Horn Section", "Brass", ["cuivres", "soul"], "factory:brass:0", {**BLOW, "amp.attack": 40, "reverb.mix": 0.25}),
 preset("Brass - Trap Epic Brass", "Brass", ["cuivres", "trap", "épique"], "factory:brass:1", {**BLOW, "pitch": -12, "drive.on": True, "drive.gain": 0.25, "drive.mix": 0.3, "reverb.mix": 0.35}),
 preset("Brass - Solo Trumpet", "Brass", ["trompette", "solo", "jazz"], "factory:trumpet:0", {**BLOW, "voice.mode": "legato", "glide": 40}),
 preset("Brass - Mariachi Trumpet", "Brass", ["trompette"], "factory:trumpet:0", {**BLOW, "amp.attack": 5, "transient.punch": 3, "reverb.mix": 0.3}),
 preset("Brass - Alto Sax Smooth", "Brass", ["saxophone", "rnb", "smooth"], "factory:sax:0", {**BLOW, "voice.mode": "legato", "glide": 50, "reverb.mix": 0.25}),
 preset("Brass - Sax Afro Highlife", "Brass", ["saxophone", "afrobeat", "highlife"], "factory:sax:0", {**BLOW, "voice.mode": "mono", "glide": 25, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.12}),
 preset("Brass - Tenor Sax Night", "Brass", ["saxophone", "jazz", "lo-fi"], "factory:sax:0", {**BLOW, "pitch": -5, "voice.mode": "legato", "glide": 60, "filter": 4500, "reverb.mix": 0.3}),
 preset("Brass - Sax Section Funk", "Brass", ["saxophone", "funk", "stab"], "factory:sax:0", {**BLOW, "amp.decay": 250, "amp.sustain": 0.25, "chorus.on": True, "chorus.mix": 0.3}),
 # Flûtes
 preset("Winds - Bamboo Flute", "Winds", ["flûte", "afro", "ambient"], "factory:flute:0", {**BLOW, "voice.mode": "legato", "glide": 45, "reverb.mix": 0.3}),
 preset("Winds - Drill Flute Loop", "Winds", ["flûte", "drill", "trap"], "factory:flute:0", {**BLOW, "voice.mode": "mono", "glide": 30, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.2, "reverb.mix": 0.3}),
 preset("Winds - Airy Flute Pad", "Winds", ["flûte", "pad"], "factory:flute:0", {**BLOW, "amp.attack": 300, "amp.release": 1200, "chorus.on": True, "chorus.mix": 0.35, "reverb.mix": 0.45}),
 preset("Winds - Lo-fi Flute Tape", "Winds", ["flûte", "lo-fi"], "factory:flute:0", {**BLOW, "filter": 3200, "lfo.rate": 0.5, "lfo.depth": 0.1, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
 # Mallets
 preset("Mallets - Kalimba Shell", "Mallets", ["kalimba", "afro"], "factory:kalimba:0", {**MAL, "amp.release": 900}),
 preset("Mallets - Kalimba Dream Delay", "Mallets", ["kalimba", "ambient"], "factory:kalimba:0", {**MAL, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.25, "reverb.mix": 0.35}),
 preset("Mallets - Marimba Wood", "Mallets", ["marimba"], "factory:marimba:0", {**MAL, "amp.release": 500}),
 preset("Mallets - Marimba Afro Pop", "Mallets", ["marimba", "afrobeat", "amapiano"], "factory:marimba:0", {**MAL, "amp.release": 400, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.12}),
 preset("Mallets - Vibraphone Jazz", "Mallets", ["vibraphone", "jazz"], "factory:vibes:0", {**MAL, "amp.release": 1600, "reverb.mix": 0.25}),
 preset("Mallets - Vibraphone Motor", "Mallets", ["vibraphone", "tremolo"], "factory:vibes:1", {**MAL, "amp.release": 1600, "reverb.mix": 0.3}),
 preset("Mallets - Xylophone Bright", "Mallets", ["xylophone"], "factory:xylo:0", {**MAL, "amp.release": 300}),
 preset("Mallets - Glockenspiel Toy", "Mallets", ["glockenspiel", "lo-fi"], "factory:glock:0", {**MAL, "amp.release": 1400, "reverb.mix": 0.3}),
 preset("Mallets - Trap Glock Hook", "Mallets", ["glockenspiel", "trap"], "factory:glock:0", {**MAL, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.22, "reverb.mix": 0.3}),
 # Vraies basses (corde pincée)
 preset("Bass - Studio Finger P-Bass", "Bass", ["fingered", "pop", "soul"], "factory:ksbass:0", {**BASS, "filter": 3500}),
 preset("Bass - Picked Rock Bass", "Bass", ["picked", "rock"], "factory:ksbass:1", {**BASS, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
 preset("Bass - Slap Funk Machine", "Bass", ["slap", "funk"], "factory:ksbass:2", {**BASS, "transient.punch": 4, "eq.mid": -3, "eq.high": 3}),
 preset("Bass - Jazz Upright Club", "Bass", ["upright", "jazz"], "factory:ksbass:3", {**BASS, "voice.mode": "poly", "reverb.on": True, "reverb.mix": 0.12}),
 preset("Bass - Fretless Singing", "Bass", ["fretless", "jazz", "rnb"], "factory:ksbass:4", {**BASS, "voice.mode": "legato", "glide": 180}),
 preset("Bass - Afro Highlife Bass", "Bass", ["afrobeat", "highlife", "fingered"], "factory:ksbass:0", {**BASS, "filter": 2600, "eq.low": 2}),
]

# ===== v0.2.1 : +20 presets d'instruments =====
P += [
 preset("Strings - Afro Violin Riff", "Strings", ["violon", "afrobeat", "amapiano"], "factory:violin:0", {**BOW, "amp.attack": 20, "amp.decay": 300, "amp.sustain": 0.6, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.12}),
 preset("Strings - Lo-fi Tape Strings", "Strings", ["cordes", "lo-fi"], "factory:strings:1", {**BOW, "filter": 2500, "lfo.rate": 0.4, "lfo.depth": 0.12, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
 preset("Strings - Wide Epic Cellos", "Strings", ["violoncelle", "épique", "cinématique"], "factory:cello:0", {**BOW, "amp.attack": 200, "chorus.on": True, "chorus.mix": 0.25, "width": 1.6, "reverb.mix": 0.4}),
 preset("Strings - Pizz Trap Bounce", "Strings", ["pizzicato", "trap"], "factory:pizz:0", {**MAL, "amp.release": 200, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.2}),
 preset("Strings - Tremolo Suspense", "Strings", ["cordes", "suspense", "cinématique"], "factory:strings:1", {**BOW, "stutter.on": True, "stutter.division": "1/32", "stutter.depth": 0.7, "stutter.mix": 0.8, "reverb.mix": 0.4}),
 preset("Brass - Gospel Horns", "Brass", ["cuivres", "gospel", "soul"], "factory:brass:0", {**BLOW, "amp.attack": 30, "reverb.mix": 0.3, "width": 1.3}),
 preset("Brass - Drill Brass Hit", "Brass", ["cuivres", "drill", "stab"], "factory:brass:1", {**BLOW, "pitch": -12, "amp.decay": 350, "amp.sustain": 0.1, "transient.punch": 6, "reverb.mix": 0.3}),
 preset("Brass - Muted Trumpet Lo-fi", "Brass", ["trompette", "lo-fi", "jazz"], "factory:trumpet:0", {**BLOW, "filter": 2200, "filter.res": 0.3, "reverb.mix": 0.25}),
 preset("Brass - Sax RnB Ballad", "Brass", ["saxophone", "rnb", "ballade"], "factory:sax:0", {**BLOW, "amp.attack": 40, "voice.mode": "legato", "glide": 80, "reverb.mix": 0.35, "reverb.size": 0.7}),
 preset("Brass - Baritone Sax Funk", "Brass", ["saxophone", "funk"], "factory:sax:0", {**BLOW, "pitch": -12, "amp.decay": 300, "amp.sustain": 0.4, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
 preset("Winds - Pan Flute Island", "Winds", ["flûte", "dancehall", "ambient"], "factory:flute:0", {**BLOW, "amp.attack": 30, "filter": 4500, "reverb.mix": 0.4, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.15}),
 preset("Winds - Piccolo Bright", "Winds", ["flûte", "piccolo"], "factory:flute:0", {**BLOW, "pitch": 12, "eq.high": 2, "reverb.mix": 0.25}),
 preset("Winds - Low Flute Dark", "Winds", ["flûte", "sombre", "drill"], "factory:flute:0", {**BLOW, "pitch": -12, "filter": 2400, "reverb.mix": 0.35}),
 preset("Mallets - Kalimba Afro Loop", "Mallets", ["kalimba", "afrobeat"], "factory:kalimba:0", {**MAL, "amp.release": 500, "chorus.on": True, "chorus.mix": 0.2}),
 preset("Mallets - Marimba Dancehall", "Mallets", ["marimba", "dancehall"], "factory:marimba:0", {**MAL, "amp.release": 350, "transient.punch": 3, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.1}),
 preset("Mallets - Vibes Neo Soul", "Mallets", ["vibraphone", "neo soul"], "factory:vibes:1", {**MAL, "amp.release": 2000, "chorus.on": True, "chorus.mix": 0.25, "reverb.mix": 0.3}),
 preset("Mallets - Music Box Glock", "Mallets", ["glockenspiel", "boîte à musique"], "factory:glock:0", {**MAL, "pitch": 12, "filter": 7000, "reverb.mix": 0.35}),
 preset("Bass - Slap Afro Funk", "Bass", ["slap", "afrobeat", "funk"], "factory:ksbass:2", {**BASS, "transient.punch": 3, "filter": 6000}),
 preset("Bass - Gospel Finger Deep", "Bass", ["fingered", "gospel"], "factory:ksbass:0", {**BASS, "filter": 1600, "eq.low": 3, "glide": 50}),
 preset("Bass - Upright Lo-fi Loop", "Bass", ["upright", "lo-fi", "boom bap"], "factory:ksbass:3", {**BASS, "voice.mode": "poly", "filter": 1200, "drive.on": True, "drive.gain": 0.2, "drive.mix": 0.25}),
]

# ===== v0.3.0 : catégories Leads et Pads (+20 presets, sons déjà présents dans le projet) =====
LEAD = {"voice.mode": "mono", "glide": 50, "amp.attack": 3, "amp.decay": 600, "amp.sustain": 0.85, "amp.release": 250, "sample.loop": True}
PADS = {"voice.mode": "poly", "amp.attack": 700, "amp.decay": 1500, "amp.sustain": 0.85, "amp.release": 2200, "sample.loop": True, "reverb.mix": 0.4, "reverb.size": 0.75}
P += [
 preset("Leads - Saw Kame Classic", "Leads", ["lead", "saw", "trap"], "factory:lead:0", {**LEAD, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.15}),
 preset("Leads - Detroit Glide Lead", "Leads", ["lead", "glide", "detroit"], "factory:lead:0", {**LEAD, "voice.mode": "legato", "glide": 140, "drive.on": True, "drive.gain": 0.35, "drive.mix": 0.35}),
 preset("Leads - Afro Whistle Lead", "Leads", ["lead", "afrobeat", "flûte"], "factory:flute:0", {**LEAD, "pitch": 12, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.18, "reverb.mix": 0.25}),
 preset("Leads - Sax Topline", "Leads", ["lead", "saxophone", "rnb"], "factory:sax:0", {**LEAD, "voice.mode": "legato", "glide": 70, "reverb.mix": 0.25}),
 preset("Leads - Violin Hook Lead", "Leads", ["lead", "violon", "drill"], "factory:violin:0", {**LEAD, "voice.mode": "legato", "glide": 60, "reverb.mix": 0.3}),
 preset("Leads - Bell Pluck Lead", "Leads", ["lead", "bell", "trap"], "factory:bell:0", {**LEAD, "voice.mode": "poly", "sample.loop": False, "amp.sustain": 0, "amp.decay": 1200, "pitch": 12, "delay.on": True, "delay.mix": 0.2}),
 preset("Leads - Square Retro Chip", "Leads", ["lead", "retro", "8-bit"], "factory:lead:0", {**LEAD, "filter": 6000, "glide": 20, "eq.mid": 2}),
 preset("Leads - Brass Anthem Lead", "Leads", ["lead", "cuivres", "épique"], "factory:brass:1", {**LEAD, "voice.mode": "legato", "glide": 40, "reverb.mix": 0.3}),
 preset("Leads - Stutter Rhythm Lead", "Leads", ["lead", "stutter"], "factory:lead:0", {**LEAD, "stutter.on": True, "stutter.division": "1/16", "stutter.mix": 0.6}),
 preset("Leads - Dark Drill Lead", "Leads", ["lead", "drill", "sombre"], "factory:lead:0", {**LEAD, "pitch": -12, "filter": 2500, "filter.res": 0.35, "reverb.mix": 0.3}),
 preset("Pads - Lagoon Warm Pad", "Pads", ["pad", "chaud"], "factory:pad:0", {**PADS}),
 preset("Pads - Cinematic Strings Pad", "Pads", ["pad", "cordes", "cinématique"], "factory:strings:1", {**PADS, "amp.attack": 900, "width": 1.6}),
 preset("Pads - Airy Flute Choir", "Pads", ["pad", "flûte", "ambient"], "factory:flute:0", {**PADS, "chorus.on": True, "chorus.mix": 0.4, "reverb.mix": 0.5}),
 preset("Pads - Rhodes Dream Pad", "Pads", ["pad", "rhodes", "rnb"], "factory:ep:0", {**PADS, "amp.attack": 400, "chorus.on": True, "chorus.mix": 0.45, "reverb.mix": 0.45}),
 preset("Pads - Brass Swell Pad", "Pads", ["pad", "cuivres"], "factory:brass:0", {**PADS, "amp.attack": 1200, "filter": 3500}),
 preset("Pads - Dark Sub Drone", "Pads", ["pad", "drone", "sombre"], "factory:sub:0", {**PADS, "pitch": 12, "filter": 1200, "lfo.rate": 0.2, "lfo.depth": 0.2}),
 preset("Pads - Wide Chorus Pad", "Pads", ["pad", "large"], "factory:pad:0", {**PADS, "chorus.on": True, "chorus.depth": 0.8, "chorus.mix": 0.5, "width": 1.9}),
 preset("Pads - Lo-fi Tape Pad", "Pads", ["pad", "lo-fi"], "factory:pad:0", {**PADS, "filter": 2200, "drive.on": True, "drive.gain": 0.25, "drive.mix": 0.3, "lfo.rate": 0.35, "lfo.depth": 0.15}),
 preset("Pads - Glass Bell Pad", "Pads", ["pad", "bell", "ambient"], "factory:bell:0", {**PADS, "amp.attack": 600, "amp.sustain": 0.5, "sample.loop": False, "reverb.mix": 0.55, "reverb.decay": 5}),
 preset("Pads - Pulse Chop Pad", "Pads", ["pad", "rythmique"], "factory:pad:0", {**PADS, "amp.attack": 200, "stutter.on": True, "stutter.division": "1/8", "stutter.mix": 0.7}),
]

# ===== V2 (v0.4.0) : bibliothèque étendue =====
CHORD = {"voice.mode": "poly", "amp.attack": 0, "amp.decay": 4000, "amp.sustain": 1, "amp.release": 600, "reverb.mix": 0.18}
ORG = {"voice.mode": "poly", "amp.attack": 4, "amp.decay": 400, "amp.sustain": 1, "amp.release": 90, "reverb.mix": 0.15}
WIND = {"voice.mode": "legato", "glide": 45, "amp.attack": 20, "amp.decay": 400, "amp.sustain": 1, "amp.release": 200, "reverb.mix": 0.2}
BR = {"voice.mode": "legato", "glide": 50, "amp.attack": 15, "amp.decay": 400, "amp.sustain": 1, "amp.release": 220, "reverb.mix": 0.22}
P += [
 # Leads
 preset("Leads - Soft Lead", "Leads", ["lead", "doux", "soft", "mélodie", "melody"], "factory:softlead:0", {**LEAD, "glide": 60, "reverb.mix": 0.25, "delay.on": True, "delay.time": 0.33, "delay.mix": 0.12}),
 preset("Leads - Soft Lead Airy", "Leads", ["lead", "doux", "soft", "air"], "factory:softlead:0", {**LEAD, "filter": 4000, "chorus.on": True, "chorus.mix": 0.3, "reverb.mix": 0.35}),
 preset("Leads - Hard Lead", "Leads", ["lead", "mordant", "hard", "solo", "riff"], "factory:lead:0", {**LEAD, "amp.attack": 1, "drive.on": True, "drive.gain": 0.55, "drive.mix": 0.5, "transient.punch": 4, "eq.mid": 2}),
 preset("Leads - Hard Lead Riff", "Leads", ["lead", "hard", "riff", "rock"], "factory:lead:0", {**LEAD, "voice.mode": "mono", "glide": 15, "drive.on": True, "drive.gain": 0.8, "drive.mix": 0.6, "filter": 9000}),
 # Pads
 preset("Pads - Soft Pad", "Pads", ["pad", "nappe", "doux", "soft", "chaud", "warm"], "factory:softpad:0", {**PADS, "amp.attack": 900, "filter": 3500}),
 preset("Pads - Hard Pad", "Pads", ["pad", "nappe", "hard", "dense", "accords", "chords"], "factory:hardpad:0", {**PADS, "amp.attack": 60, "amp.release": 900, "reverb.mix": 0.25}),
 preset("Pads - Atmospheric Pad", "Pads", ["pad", "nappe", "atmosphérique", "atmospheric", "ambient"], "factory:atmopad:0", {**PADS, "amp.attack": 1500, "amp.release": 3500, "lfo.rate": 0.12, "lfo.depth": 0.3, "chorus.on": True, "chorus.mix": 0.45, "reverb.mix": 0.55, "reverb.decay": 5.5, "width": 1.8}),
 preset("Pads - Atmospheric Night", "Pads", ["pad", "atmosphérique", "sombre", "dark"], "factory:atmopad:0", {**PADS, "pitch": -12, "amp.attack": 2000, "filter": 1600, "lfo.rate": 0.08, "lfo.depth": 0.35, "reverb.mix": 0.6, "reverb.decay": 6}),
 # Chords (instruments joués en accords, avec strum)
 preset("Chords - Harpe Concert", "Chords", ["harpe", "harp", "accords"], "factory:kspluck:0", {**CHORD, "amp.release": 1500, "reverb.mix": 0.3}, group="Harpe"),
 preset("Chords - Harpe Glissando", "Chords", ["harpe", "harp", "arpège", "strum"], "factory:kspluck:0", {**CHORD, "strum": 45, "amp.release": 1800, "reverb.mix": 0.35}, group="Harpe"),
 preset("Chords - Banjo Bluegrass", "Chords", ["banjo", "country", "bluegrass"], "factory:kspluck:1", {**CHORD, "amp.release": 300, "reverb.mix": 0.1}, group="Banjo"),
 preset("Chords - Banjo Strum", "Chords", ["banjo", "strum", "accords"], "factory:kspluck:1", {**CHORD, "strum": 22, "amp.release": 300, "reverb.mix": 0.12}, group="Banjo"),
 preset("Chords - Clavecin Baroque", "Chords", ["clavecin", "harpsichord", "baroque"], "factory:kspluck:2", {**CHORD, "amp.release": 250, "reverb.mix": 0.25}, group="Clavecin"),
 preset("Chords - Clavecin Brillant", "Chords", ["clavecin", "harpsichord"], "factory:kspluck:2", {**CHORD, "amp.release": 250, "eq.high": 3, "chorus.on": True, "chorus.mix": 0.15}, group="Clavecin"),
 preset("Chords - Ukulélé Soprano", "Chords", ["ukulélé", "ukulele", "soprano"], "factory:kspluck:3", {**CHORD, "amp.release": 250, "reverb.mix": 0.15}, group="Ukulélés"),
 preset("Chords - Ukulélé Soprano Strum", "Chords", ["ukulélé", "ukulele", "soprano", "strum"], "factory:kspluck:3", {**CHORD, "strum": 18, "amp.release": 250}, group="Ukulélés"),
 preset("Chords - Ukulélé Ténor", "Chords", ["ukulélé", "ukulele", "ténor", "tenor"], "factory:kspluck:4", {**CHORD, "amp.release": 350, "reverb.mix": 0.15}, group="Ukulélés"),
 preset("Chords - Ukulélé Ténor Strum", "Chords", ["ukulélé", "ukulele", "ténor", "tenor", "strum"], "factory:kspluck:4", {**CHORD, "strum": 25, "amp.release": 350}, group="Ukulélés"),
 # Vents / Bois
 preset("Winds - Flûte à bec", "Winds", ["flûte", "flute", "bec", "recorder"], "factory:recorder:0", {**WIND}, group="Flûtes"),
 preset("Winds - Flûte traversière", "Winds", ["flûte", "flute", "traversière", "concert"], "factory:flute:0", {**WIND, "reverb.mix": 0.25}, group="Flûtes"),
 preset("Winds - Flûte de Pan", "Winds", ["flûte", "flute", "pan", "panflute"], "factory:panflute:0", {**WIND, "reverb.mix": 0.3}, group="Flûtes"),
 preset("Winds - Basson", "Winds", ["basson", "bassoon", "anche", "reed", "bois"], "factory:bassoon:0", {**WIND}, group="Bois à anche"),
 preset("Winds - Clarinette", "Winds", ["clarinette", "clarinet", "anche", "reed", "bois"], "factory:clarinet:0", {**WIND}, group="Bois à anche"),
 preset("Winds - Saxophone Alto", "Winds", ["saxophone", "sax", "alto", "anche", "reed"], "factory:sax:0", {**WIND, "glide": 50}, group="Bois à anche"),
 preset("Winds - Saxophone Ténor", "Winds", ["saxophone", "sax", "ténor", "tenor", "anche"], "factory:sax:1", {**WIND, "glide": 60}, group="Bois à anche"),
 preset("Winds - Saxophone Baryton", "Winds", ["saxophone", "sax", "baryton", "baritone", "anche"], "factory:sax:2", {**WIND, "glide": 60}, group="Bois à anche"),
 preset("Winds - Accordéon Musette", "Winds", ["accordéon", "accordion", "musette", "anche libre"], "factory:accordion:0", {**WIND, "voice.mode": "poly", "amp.attack": 30}, group="Anches libres"),
 preset("Winds - Harmonica Blues", "Winds", ["harmonica", "blues", "anche libre"], "factory:harmonica:0", {**WIND, "glide": 35, "drive.on": True, "drive.gain": 0.15, "drive.mix": 0.2}, group="Anches libres"),
 preset("Winds - Rhombus", "Winds", ["rhombe", "rhombus", "bullroarer", "tournoyant", "ambiance"], "factory:rhombus:0", {"voice.mode": "mono", "amp.attack": 400, "amp.sustain": 1, "amp.release": 1200, "reverb.mix": 0.35}, group="Autres vents"),
 # Cuivres / Brass
 preset("Brass - Trompette ouverte", "Brass", ["trompette", "trumpet", "ouverte", "cuivres"], "factory:trumpet:0", {**BR}, group="Trompettes"),
 preset("Brass - Trompette sourdine", "Brass", ["trompette", "trumpet", "sourdine", "mute", "harmon", "cuivres"], "factory:mutedtpt:0", {**BR, "reverb.mix": 0.25}, group="Trompettes"),
 preset("Brass - Cornet", "Brass", ["cornet", "cuivres"], "factory:cornet:0", {**BR}, group="Trompettes"),
 preset("Brass - Bugle", "Brass", ["bugle", "flugelhorn", "cuivres"], "factory:flugel:0", {**BR, "reverb.mix": 0.28}, group="Cors & bugles"),
 preset("Brass - Cor", "Brass", ["cor", "horn", "french horn", "cuivres"], "factory:horn:0", {**BR, "amp.attack": 40, "reverb.mix": 0.3}, group="Cors & bugles"),
 preset("Brass - Trombone", "Brass", ["trombone", "cuivres"], "factory:trombone:0", {**BR, "glide": 90}, group="Trombones & tubas"),
 preset("Brass - Euphonium", "Brass", ["euphonium", "cuivres"], "factory:euphonium:0", {**BR}, group="Trombones & tubas"),
 preset("Brass - Tuba", "Brass", ["tuba", "cuivres", "basse"], "factory:tuba:0", {**BR, "amp.attack": 30}, group="Trombones & tubas"),
 # Orgues / Organ
 preset("Organ - Hammond Rock", "Organ", ["orgue", "organ", "hammond", "rock", "leslie"], "factory:hammond:0", {**ORG, "rotary.on": True, "rotary.speed": "fast", "drive.on": True, "drive.gain": 0.3, "drive.mix": 0.35}, group="Hammond"),
 preset("Organ - Hammond Gospel", "Organ", ["orgue", "organ", "hammond", "gospel", "leslie"], "factory:hammond:1", {**ORG, "rotary.on": True, "rotary.speed": "slow", "reverb.mix": 0.22}, group="Hammond"),
 preset("Organ - Hammond Jazz Perc", "Organ", ["orgue", "organ", "hammond", "jazz", "percussion"], "factory:hammond:2", {**ORG, "rotary.on": True, "rotary.speed": "slow", "rotary.mix": 0.7}, group="Hammond"),
 preset("Organ - Orgue à tuyaux Plein-jeu", "Organ", ["orgue", "organ", "tuyaux", "pipe", "église", "church"], "factory:pipe:0", {**ORG, "amp.attack": 60, "amp.release": 900, "reverb.mix": 0.55, "reverb.size": 0.95, "reverb.decay": 6}, group="Orgue à tuyaux"),
 preset("Organ - Orgue à tuyaux Bourdons", "Organ", ["orgue", "organ", "tuyaux", "pipe", "doux"], "factory:pipe:1", {**ORG, "amp.attack": 50, "amp.release": 800, "reverb.mix": 0.5, "reverb.size": 0.9, "reverb.decay": 5}, group="Orgue à tuyaux"),
 preset("Organ - Orgue transistor Sixties", "Organ", ["orgue", "organ", "transistor", "farfisa", "sixties"], "factory:transistor:0", {**ORG, "reverb.mix": 0.18}, group="Orgue transistor"),
 preset("Organ - Orgue transistor Vibrato", "Organ", ["orgue", "organ", "transistor", "vibrato"], "factory:transistor:1", {**ORG, "chorus.on": True, "chorus.mix": 0.2}, group="Orgue transistor"),
 # Percussions mélodiques / Mallets
 preset("Mallets - Xylophone Concert", "Mallets", ["xylophone", "bois", "percussions mélodiques"], "factory:xylo:0", {**MAL, "amp.release": 200, "reverb.mix": 0.15}, group="Xylophone"),
 preset("Mallets - Vibraphone Classique", "Mallets", ["vibraphone", "vibes", "métal", "percussions mélodiques"], "factory:vibes:0", {**MAL, "amp.release": 2500, "reverb.mix": 0.25}, group="Vibraphone"),
]

# Sous-familles des presets existants (noms inchangés)
_GROUPS = {"flute": ("Winds", "Flûtes"), "sax": ("Brass", "Saxophones"), "trumpet": ("Brass", "Trompettes"), "brass": ("Brass", "Sections"),
           "xylo": ("Mallets", "Xylophone"), "vibes": ("Mallets", "Vibraphone"), "marimba": ("Mallets", "Marimba"),
           "kalimba": ("Mallets", "Kalimba"), "glock": ("Mallets", "Glockenspiel")}
for _p in P:
    _k = _p["sound"]["source"].split(":")[1] if _p["sound"]["source"].startswith("factory:") else ""
    if "group" not in _p and _k in _GROUPS and _p["category"] == _GROUPS[_k][0]:
        _p["group"] = _GROUPS[_k][1]

# Les pads et leads synthé existants rejoignent leurs nouvelles catégories (noms inchangés : anciens projets OK)
for _p in P:
    _kind = _p["sound"]["source"].split(":")[1] if _p["sound"]["source"].startswith("factory:") else ""
    if _p["category"] == "Synth" and _kind == "pad": _p["category"] = "Pads"
    if _p["category"] == "Synth" and _kind == "lead": _p["category"] = "Leads"

# --- v0.6.0 : 20 presets « Reverb » (nouvelle molette macro.reverb)
P += [
 preset("Suitcase - Rhodes Cathedral", "Suitcase", ["ep", "rhodes", "reverb", "cathédrale"], "factory:ep:0", {**KEYS, "macro.reverb": 0.75, "chorus.on": True, "chorus.mix": 0.25}),
 preset("Suitcase - Wurli Hall", "Suitcase", ["wurli", "reverb", "hall"], "factory:wurli:0", {**KEYS, "macro.reverb": 0.55, "filter": 5200}),
 preset("Piano - Felt Night Hall", "Piano", ["felt", "piano", "reverb", "nuit"], "factory:felt:0", {**KEYS, "macro.reverb": 0.7, "filter": 4200, "amp.release": 900}),
 preset("Mallets - Kalimba Cave", "Mallets", ["kalimba", "reverb", "grotte"], "factory:kalimba:0", {"amp.release": 700, "macro.reverb": 0.8, "delay.on": True, "delay.mix": 0.12}),
 preset("Mallets - Vibes Lounge Hall", "Mallets", ["vibraphone", "vibes", "reverb", "lounge"], "factory:vibes:0", {"amp.release": 900, "macro.reverb": 0.5, "chorus.on": True, "chorus.mix": 0.2}),
 preset("Mallets - Glock Étoiles", "Mallets", ["glockenspiel", "reverb", "étoiles", "dream"], "factory:glock:0", {"amp.release": 1200, "macro.reverb": 0.85, "delay.on": True, "delay.mix": 0.18}),
 preset("Pads - Soft Pad Cathedral", "Pads", ["pad", "reverb", "cathédrale", "ambient"], "factory:softpad:0", {"amp.attack": 900, "amp.release": 3000, "amp.sustain": 1, "macro.reverb": 0.9}),
 preset("Leads - Soft Lead Hall", "Leads", ["lead", "reverb", "hall"], "factory:softlead:0", {"voice.mode": "legato", "glide": 60, "amp.release": 400, "macro.reverb": 0.55, "delay.on": True, "delay.mix": 0.15}),
 preset("Strings - Cordes Grand Hall", "Strings", ["cordes", "strings", "reverb", "hall"], "factory:strings:0", {"amp.attack": 220, "amp.release": 1400, "amp.sustain": 1, "macro.reverb": 0.65}),
 preset("Brass - Trompette Église", "Brass", ["trompette", "trumpet", "reverb", "église"], "factory:trumpet:0", {"amp.attack": 25, "amp.release": 350, "amp.sustain": 1, "macro.reverb": 0.6}, group="Trompettes"),
]
_V6 = [("Piano - Grand Italien", "Piano - Grand Italien Cathédrale", 0.8), ("Piano - Grand Japonais", "Piano - Grand Japonais Hall", 0.55),
       ("Piano - Full Grand", "Piano - Full Grand Ambient Hall", 0.7), ("Suitcase - Tine Rhodes", "Suitcase - Tine Rhodes Hall", 0.6),
       ("Suitcase - FM Piano 80s", "Suitcase - FM Piano 80s Dream", 0.75), ("Brass - Section Studio", "Brass - Section Studio Hall", 0.5),
       ("Mallets - Glockenspiel Cristal", "Mallets - Glockenspiel Cristal Cave", 0.85), ("Chords - Guitare Électrique Crunch", "Chords - Guitare Crunch Spring", 0.45),
       ("Leads - Squarish", "Leads - Squarish Space", 0.6), ("Bass - Piano Bass", "Bass - Piano Bass Room", 0.25)]
_SP = os.path.join(os.path.dirname(__file__), "sample_presets.json")
if os.path.exists(_SP):
    with open(_SP, encoding="utf-8") as _f:
        _byname = {q["name"]: q for q in json.load(_f)}
    for src, nm, rv in _V6:
        q = _byname[src]
        P.append({**q, "name": nm, "tags": q["tags"] + ["reverb"], "params": {**q["params"], "macro.reverb": rv}})

# v0.5.0 : instruments à base d'échantillons (one-shots + soundfonts) — fabriqués par tools/build_sample_library.py
_SAMPLES = os.path.join(os.path.dirname(__file__), "sample_presets.json")
if os.path.exists(_SAMPLES):
    with open(_SAMPLES, encoding="utf-8") as _f:
        P += json.load(_f)
# son de remplacement pour l'aperçu en ligne (le navigateur ne charge pas les échantillons)
PREVIEW = {"Piano": "felt", "Suitcase": "ep", "Organ": "hammond", "Bass": "fbass", "808": "808", "Sub": "sub", "Strings": "strings",
           "Brass": "brass", "Winds": "flute", "Chords": "kspluck", "Synth": "pluck", "Leads": "lead", "Mallets": "marimba", "Pads": "pad"}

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
        UI = []
        for p in P:
            q = dict(p); q["sound"] = {k: v for k, v in p["sound"].items() if k != "zones"}
            if not q["sound"]["source"].startswith("factory"):
                q["sound"]["source"] = "factory:" + PREVIEW.get(p["category"], "ep") + ":0"; q["sample"] = True
            UI.append(q)
        f.write("window.TG_FACTORY=" + json.dumps(UI, ensure_ascii=False) + ";\n")
    print(len(P), "presets")
