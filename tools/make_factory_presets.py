"""Generate NexGen's factory presets (Presets/Factory/*.json).

Usage:  python make_factory_presets.py <bank.json> <output folder>
Each preset = up to two layers (sound id + optional keytrack override) + parameter values.
Only parameters that differ from the defaults need to be listed.
"""
import json, os, sys

# (code, name, category, layerA, layerB, params)
# A layer is "SOUND_ID" or ("SOUND_ID", keytrack_bool)
P = []
def add(code, name, cat, a, b=None, **params):
    if cat == "Bass":
        params.setdefault("master", 3.0)   # single-note 808s/bass sit louder
    P.append((code, name, cat, a, b, params))

# ---------------- BANK A: dark trap melodics
add("A-11", "HAUNTED BELL", "Bells", "BELL_Lucky_C4", "AMB_Dark_C4",
    bOn=True, bLevel=0.35, bAttack=600, aRelease=1200, bRelease=2000, mMode="ROM", mAmount=0.6,
    fCutoff=7000, darkness=0.25, reverbMix=0.35, reverbSize=0.75, delayMix=0.15, delayTime="1/8 D")
add("A-12", "OPIATE MUSIC BOX", "Bells", "BELL_Toy_C5", "AMB_Opiate_C3",
    bOn=True, bLevel=0.3, bAttack=900, bRelease=2500, mMode="Dust", mAmount=0.5, crate=0.35, reverbMix=0.3)
add("A-13", "NIGHTMARE CHIMES", "Bells", "BELL_Chimes_C6", "AMB_Nightmares_C2",
    bOn=True, bLevel=0.4, bTune=-12, bAttack=1200, bRelease=3000, darkness=0.3, reverbMix=0.45, reverbSize=0.9)
add("A-14", "SLIME KEYS", "Keys", "KEYS_Slime_C4", None,
    mMode="ROM", mAmount=0.5, chorusMix=0.3, reverbMix=0.2)
add("A-15", "NIGHTMARE PIANO", "Keys", "KEYS_Nightmare_C3", "STR_Cellowwww_C3",
    bOn=True, bLevel=0.3, bAttack=400, darkness=0.45, reverbMix=0.4, reverbSize=0.8)
add("A-16", "CREEPY FLUTE", "Flutes", "FLUTE_Creepy_C4", None,
    mMode="Cold", mAmount=0.6, reverbMix=0.3, delayMix=0.2, delayTime="1/4 D")
add("A-17", "DRILL FLUTE LEAD", "Flutes", "FLUTE_BadTingFromMars_C5", None,
    playMode="Legato", glide=70, mMode="Cold", mAmount=0.7, reverbMix=0.25, delayMix=0.18)
add("A-18", "TRIBE FLUTE", "Flutes", "FLUTE_Tribe_C6", "AMB_Tribe_G1",
    bOn=True, bLevel=0.25, bAttack=1500, mMode="ROM", mAmount=0.5, reverbMix=0.3)
add("A-21", "GRANDMA'S GUITAR", "Guitars", "GTR_Grandma_C4", None,
    mMode="Dust", mAmount=0.6, crate=0.5, reverbMix=0.15)
add("A-22", "SITAR GHOST", "Guitars", "GTR_Sitarizard_C4", "AMB_Fallen_C3",
    bOn=True, bLevel=0.3, bAttack=800, darkness=0.3, reverbMix=0.35)
add("A-23", "RENAISSANCE PLUCK", "Guitars", "GTR_Renaissance_C4", "PLUCK_Celestial_C6",
    bOn=True, bLevel=0.3, mMode="ROM", mAmount=0.4, delayMix=0.2, delayTime="1/8 D")
add("A-24", "NYLON SHIFT", "Guitars", "GTR_RoomNylonShift_C4", None, mMode="Cold", mAmount=0.5, reverbMix=0.25)
add("A-25", "DUSTY RHODES", "Keys", "KEYS_ElectricTape_C4", None,
    mMode="Dust", mAmount=0.7, crate=0.55, chorusMix=0.2, reverbMix=0.15)
