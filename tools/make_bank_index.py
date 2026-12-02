"""Build Bank/bank.json (NexGen's sound index) from the cleaned bank's manifest.json.

Usage:  python make_bank_index.py <path to NexGen_Bank/manifest.json> <output bank.json>
"""
import json, sys

CATEGORY_ORDER = ["Bells", "Keys", "Organs", "Mallets", "Plucks", "Guitars", "Strings", "Brass", "Winds",
                  "Flutes", "Pads", "Bass", "Flute Runs", "Arps", "Brass Accents", "Flute Accents",
                  "Guitar Accents", "Wind Accents", "String Phrases", "Perc & Foley"]
PACK1_CATEGORY = {"Ambience": "Pads", "Percussive": "Perc & Foley", "Foley": "Perc & Foley"}


def main(manifest_path, out_path):
    manifest = json.load(open(manifest_path))
    sounds = []
    for e in manifest:
        pack2 = e.get("pack") == 2
        if pack2:
            category = e["group"] if e["role"] == "phrase" else e["folder"]
            source = "Jay Cactus pack" if "/" in e["src"] else "Pack 2 (loose file)"
        else:
            category = PACK1_CATEGORY.get(e["folder"], e["folder"])
            source = "Your bank"
        keytrack = e["role"] in ("instrument", "pad")
        sounds.append({
            "id": e["out"][:-4],
            "name": e["name"],
            "category": category,
            "role": e["role"],
            "root": e["root_midi"] if e.get("root_midi") is not None else 60,
            "tune": -e.get("cents", 0) if e.get("root") else 0,
            "keytrack": keytrack,
            "source": source,
        })
    order = {c: i for i, c in enumerate(CATEGORY_ORDER)}
    sounds.sort(key=lambda s: (order.get(s["category"], 99), s["name"].lower()))
    json.dump({"version": 1, "sounds": sounds}, open(out_path, "w"), indent=1)
    print(f"{len(sounds)} sounds -> {out_path}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
