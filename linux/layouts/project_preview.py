"""Research-only projection, not a full FUTO layout interpreter.
Unimplemented key actions are represented explicitly, never silently remapped.
Original definition remains intact in the import artifact.
"""
import json
import sys

TEMPLATES = {"$shift": "⇧", "$delete": "⌫", "$space": "Space",
             "$enter": "↵", "$symbols": "123", "$action": "⋯"}
def key(value):
    if isinstance(value, str):
        if value.startswith("$"):
            return {"label": TEMPLATES.get(value, value), "action": value,
                    "text": "", "more": [], "enabled": value in ("$shift", "$delete", "$space")}
        if not value or "|" in value or len(value) > 16:
            return unsupported(value)
        return {"label": value, "text": value, "action": "",
                "more": [], "enabled": True}
    if isinstance(value, list) and value:
        base = key(value[0])
        base["more"] = [key(v) for v in value[1:]]
        return base
    if isinstance(value, dict):
        if value.get("type") == "case" and "normal" in value:
            base = key(value["normal"])
            shifted = value.get("shifted", value.get("shiftedManually"))
            if shifted is not None:
                base["shifted"] = key(shifted)
            return base
        if value.get("type") == "base" and "spec" in value:
            base = key(value["spec"])
            if "code" in value or "outputText" in value:
                return unsupported(value)
            more = value.get("moreKeys", [])
            if isinstance(more, list):
                base["more"] = [key(v) for v in more]
            elif more:
                base["moreUnresolved"] = more
            return base
    return unsupported(value)

def unsupported(value):
    return {"label": "?", "text": "", "action": "unsupported",
            "enabled": False, "more": [], "source": value}

def project(imported):
    result = {}
    for locale, layout in imported["layouts"].items():
        rows = []
        for row in layout["definition"]["rows"]:
            kinds = [k for k in ("letters", "numbers", "bottom") if k in row]
            if len(kinds) != 1:
                raise ValueError("unsupported row structure")
            kind = kinds[0]
            values = row[kind]
            if isinstance(values, str):
                values = values.split()
            if not isinstance(values, list) or not 1 <= len(values) <= 40:
                raise ValueError("unsupported row size")
            rows.append({"kind": kind, "keys": [key(v) for v in values]})
        # LayoutSpec: add shift/delete to last letter row only when
        # neither explicit shift/delete nor explicit bottom row exists.
        if not any(r["kind"] == "bottom" for r in rows):
            letters = [r for r in rows if r["kind"] == "letters"]
            if letters and not any(k["action"] in ("$shift", "$delete")
                                   for r in letters for k in r["keys"]):
                letters[-1]["keys"].insert(0, key("$shift"))
                letters[-1]["keys"].append(key("$delete"))
            # Only a partial preview bottom row; symbols and enter remain
            # disabled until their real semantics are implemented.
            rows.append({"kind": "bottom", "keys": [key(v) for v in
                         ("$symbols", "$space", "$enter")]})
        result[locale] = {"id": layout["id"], "name": layout["definition"]["name"],
                          "sha256": layout["sha256"], "rows": rows}
    return result

if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as source:
        print(json.dumps(project(json.load(source)), ensure_ascii=False, allow_nan=False))