add("A-26", "AUNTIE'S RECORDS", "Keys", "KEYS_AuntiesRecordShop_C4", None,
    mMode="Dust", mAmount=0.8, crate=0.7, fCutoff=6000)
add("A-27", "FELT DREAMS", "Keys", "KEYS_Felt_C4", "PAD_Willow_C4",
    bOn=True, bLevel=0.35, bAttack=700, mMode="ROM", mAmount=0.4, reverbMix=0.35)
add("A-28", "IT FOLLOWS", "Keys", "KEYS_ItFollows_C4", "AMB_Rigour_C3",
    bOn=True, bLevel=0.35, bAttack=1000, darkness=0.5, slowdown=0.0, reverbMix=0.4, reverbSize=0.85)

# ---------------- A-3x: 808s and bass
add("A-31", "808 CLEAN SLIDE", "Bass", "BASS_DirtyButClean_C2", None,
    playMode="Legato", glide=90, aRelease=120, mMode="Off", reverbMix=0.0, velSens=0.2)
add("A-32", "808 TRAGEDY", "Bass", "BASS_Tragedy_C2", None,
    playMode="Legato", glide=60, aRelease=120, drive=0.35, mMode="Off", reverbMix=0.0, velSens=0.2)
add("A-33", "808 VHS BADBOY", "Bass", "BASS_VhsBadboy_C2", None,
    playMode="Mono", glide=40, aRelease=120, mMode="Dust", mAmount=0.35, reverbMix=0.0, velSens=0.2)
add("A-34", "SCREAM BASS", "Bass", "BASS_Scream_C3", None,
    playMode="Legato", glide=50, aRelease=100, drive=0.5, mMode="Off", reverbMix=0.0)
add("A-35", "BOOM BAP UPRIGHT", "Bass", "BASS_LowBassC_C2", None,
    aRelease=150, mMode="Dust", mAmount=0.5, crate=0.3, reverbMix=0.0)
add("A-36", "BASS GUITAR GRIME", "Bass", "BASS_BassGuitarF_Fs1", None,
    playMode="Mono", aRelease=100, mMode="Dust", mAmount=0.4, reverbMix=0.0)
add("A-37", "KANYETHON", "Bass", "BASS_Kanyethon_C2", None,
    playMode="Mono", glide=30, aRelease=120, mMode="ROM", mAmount=0.3, reverbMix=0.0)
add("A-38", "PROPER FUZZ 808", "Bass", "BASS_ProperFuzz_C2", None,
    playMode="Legato", glide=55, aRelease=120, drive=0.3, mMode="Off", reverbMix=0.0)

# ---------------- A-4x: strings, organs, brass
add("A-41", "THEATRE OF PAIN", "Organs", "ORGAN_Theatre_C3", "STR_Clouds_C4",
    bOn=True, bLevel=0.45, bAttack=500, darkness=0.3, reverbMix=0.5, reverbSize=0.85)
add("A-42", "GOSPEL REGRETS", "Organs", "ORGAN_Regrets_C3", None, mMode="ROM", mAmount=0.5, chorusMix=0.3, reverbMix=0.25)
add("A-43", "CELLO OF DOOM", "Strings", "STR_Cellowwww_C3", "AMB_Nightmares_C2",
    bOn=True, bLevel=0.35, bAttack=1500, darkness=0.4, reverbMix=0.45, reverbSize=0.8)
add("A-44", "SHALLOW VIOLIN", "Strings", "STR_ShallowViolin_C6", None,
    mMode="Cold", mAmount=0.6, delayMix=0.25, delayTime="1/4 D", reverbMix=0.3)
