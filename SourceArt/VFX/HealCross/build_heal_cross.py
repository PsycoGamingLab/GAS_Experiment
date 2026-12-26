"""Builds the heal cross: OBJ meshes, the browser preview and the two editor jobs.

Source of every value: heal_cross.design.json, next to this file.
Usage: python SourceArt/VFX/HealCross/build_heal_cross.py
Outputs:
  SourceArt/VFX/HealCross/SM_HealCross*.obj
  Saved/VfxLab/heal_cross.html
  Saved/EditorJobs/pending/NS_HealCross.py
check_job.py only accepts jobs written by build_vfx.py, so this one cannot be run through it.
"""
import json
import math
import sys
from pathlib import Path

SOURCE_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = SOURCE_DIR.parents[2]
sys.path.insert(0, str(PROJECT_ROOT / "Tools" / "VfxLab"))
from build_vfx import emitter_inputs  # noqa: E402  (same Niagara input names as the other effects)

DESIGN = json.loads((SOURCE_DIR / "heal_cross.design.json").read_text(encoding="utf-8"))


# ---- Geometry. Centimetres, Z up, counter-clockwise faces seen from outside. ----

def plus_polygon(span, arm_width):
    half, arm = span / 2, arm_width / 2
    return [(half, -arm), (half, arm), (arm, arm), (arm, half), (-arm, half), (-arm, arm),
            (-half, arm), (-half, -arm), (-arm, -arm), (-arm, -half), (arm, -half), (arm, -arm)]


def inset(polygon, amount):
    """Moves every corner of a right-angled counter-clockwise polygon inwards."""
    result = []
    for index, (x, y) in enumerate(polygon):
        normals = []
        for start, end in ((polygon[index - 1], (x, y)), ((x, y), polygon[(index + 1) % len(polygon)])):
            delta_x, delta_y = end[0] - start[0], end[1] - start[1]
            length = math.hypot(delta_x, delta_y)
            normals.append((-delta_y / length, delta_x / length))
        result.append((x + amount * (normals[0][0] + normals[1][0]), y + amount * (normals[0][1] + normals[1][1])))
    return result


def plus_cap(polygon, height, mask, upward):
    """A flat plus as one centre square and four arms."""
    faces = []
    for indices in ((2, 5, 8, 11), (0, 1, 2, 11), (3, 4, 5, 2), (6, 7, 8, 5), (9, 10, 11, 8)):
        corners = [(*polygon[index], height) for index in indices]
        faces.append((corners if upward else corners[::-1], mask))
    return faces


def band(lower, lower_height, upper, upper_height, mask):
    faces = []
    for index in range(len(lower)):
        following = (index + 1) % len(lower)
        faces.append(([(*lower[index], lower_height), (*lower[following], lower_height),
                       (*upper[following], upper_height), (*upper[index], upper_height)], mask))
    return faces


def tilted(faces, degrees, lift):
    cosine, sine = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return [([(x, y * cosine - z * sine, y * sine + z * cosine + lift) for x, y, z in corners], mask)
            for corners, mask in faces]


def heal_cross():
    values = DESIGN["cross"]
    outer = plus_polygon(values["span"], values["armWidth"])
    cap = inset(outer, values["bevel"])
    half, bevel = values["thickness"] / 2, values["bevel"]
    faces = (plus_cap(cap, -half, 1, False) + band(cap, -half, outer, -half + bevel, 1)
             + band(outer, -half + bevel, outer, half - bevel, 1) + band(outer, half - bevel, cap, half, 1)
             + plus_cap(cap, half, 1, True))
    return tilted(faces, values["tiltDegrees"], values["hoverHeight"])


