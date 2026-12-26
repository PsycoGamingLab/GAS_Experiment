"""Turns a VFX spec into a browser preview and an Unreal editor job.

Usage: python Tools/VfxLab/build_vfx.py SourceArt/VFX/<name>.vfx.json [more specs...]
Test the jobs it writes with check_job.py before applying them.
Rules and spec format: docs/agent-rules/vfx.md
"""
import json
import re
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[2]
TEMPLATE_PATH = Path(__file__).with_name("preview_template.html")
CORE_PATH = Path(__file__).with_name("preview_core.js")
EASINGS = ("linear", "easeIn", "easeOut", "easeInOut")
PREVIEW_DIR = PROJECT_ROOT / "Saved" / "VfxLab"
JOB_DIR = PROJECT_ROOT / "Saved" / "EditorJobs" / "pending"

EMITTER_UPDATE, SPAWN, UPDATE = "EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript"
FLOAT = "/Script/Niagara.NiagaraFloat"
INTEGER = "/Script/Niagara.NiagaraInt32"
VECTOR2 = "/Script/CoreUObject.Vector2f"
VECTOR3 = "/Script/CoreUObject.Vector3f"
COLOR = "/Script/CoreUObject.LinearColor"
RAW_TYPES = {"float": FLOAT, "int": INTEGER, "vector2": VECTOR2, "vector3": VECTOR3, "color": COLOR}

# What each supported engine template understands, with the template's own defaults
# (drag and burst speed defaults are approximations: Niagara randomizes them).
TEMPLATES = {
    "DirectionalBurst": {
        "spawnCount": 20, "lifetime": [0.8, 1.75], "speed": [200, 600], "color": [1, 1, 1, 1],
        "spriteSize": [[2, 6], [3, 14]], "coneAxis": [0.9, 0, 0.4], "coneAngle": 50,
        "gravity": [0, 0, -980], "drag": 1.0,
    },
    "Fountain": {
        "spawnRate": 90, "lifetime": [1.4, 1.75], "speed": [200, 400], "color": [1, 1, 1, 1],
        "spriteSize": [6, 12], "coneAxis": [0, 0, 1], "coneAngle": 32,
        "gravity": [0, 0, -980], "drag": 0.25, "sphereRadius": 8,
    },
}
VECTOR_LENGTHS = {"color": 4, "coneAxis": 3, "gravity": 3, "lifetime": 2, "speed": 2, "spriteSize": 2}


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def validate(spec):
    """Returns a list of problems; an empty list means the spec is usable."""
    problems = []
    if not re.fullmatch(r"NS_\w+", str(spec.get("name", ""))):
        problems.append("name must look like NS_Something")
    if not re.fullmatch(r"/Game(/\w+)+", str(spec.get("folder", ""))):
        problems.append("folder must look like /Game/Some/Folder")
    tank = (spec.get("preview") or {}).get("tank")
    if tank is not None:
        keys = tank.get("scaleKeys") or []
        if not keys or not all(len(key) in (3, 4) and all(map(is_number, key[:3]))
                               and (len(key) == 3 or key[3] in EASINGS) for key in keys):
            problems.append(f"preview.tank.scaleKeys entries are [time, scaleXY, scaleZ, easing ({', '.join(EASINGS)})]")
        elif any(later[0] <= earlier[0] for earlier, later in zip(keys, keys[1:])):
            problems.append("preview.tank.scaleKeys times must increase")
        if not all(is_number(tank.get(key, 0)) for key in ("particleStart", "originHeight")):
            problems.append("preview.tank.particleStart and originHeight must be numbers")
    emitters = spec.get("emitters") or []
    if not emitters:
        problems.append("at least one emitter is required")
    names = [emitter.get("name") for emitter in emitters]
    if len(set(names)) != len(names):
        problems.append("emitter names must be unique")
    for emitter in emitters:
        label = emitter.get("name")
        if not re.fullmatch(r"\w+", str(label or "")) or label == "Minimal":
            problems.append(f"invalid emitter name: {label!r}")
        defaults = TEMPLATES.get(emitter.get("template"))
        if defaults is None:
            problems.append(f"{label}: template must be one of {', '.join(TEMPLATES)}")
            continue
        for key, value in emitter.items():
            if key in ("name", "template", "rawInputs"):
                continue
            if key not in defaults:
                problems.append(f"{label}: '{key}' is not supported by {emitter['template']}")
                continue
            if key in VECTOR_LENGTHS:
                nested = key == "spriteSize" and emitter["template"] == "DirectionalBurst"
                parts = value if isinstance(value, list) else []
                numbers = [n for part in parts for n in (part if isinstance(part, list) else [None])] if nested else parts
                expected = 4 if nested else VECTOR_LENGTHS[key]
                if len(numbers) != expected or not all(map(is_number, numbers)):
                    problems.append(f"{label}: '{key}' has the wrong shape, expected like {defaults[key]}")
                elif key in ("lifetime", "speed") and value[0] > value[1]:
                    problems.append(f"{label}: '{key}' minimum is above its maximum")
            elif not is_number(value):
                problems.append(f"{label}: '{key}' must be a number")
        for raw in emitter.get("rawInputs", []):
            if raw.get("type") not in RAW_TYPES or not raw.get("path") or not raw.get("module") or not raw.get("script"):
                problems.append(f"{label}: rawInputs entries need script, module, path, type ({', '.join(RAW_TYPES)}) and value")
    return problems