add("A-45", "DRILL STRINGS", "Strings", "STR_Waspy_C4", "STR_SnappedViolaHearts_C5",
    bOn=True, bLevel=0.35, mMode="Cold", mAmount=0.7, reverbMix=0.25)
add("A-46", "BRASS FROM HELL", "Brass", "BRASS_Loner_C4", "BRASS_SleepyTape_C4",
    bOn=True, bLevel=0.5, bTune=-12, darkness=0.2, drive=0.3, reverbMix=0.3)
add("A-47", "MELLOTRON MOURNING", "Brass", "BRASS_MellotronTpt_C4", None, mMode="ROM", mAmount=0.6, crate=0.3, reverbMix=0.3)
add("A-48", "HALLWAY CLARINET", "Winds", "WIND_HallwayClarinet_C6", "PAD_JustAJuno_C4",
    bOn=True, bLevel=0.3, bAttack=600, mMode="Dust", mAmount=0.3, reverbMix=0.3)

# ---------------- BANK B: mallets, pads, loops, stabs
add("B-11", "MALLET MEMORY", "Mallets", "MALLET_MemoryMan_C4", "BELL_Soft_C4",
    bOn=True, bLevel=0.35, mMode="ROM", mAmount=0.5, delayMix=0.15, reverbMix=0.25)
add("B-12", "SO TAPED", "Mallets", "MALLET_SoTaped_C6", None, mMode="Dust", mAmount=0.5, crate=0.4, reverbMix=0.2)
add("B-13", "JUNO STACK", "Pads", "PAD_JustAJuno_C4", "PAD_Esther_C5",
    bOn=True, bLevel=0.4, aAttack=300, bAttack=600, aRelease=1500, bRelease=2000, mMode="ROM", chorusMix=0.4, reverbMix=0.35)
add("B-14", "WHAT'S LOST", "Pads", "PAD_WhatsLostIs2Lost_C4", "AMB_Peace_C4",
    bOn=True, bLevel=0.35, aAttack=400, bAttack=1200, aRelease=2000, bRelease=3000, mMode="Cold", reverbMix=0.5)
add("B-15", "GHOST ARP 154", "Arps", "ARP_Ghost", None, mMode="Cold", mAmount=0.5, reverbMix=0.15, velSens=0.2)
add("B-16", "PARANOID ARP 154", "Arps", "ARP_Paranoid", None, mMode="ROM", mAmount=0.4, darkness=0.2, velSens=0.2)
add("B-17", "FLUTE RUN 7", "Flute Runs", "FLRUN_Flute7", None, mMode="Cold", mAmount=0.5, reverbMix=0.25)
add("B-18", "RAGE STAB", "Brass Accents", ("BRASSFX_StabRage", True), None,
    aRelease=200, drive=0.25, reverbMix=0.25, velSens=0.3)


def layer_obj(layer):
    if layer is None:
        return {"sound": ""}
    if isinstance(layer, tuple):
        return {"sound": layer[0], "keytrack": layer[1]}
    return {"sound": layer}


def main(bank_path, out_dir):
    ids = {s["id"] for s in json.load(open(bank_path))["sounds"]}
    os.makedirs(out_dir, exist_ok=True)
    for f in os.listdir(out_dir):
        if f.endswith(".json"):
            os.remove(os.path.join(out_dir, f))
    for code, name, cat, a, b, params in P:
        for layer in (a, b):
            if layer is not None:
                sid = layer[0] if isinstance(layer, tuple) else layer
                assert sid in ids, f"{code} {name}: unknown sound {sid}"
        bank, slot = code.split("-")
        doc = {"name": name, "bank": bank, "slot": slot, "category": cat,
               "layers": [layer_obj(a), layer_obj(b)], "params": params}
        fname = f"{bank}{slot}_{''.join(c if c.isalnum() else '_' for c in name)}.json"
        json.dump(doc, open(os.path.join(out_dir, fname), "w"), indent=1)
    print(f"{len(P)} presets -> {out_dir}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
