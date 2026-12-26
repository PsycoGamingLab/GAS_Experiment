"""Builds the page that plays the tank's vanish and appear effects one after the other (Italian).

Usage: python Tools/VfxLab/build_sequence.py
"""
import json

from build_vfx import CORE_PATH, PREVIEW_DIR, PROJECT_ROOT, validate, with_defaults

TEMPLATE_PATH = CORE_PATH.with_name("sequence_template.html")
SPEC_DIR = PROJECT_ROOT / "SourceArt" / "VFX"


def load(name):
    spec = json.loads((SPEC_DIR / f"{name}.vfx.json").read_text(encoding="utf-8"))
    problems = validate(spec)
    if problems:
        raise SystemExit(f"{name}: " + "; ".join(problems))
    return with_defaults(spec)


page = TEMPLATE_PATH.read_text(encoding="utf-8").replace("/*__CORE__*/", CORE_PATH.read_text(encoding="utf-8"))
effects = [load("NS_TankVanish"), load("NS_TankAppear")]
page = page.replace("/*__EFFECTS__*/null", json.dumps(effects).replace("<", "\\u003c"))
PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
output = PREVIEW_DIR / "tank_vanish_appear.html"
output.write_text(page, encoding="utf-8")
print(f"Page: {output}")