def with_defaults(spec):
    """Completes the emitters for the preview, with sprite sizes as [width, height] pairs."""
    complete = json.loads(json.dumps(spec))
    for index, emitter in enumerate(complete["emitters"]):
        merged = {**json.loads(json.dumps(TEMPLATES[emitter["template"]])), **emitter}
        if emitter["template"] == "Fountain":
            merged["spriteSize"] = [[size, size] for size in merged["spriteSize"]]
        complete["emitters"][index] = merged
    return complete


def named(axes, values):
    return dict(zip(axes, values))


def emitter_inputs(emitter):
    """Maps the values written in the spec to Niagara stack inputs. Unset values keep the template's."""
    is_burst = emitter["template"] == "DirectionalBurst"
    inputs = []

    def add(script, module, path, struct, value):
        inputs.append([emitter["name"], script, module, path, struct, value])

    for key, value in emitter.items():
        if key == "spawnCount":
            add(EMITTER_UPDATE, "SpawnBurst_Instantaneous", ["Spawn Count"], INTEGER, {"value": int(value)})
        elif key == "spawnRate":
            add(EMITTER_UPDATE, "SpawnRate", ["SpawnRate"], FLOAT, {"value": value})
        elif key == "lifetime":
            add(SPAWN, "InitializeParticle", ["Lifetime Min"], FLOAT, {"value": value[0]})
            add(SPAWN, "InitializeParticle", ["Lifetime Max"], FLOAT, {"value": value[1]})
        elif key == "color":
            add(SPAWN, "InitializeParticle", ["Color"], COLOR, named("rgba", value))
        elif key == "spriteSize" and is_burst:
            add(SPAWN, "InitializeParticle", ["Sprite Size Min"], VECTOR2, named("xy", value[0]))
            add(SPAWN, "InitializeParticle", ["Sprite Size Max"], VECTOR2, named("xy", value[1]))
        elif key == "spriteSize":
            add(SPAWN, "InitializeParticle", ["Uniform Sprite Size Min"], FLOAT, {"value": value[0]})
            add(SPAWN, "InitializeParticle", ["Uniform Sprite Size Max"], FLOAT, {"value": value[1]})
        elif key == "speed":
            add(SPAWN, "AddVelocity", ["Velocity Speed", "Minimum"], FLOAT, {"value": value[0]})
            add(SPAWN, "AddVelocity", ["Velocity Speed", "Maximum"], FLOAT, {"value": value[1]})
        elif key == "coneAxis":
            add(SPAWN, "AddVelocity", ["Cone Axis"], VECTOR3, named("xyz", value))
        elif key == "coneAngle":
            add(SPAWN, "AddVelocity", ["Cone Angle"], FLOAT, {"value": value})
        elif key == "sphereRadius":
            add(SPAWN, "ShapeLocation", ["Sphere Radius"], FLOAT, {"value": value})
        elif key == "gravity":
            add(UPDATE, "GravityForce", ["Gravity"], VECTOR3, named("xyz", value))
        elif key == "drag":
            add(UPDATE, "Drag", ["Drag"], FLOAT, {"value": value})
    for raw in emitter.get("rawInputs", []):
        value = raw["value"] if isinstance(raw["value"], dict) else {"value": raw["value"]}
        add(raw["script"], raw["module"], raw["path"], RAW_TYPES[raw["type"]], value)
    return inputs