def dashed_ring():
    """Chunky dashes with the same bevelled edges as the cross. No underside: they lie on the ground."""
    values = DESIGN["ring"]
    dashes, gap = values["dashes"], math.radians(values["gapDegrees"])
    outer, inner, bevel = values["radius"], values["radius"] - values["width"], values["bevel"]
    bottom, top = values["lift"], values["lift"] + values["height"]
    # Cross-section as (radius, height), from the outer foot over the top to the inner foot
    profile = [(outer, bottom), (outer, top - bevel), (outer - bevel, top),
               (inner + bevel, top), (inner, top - bevel), (inner, bottom)]
    arc, steps = 2 * math.pi / dashes - gap, 5
    faces = []
    for dash in range(dashes):
        sections = []
        for step in range(steps + 1):
            angle = dash * 2 * math.pi / dashes + arc * step / steps
            sections.append([(radius * math.cos(angle), radius * math.sin(angle), height) for radius, height in profile])
        for start, end in zip(sections, sections[1:]):
            faces += [([start[side], end[side], end[side + 1], start[side + 1]], 1) for side in range(len(profile) - 1)]
        faces.append((sections[0], 1))
        faces.append((sections[-1][::-1], 1))
    return faces


def glow_disc():
    """A flat square; the material draws the soft circle from the UVs."""
    values = DESIGN["groundGlow"]
    radius, height = values["radius"], values["height"]
    return [([(-radius, -radius, height), (radius, -radius, height), (radius, radius, height), (-radius, radius, height)], None)]


MESHES = {
    "SM_HealCross": heal_cross(),
    "SM_HealCrossRing": dashed_ring(),
    "SM_HealCrossGlowDisc": glow_disc(),
}


def face_normal(corners):
    total = [0.0, 0.0, 0.0]
    for (x1, y1, z1), (x2, y2, z2) in zip(corners, corners[1:] + corners[:1]):
        total[0] += (y1 - y2) * (z1 + z2)
        total[1] += (z1 - z2) * (x1 + x2)
        total[2] += (x1 - x2) * (y1 + y2)
    length = math.sqrt(sum(value * value for value in total))
    return [value / length for value in total]


def write_obj(name, faces):
    """UV.x carries the outline mask; a face without a mask gets the 0..1 square."""
    lines, corner_count, triangles = [f"# Generated by build_heal_cross.py", f"o {name}"], 0, 0
    for face_index, (corners, mask) in enumerate(faces):
        normal = face_normal(corners)
        coordinates = [(0, 0), (1, 0), (1, 1), (0, 1)] if mask is None else [(mask, 0.5)] * len(corners)
        lines += ["v %.3f %.3f %.3f" % tuple(corner) for corner in corners]
        lines += ["vt %.3f %.3f" % coordinate for coordinate in coordinates]
        lines.append("vn %.5f %.5f %.5f" % tuple(normal))
        for second in range(1, len(corners) - 1):
            picks = (0, second, second + 1)
            lines.append("f " + " ".join(f"{corner_count + pick + 1}/{corner_count + pick + 1}/{face_index + 1}" for pick in picks))
            triangles += 1
        corner_count += len(corners)
    (SOURCE_DIR / f"{name}.obj").write_text("\n".join(lines) + "\n", encoding="ascii")
    return triangles


# ---- Editor jobs ----

def mesh_facts(faces):
    """What the imported asset must match: triangle count and size."""
    corners = [corner for face, _ in faces for corner in face]
    return {"triangles": sum(len(face) - 2 for face, _ in faces),
            "size": [max(c[axis] for c in corners) - min(c[axis] for c in corners) for axis in range(3)]}


