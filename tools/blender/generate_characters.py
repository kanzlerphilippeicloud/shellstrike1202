"""Generate original low-poly Shellstrike pilots and a segmented shell prop.

Run from the project root with:
    blender --background --python tools/blender/generate_characters.py
"""

from pathlib import Path
import bpy

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "assets" / "models"
OUTPUT.mkdir(parents=True, exist_ok=True)


def material(name, color, roughness=0.72, metallic=0.0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1.0)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    return mat


def finish_object(obj, name, mat):
    obj.name = name
    if mat:
        obj.data.materials.clear()
        obj.data.materials.append(mat)
    return obj


def uv_sphere(name, location, scale, mat, segments=12, rings=8):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings, location=location)
    obj = bpy.context.object
    obj.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish_object(obj, name, mat)


def cube(name, location, scale, mat, bevel=0.08):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        modifier = obj.modifiers.new("Soft low-poly edges", "BEVEL")
        modifier.width = bevel
        modifier.segments = 1
        obj.modifiers.new("Weighted corner normals", "WEIGHTED_NORMAL")
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=modifier.name)
        bpy.ops.object.modifier_apply(modifier="Weighted corner normals")
    return finish_object(obj, name, mat)


def cone(name, location, radius, depth, mat, rotation=(0.0, 0.0, 0.0), vertices=7):
    bpy.ops.mesh.primitive_cone_add(vertices=vertices, radius1=radius, radius2=0.0, depth=depth, location=location, rotation=rotation)
    return finish_object(bpy.context.object, name, mat)


def build_pilot(kind, accent_color, body_color, face_color):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    accent = material("Pilot / enamel accent", accent_color, 0.42, 0.08)
    body = material("Pilot / suit", body_color, 0.78)
    face = material("Pilot / face", face_color, 0.68)
    dark = material("Pilot / graphite", (0.075, 0.13, 0.16), 0.82)
    eye = material("Pilot / eyes", (0.025, 0.045, 0.055), 0.28)
    shell = material("Backpack / shell green", (0.17, 0.42, 0.21), 0.48, 0.02)
    shell_line = material("Backpack / shell seams", (0.58, 0.78, 0.35), 0.48)

    # Compact pilot proportions, modeled upright with the face toward local -Y.
    cube("Torso", (0.0, 0.0, 0.92), (0.68, 0.42, 0.76), body, 0.13)
    uv_sphere("Neck scarf", (0.0, -0.02, 1.28), (0.34, 0.29, 0.16), accent)
    uv_sphere("Head", (0.0, -0.045, 1.62), (0.36, 0.32, 0.37), face)
    uv_sphere("Helmet cap", (0.0, 0.0, 1.82), (0.40, 0.35, 0.24), accent)
    cube("Helmet visor", (0.0, -0.315, 1.77), (0.42, 0.055, 0.10), dark, 0.035)

    for side in (-1, 1):
        cube("Arm", (side * 0.46, -0.015, 0.99), (0.22, 0.28, 0.57), body, 0.08)
        uv_sphere("Glove", (side * 0.47, -0.06, 0.69), (0.15, 0.17, 0.15), accent, 10, 6)
        cube("Boot", (side * 0.19, -0.055, 0.16), (0.25, 0.38, 0.27), dark, 0.055)
        uv_sphere("Eye", (side * 0.135, -0.345, 1.65), (0.047, 0.025, 0.06), eye, 8, 6)

    if kind == "fox":
        for side in (-1, 1):
            cone("Fox ear", (side * 0.22, -0.015, 2.05), 0.15, 0.42, accent, rotation=(side * -0.12, 0.0, 0.0), vertices=6)
            cone("Ear inner", (side * 0.22, -0.12, 2.03), 0.065, 0.25, face, rotation=(side * -0.12, 0.0, 0.0), vertices=5)
        uv_sphere("Muzzle", (0.0, -0.34, 1.53), (0.18, 0.13, 0.11), face, 10, 6)
    else:
        for side in (-1, 1):
            uv_sphere("Owl cheek", (side * 0.22, -0.19, 1.57), (0.15, 0.16, 0.18), face, 10, 7)
            cone("Owl brow feather", (side * 0.19, -0.03, 2.04), 0.10, 0.27, accent, rotation=(side * -0.15, 0.0, 0.0), vertices=6)
        cone("Owl beak", (0.0, -0.39, 1.52), 0.09, 0.18, material("Owl / beak", (0.92, 0.58, 0.2), 0.6), rotation=(1.57, 0.0, 0.0), vertices=5)

    # Oval shell pack on the back with raised segmented plates.
    uv_sphere("Shell backpack", (0.0, 0.27, 0.96), (0.34, 0.18, 0.40), shell, 12, 8)
    for side in (-1, 1):
        for height in (0.79, 0.99, 1.19):
            uv_sphere("Shell plate seam", (side * 0.15, 0.405, height), (0.12, 0.035, 0.095), shell_line, 8, 5)

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    blend_path = OUTPUT / f"{kind}_pilot.blend"
    glb_path = OUTPUT / f"{kind}_pilot.glb"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))
    bpy.ops.export_scene.gltf(filepath=str(glb_path), export_format="GLB", use_selection=False, export_apply=True)
    print(f"Generated {blend_path} and {glb_path}")


def build_shell_prop():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    green = material("Shell / deep green", (0.09, 0.32, 0.15), 0.4, 0.06)
    panels = material("Shell / bright green plates", (0.28, 0.64, 0.25), 0.38)
    seam = material("Shell / pale seams", (0.76, 0.92, 0.48), 0.42)
    uv_sphere("Projectile shell", (0.0, 0.0, 0.22), (0.29, 0.29, 0.22), green, 12, 8)
    for index, angle in enumerate((0, 60, 120, 180, 240, 300)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=6, radius=0.1, depth=0.025, location=(0.19, 0.0, 0.22))
        plate = bpy.context.object
        plate.rotation_euler[1] = 0.8
        plate.rotation_euler[2] = angle * 3.14159265 / 180
        plate.scale = (1.0, 0.72, 1.0)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        finish_object(plate, f"Segmented plate {index + 1}", panels)
    uv_sphere("Shell shine", (-0.09, -0.18, 0.34), (0.055, 0.035, 0.035), seam, 8, 5)
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    blend_path = OUTPUT / "green_shell.blend"
    glb_path = OUTPUT / "green_shell.glb"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))
    bpy.ops.export_scene.gltf(filepath=str(glb_path), export_format="GLB", use_selection=False, export_apply=True)
    print(f"Generated {blend_path} and {glb_path}")


build_pilot("frost_fox", (0.91, 0.34, 0.23), (0.78, 0.24, 0.18), (1.0, 0.73, 0.50))
build_pilot("snow_owl", (0.42, 0.34, 0.70), (0.32, 0.25, 0.55), (0.91, 0.83, 0.69))
build_shell_prop()