JOB_SOURCE = '''"""Editor job generated by Tools/VfxLab/build_vfx.py from __SOURCE__. Do not edit."""
import json

PLAN = json.loads(__PLAN__)
SYSTEM_TOOLS = "NiagaraToolsets.NiagaraToolset_System."
TEMPLATES = "/Niagara/DefaultAssets/Templates/"


async def run(unreal, call_tool):
    report = {"created": [], "changed": [], "errors": []}
    package = PLAN["folder"] + "/" + PLAN["name"]
    system = {"refPath": package + "." + PLAN["name"]}
    exists = unreal.EditorAssetLibrary.does_asset_exist(package)
    if exists and not PLAN["allowUpdate"]:
        report["errors"].append(package + " already exists and the spec does not set allowUpdate")
        return report

    if not exists:
        await call_tool(SYSTEM_TOOLS + "CreateNiagaraSystem", assetName=PLAN["name"], assetPath=PLAN["folder"],
                        templateSystem={"refPath": TEMPLATES + "Systems/MinimalLightweight.MinimalLightweight"})
        for emitter_name, template in PLAN["emitters"]:
            await call_tool(SYSTEM_TOOLS + "AddEmitter", system=system, emitterName=emitter_name,
                            templateEmitter={"refPath": TEMPLATES + "Emitters/" + template + "." + template})
        await call_tool(SYSTEM_TOOLS + "RemoveEmitter", emitterRef={"system": system, "emitterName": "Minimal"})
    else:
        summary = await call_tool(SYSTEM_TOOLS + "GetSystemSummary", system=system)
        present = {str(emitter["emitterName"]) for emitter in summary["emitters"]}
        missing = [name for name, _ in PLAN["emitters"] if name not in present]
        if missing:
            report["errors"].append("The existing system has no emitter named: " + ", ".join(missing))
            return report

    for emitter_name, script, module, path, struct, value in PLAN["inputs"]:
        try:
            await call_tool(SYSTEM_TOOLS + "SetStackInputData",
                            stackInputRef={"system": system, "emitterName": emitter_name, "scriptName": script,
                                           "moduleName": module, "inputNameStack": path},
                            inputData={"struct": {"refPath": struct}, "value": value})
        except Exception as error:
            report["errors"].append(emitter_name + "." + module + "." + "/".join(path) + ": " + str(error)[:300])

    state = await call_tool(SYSTEM_TOOLS + "GetSystemCompileState", system=system)
    if state["bHasErrors"]:
        report["errors"].append("Niagara compile errors: " + str(state)[:1500])
    if report["errors"]:
        report["errors"].append("Nothing was saved: " + package + " is only changed in memory")
        return report
    await call_tool("EditorToolset.AssetToolset.SaveAsset", assetPath=package)
    report["changed" if exists else "created"].append(package)
    return report
'''


def build(spec_path):
    spec = json.loads(spec_path.read_text(encoding="utf-8"))
    problems = validate(spec)
    if problems:
        print(f"{spec_path}: not built")
        for problem in problems:
            print(f"  - {problem}")
        return False

    PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
    JOB_DIR.mkdir(parents=True, exist_ok=True)
    preview_path = PREVIEW_DIR / f"{spec['name']}.html"
    job_path = JOB_DIR / f"{spec['name']}.py"

    # "<" is escaped so that text in the spec cannot close the script element.
    page = TEMPLATE_PATH.read_text(encoding="utf-8").replace("/*__CORE__*/", CORE_PATH.read_text(encoding="utf-8"))
    for marker, data in (("/*__SPEC__*/null", with_defaults(spec)), ("/*__SOURCE_SPEC__*/null", spec)):
        page = page.replace(marker, json.dumps(data).replace("<", "\\u003c"))
    preview_path.write_text(page, encoding="utf-8")

    plan = {
        "name": spec["name"], "folder": spec["folder"], "allowUpdate": bool(spec.get("allowUpdate", False)),
        "emitters": [[emitter["name"], emitter["template"]] for emitter in spec["emitters"]],
        "inputs": [entry for emitter in spec["emitters"] for entry in emitter_inputs(emitter)],
    }
    job = JOB_SOURCE.replace("__SOURCE__", spec_path.name).replace("__PLAN__", repr(json.dumps(plan)))
    compile(job, str(job_path), "exec")
    job_path.write_text(job, encoding="utf-8")
    print(f"Preview: {preview_path}\nJob:     {job_path}")
    return True


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(0 if all([build(Path(argument)) for argument in sys.argv[1:]]) else 1)