def job_plan():
    cross, ring, ground, motion = DESIGN["cross"], DESIGN["ring"], DESIGN["groundGlow"], DESIGN["motion"]

    def painted(turns, bob_height):
        """Cross and ring share the paint, so they read as one object."""
        return {"parent": "M_HealCross", "vectors": {"Colour": cross["colour"]},
                "scalars": {"RotationSpeed": turns, "BobHeight": bob_height, "BobSpeed": motion["bobPerSecond"],
                            "Glow": cross["glow"], "Roughness": cross["roughness"]}}

    instance_of = {"SM_HealCross": "MI_HealCross", "SM_HealCrossRing": "MI_HealCrossRing",
                   "SM_HealCrossGlowDisc": "MI_HealCrossGlow"}
    life = [["CrossHolder", "Cross"], ["RingHolder", "Ring"], ["GlowHolder", "GroundGlow"]]
    return {
        "materials": {"M_HealCross": "paint", "M_HealCrossGlow": "glow"},
        "instances": {
            "MI_HealCross": painted(motion["turnsPerSecond"], motion["bobHeight"]),
            "MI_HealCrossRing": painted(ring["turnsPerSecond"], 0),
            "MI_HealCrossGlow": {"parent": "M_HealCrossGlow", "vectors": {"Colour": ground["colour"]},
                                 "scalars": {"Glow": ground["glow"], "Opacity": ground["opacity"]}},
        },
        "meshes": {name: {"instance": instance_of[name], **mesh_facts(faces)} for name, faces in MESHES.items()},
        "emitters": [["Cross", "SingleLoopingParticle", "SM_HealCross"],
                     ["Ring", "SingleLoopingParticle", "SM_HealCrossRing"],
                     ["GroundGlow", "SingleLoopingParticle", "SM_HealCrossGlowDisc"],
                     ["Motes", "Fountain", None]],
        "particleLifeSeconds": DESIGN["particleLifeSeconds"],
        "inputs": emitter_inputs(DESIGN["motes"]),
    }


JOB_SOURCE = '''"""Editor job: creates __NAME__ with its meshes and materials under __FOLDER__.

Generated by SourceArt/VFX/HealCross/build_heal_cross.py. Do not edit. Creates new assets only.
"""
import json
import os
import re

PLAN = json.loads(__PLAN__)
SYSTEM_TOOLS = "NiagaraToolsets.NiagaraToolset_System."
TEMPLATES = "/Niagara/DefaultAssets/Templates/"
MESH_RENDERER = "/Script/Niagara.NiagaraMeshRendererProperties"


def build_material(unreal, material, kind):
    library = unreal.MaterialEditingLibrary

    def node(class_name, **properties):
        expression = library.create_material_expression(material, getattr(unreal, "MaterialExpression" + class_name))
        for name, value in properties.items():
            expression.set_editor_property(name, value)
        return expression

    def link(source, target, pin, output=""):
        if not library.connect_material_expressions(source, output, target, pin):
            raise RuntimeError("Could not connect " + source.get_name() + " to " + target.get_name() + "." + pin)

    def output(source, property_name, output_name=""):
        if not library.connect_material_property(source, output_name, getattr(unreal.MaterialProperty, property_name)):
            raise RuntimeError("Could not connect " + property_name)

    def combine(class_name, first, second):
        expression = node(class_name)
        link(first, expression, "A")
        link(second, expression, "B")
        return expression

    def scalar(name, default):
        return node("ScalarParameter", parameter_name=name, default_value=default)

    def constant(value):
        return node("Constant", r=value)

    colour = node("VectorParameter", parameter_name="Colour", default_value=unreal.LinearColor(0.05, 0.8, 0.15, 1.0))
    glow = scalar("Glow", 1.0)
    emissive = combine("Multiply", colour, glow)
    material.set_editor_property("used_with_niagara_mesh_particles", True)

    if kind == "paint":
        output(colour, "MP_BASE_COLOR")
        output(scalar("Roughness", 0.55), "MP_ROUGHNESS")
        output(emissive, "MP_EMISSIVE_COLOR")
    else:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        material.set_editor_property("two_sided", True)
        output(emissive, "MP_EMISSIVE_COLOR")

    if kind == "glow":
        # Soft circle: (1 - distance from the centre of the UV square) squared
        coordinates = node("TextureCoordinate")
        centre = node("Constant2Vector", r=0.5, g=0.5)
        radius = node("Distance")
        link(coordinates, radius, "A")
        link(centre, radius, "B")
        falloff = node("Saturate")
        link(combine("Subtract", constant(1.0), combine("Multiply", radius, constant(2.0))), falloff, "")
        output(combine("Multiply", combine("Multiply", falloff, falloff), scalar("Opacity", 0.55)), "MP_OPACITY")
        return

    # Motion in the shader: turn about the vertical axis through the particle, then bob. No replication, no Tick.
    offset = combine("Subtract", node("WorldPosition"), node("ParticlePositionWS"))
    seconds = node("Time")
    rotation = node("RotateAboutAxis")
    link(node("Constant3Vector", constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), rotation, "NormalizedRotationAxis")
    link(combine("Multiply", seconds, scalar("RotationSpeed", 0.2)), rotation, "RotationAngle")
    link(node("Constant3Vector", constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)), rotation, "PivotPoint")
    link(offset, rotation, "Position")
    wave = node("Sine")
    link(combine("Multiply", seconds, scalar("BobSpeed", 0.5)), wave, "")
    up = node("Constant3Vector", constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0))
    bob = combine("Multiply", up, combine("Multiply", wave, scalar("BobHeight", 8.0)))
    output(combine("Add", rotation, bob), "MP_WORLD_POSITION_OFFSET")
    material.set_editor_property("max_world_position_offset_displacement", 40.0)


async def run(unreal, call_tool):
    report = {"created": [], "changed": [], "errors": []}
    library = unreal.EditorAssetLibrary
    editing = unreal.MaterialEditingLibrary
    folder, system_name = PLAN["folder"], PLAN["name"]
    source_folder = os.path.join(
        unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "VFX", "HealCross")

    def path(name):
        return folder + "/" + name

    def reference(name):
        return {"refPath": path(name) + "." + name}

    # Preflight: nothing is changed unless all of this passes.
    for name in PLAN["meshes"]:
        if not os.path.isfile(os.path.join(source_folder, name + ".obj")):
            report["errors"].append("Missing source file: " + name + ".obj")
    every_name = [*PLAN["materials"], *PLAN["instances"], *PLAN["meshes"], system_name]
    for name in every_name:
        if library.does_asset_exist(path(name)):
            report["errors"].append("Target asset already exists: " + path(name))
    if report["errors"]:
        return report

    def require(condition, message):
        if not condition:
            raise RuntimeError(message)

    step = "start"
    try:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        for name, kind in PLAN["materials"].items():
            step = "material " + name
            material = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
            require(material, "not created")
            build_material(unreal, material, kind)
            compile_errors = editing.recompile_material(material)
            require(not compile_errors, "compile errors: " + str(list(compile_errors or [])))

        for name, values in PLAN["instances"].items():
            step = "material instance " + name
            instance = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            require(instance, "not created")
            parent = unreal.load_asset(path(values["parent"]))
            editing.set_material_instance_parent(instance, parent)
            for parameter, value in values["scalars"].items():
                editing.set_material_instance_scalar_parameter_value(instance, parameter, value)
            for parameter, value in values["vectors"].items():
                editing.set_material_instance_vector_parameter_value(instance, parameter, unreal.LinearColor(*value, 1.0))
            editing.update_material_instance(instance)
            # Read back: the setters do not report failures reliably
            require(instance.get_editor_property("parent") == parent, "parent not set")
            for parameter, value in values["scalars"].items():
                stored = editing.get_material_instance_scalar_parameter_value(instance, parameter)
                require(abs(stored - value) < 0.001, parameter + " is " + str(stored) + ", expected " + str(value))
            for parameter, value in values["vectors"].items():
                stored = editing.get_material_instance_vector_parameter_value(instance, parameter)
                require(all(abs(a - b) < 0.001 for a, b in zip((stored.r, stored.g, stored.b), value)),
                        parameter + " is " + str(stored) + ", expected " + str(value))

        mesh_tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        report["meshes"] = {}
        for name, facts in PLAN["meshes"].items():
            step = "mesh import " + name
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", os.path.join(source_folder, name + ".obj"))
            task.set_editor_property("destination_path", folder)
            task.set_editor_property("destination_name", name)
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", False)
            task.set_editor_property("save", False)
            tools.import_asset_tasks([task])
            mesh = unreal.load_asset(path(name)) if library.does_asset_exist(path(name)) else None
            require(isinstance(mesh, unreal.StaticMesh), "no StaticMesh at " + path(name) + "; imported: "
                    + str(list(task.get_editor_property("imported_object_paths"))))
            # Nanite does not suit translucent or tiny meshes
            nanite = mesh.get_editor_property("nanite_settings")
            nanite.set_editor_property("enabled", False)
            mesh_tools.set_nanite_settings(mesh, nanite, True)
            require(not mesh.get_editor_property("nanite_settings").get_editor_property("enabled"), "Nanite is still enabled")
            instance = unreal.load_asset(path(facts["instance"]))
            mesh.set_material(0, instance)
            require(mesh.get_material(0) == instance, "material slot 0 is " + str(mesh.get_material(0)))
            triangles = mesh.get_num_triangles(0)
            bounds = mesh.get_bounding_box()
            size = [bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y, bounds.max.z - bounds.min.z]
            report["meshes"][name] = {"triangles": triangles, "size": [round(v, 1) for v in size]}
            require(triangles == facts["triangles"], str(triangles) + " triangles, expected " + str(facts["triangles"]))
            require(all(abs(a - b) < 1.0 for a, b in zip(size, facts["size"])),
                    "size " + str(size) + " cm, expected " + str(facts["size"]))

        step = "Niagara system"
        system = reference(system_name)
        await call_tool(SYSTEM_TOOLS + "CreateNiagaraSystem", assetName=system_name, assetPath=folder,
                        templateSystem={"refPath": TEMPLATES + "Systems/MinimalLightweight.MinimalLightweight"})
        for emitter_name, template, _ in PLAN["emitters"]:
            step = "add emitter " + emitter_name
            await call_tool(SYSTEM_TOOLS + "AddEmitter", system=system, emitterName=emitter_name,
                            templateEmitter={"refPath": TEMPLATES + "Emitters/" + template + "." + template})
        await call_tool(SYSTEM_TOOLS + "RemoveEmitter", emitterRef={"system": system, "emitterName": "Minimal"})

        for emitter_name, script, module, input_path, struct, value in PLAN["inputs"]:
            step = "input " + emitter_name + "." + module + "." + "/".join(input_path)
            await call_tool(SYSTEM_TOOLS + "SetStackInputData",
                            stackInputRef={"system": system, "emitterName": emitter_name, "scriptName": script,
                                           "moduleName": module, "inputNameStack": input_path},
                            inputData={"struct": {"refPath": struct}, "value": value})

        # The template's particle lives exactly one emitter loop, so a very long loop means it never restarts
        life = PLAN["particleLifeSeconds"]
        for emitter_name, _, mesh_name in PLAN["emitters"]:
            if not mesh_name:
                continue
            # "Self" unlocks the loop inputs: by default the emitter follows the system's own short loop
            for input_name, enum_path, entry, label in (
                    ("Life Cycle Mode", "ENiagaraEmitterLifeCycleMode", "NewEnumerator1", "Self"),
                    ("Loop Behavior", "ENiagara_EmitterStateOptions", "NewEnumerator0", "Infinite")):
                step = input_name + " on " + emitter_name
                switch = {"system": system, "emitterName": emitter_name, "scriptName": "EmitterUpdateScript",
                          "moduleName": "EmitterState", "inputNameStack": [input_name]}
                await call_tool(SYSTEM_TOOLS + "SetStackInputData", stackInputRef=switch, inputData={
                    "struct": {"refPath": "/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"},
                    "value": {"enum": {"refPath": "/Niagara/Enums/" + enum_path + "." + enum_path},
                              "enumName": enum_path + "::" + entry, "displayName": label}})
                chosen = str(await call_tool(SYSTEM_TOOLS + "GetStackInputData", stackInputRef=switch))
                require("'" + label + "'" in chosen, input_name + " reads back as " + chosen[:300])
            step = "long loop on " + emitter_name
            duration = {"system": system, "emitterName": emitter_name, "scriptName": "EmitterUpdateScript",
                        "moduleName": "EmitterState", "inputNameStack": ["Loop Duration"]}
            await call_tool(SYSTEM_TOOLS + "SetStackInputData", stackInputRef=duration,
                            inputData={"struct": {"refPath": "/Script/Niagara.NiagaraFloat"}, "value": {"value": life}})
            stored = str(await call_tool(SYSTEM_TOOLS + "GetStackInputData", stackInputRef=duration))
            require(str(int(life)) in stored, "Loop Duration reads back as " + stored[:300])
            lifetime = str(await call_tool(SYSTEM_TOOLS + "GetStackInputData", stackInputRef={
                "system": system, "emitterName": emitter_name, "scriptName": "ParticleSpawnScript",
                "moduleName": "InitializeParticle", "inputNameStack": ["Lifetime"]}))
            require("CurrentLoopDuration" in lifetime,
                    "particle lifetime is not linked to the loop duration: " + lifetime[:300])

        # Swap the template's sprite renderer for a mesh renderer
        for emitter_name, _, mesh_name in PLAN["emitters"]:
            if not mesh_name:
                continue
            step = "mesh renderer on " + emitter_name
            renderer = {"system": system, "emitterName": emitter_name, "rendererIndex": 0}
            await call_tool(SYSTEM_TOOLS + "RemoveRenderer", rendererRef=renderer)
            await call_tool(SYSTEM_TOOLS + "AddRenderer",
                            newRendererLocation={"system": system, "emitterName": emitter_name},
                            rendererClass={"refPath": MESH_RENDERER})
            properties = json.dumps({"meshes": [{"mesh": reference(mesh_name)}]})
            await call_tool(SYSTEM_TOOLS + "SetRendererData", rendererRef=renderer,
                            rendererData={"propertyValues": properties})
            written = str(await call_tool(SYSTEM_TOOLS + "GetRendererData", rendererRef=renderer))
            # The renderer has no material override, so it draws with slot 0 of the mesh, checked above
            require(path(mesh_name) + "." + mesh_name in written, "mesh not set: " + written[:600])
            require(not re.search(r'boverridematerials\\W+true', written, re.IGNORECASE), "unexpected material override")
            topology = str(await call_tool(SYSTEM_TOOLS + "GetEmitterTopology",
                                           emitterRef={"system": system, "emitterName": emitter_name}))
            require("NiagaraSpriteRendererProperties" not in topology, "the sprite renderer is still there")

        step = "Niagara compile"
        state = await call_tool(SYSTEM_TOOLS + "GetSystemCompileState", system=system)
        require(not state["bHasErrors"], "compile errors: " + str(state)[:1200])

        step = "unexpected assets"
        extra = [str(found).split(".")[0] for found in library.list_assets(folder, True, False)]
        extra = [found for found in extra if found not in [path(name) for name in every_name]]
        report["extra_assets_not_saved"] = extra

        # Save only now that every check passed
        for name in every_name:
            step = "save " + name
            require(library.save_asset(path(name), False), "could not save")
            report["created"].append(path(name))
    except Exception as error:
        report["errors"].append(step + ": " + str(error)[:1500])
        if not report["created"]:
            report["errors"].append("Nothing was saved. Unsaved assets may remain in memory under " + folder
                                    + ": delete them or restart the editor before running again")
    return report
'''


def write_job():
    name, folder = "NS_HealCross", DESIGN["folder"]
    plan = {"name": name, "folder": folder, **job_plan()}
    source = JOB_SOURCE.replace("__NAME__", name).replace("__FOLDER__", folder).replace("__PLAN__", repr(json.dumps(plan)))
    job_path = PROJECT_ROOT / "Saved" / "EditorJobs" / "pending" / f"{name}.py"
    compile(source, str(job_path), "exec")
    job_path.parent.mkdir(parents=True, exist_ok=True)
    job_path.write_text(source, encoding="utf-8")
    return job_path


def main():
    for name, faces in MESHES.items():
        print(f"{name}.obj: {write_obj(name, faces)} triangles")
    print(f"Job:     {write_job()}")
    page = (SOURCE_DIR / "preview.html").read_text(encoding="utf-8")
    page = page.replace("/*__DATA__*/null", json.dumps({"design": DESIGN, "meshes": MESHES}))
    preview_path = PROJECT_ROOT / "Saved" / "VfxLab" / "heal_cross.html"
    preview_path.parent.mkdir(parents=True, exist_ok=True)
    preview_path.write_text(page, encoding="utf-8")
    print(f"Preview: {preview_path}")


if __name__ == "__main__":
    main()
