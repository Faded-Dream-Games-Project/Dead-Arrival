"""Export the selected character assets from the Yard 17 scene in background Blender."""

from pathlib import Path
import sys
import tempfile

import bpy

# Distro builds can ship the glTF add-on without its NumPy dependency.
# Prefer Blender's own packages, then look in the local, ignored deps tree.
sys.path.append(str(Path(__file__).resolve().parents[1] / "deps" / "blender-python"))


def export():
    scene = bpy.context.scene
    rig = next(o for o in scene.objects if o.type == "ARMATURE")
    body = next(o for o in rig.children if o.type == "MESH")
    output = Path(__file__).resolve().parents[1] / "assets" / "models"
    if "--" in sys.argv:
        output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
    output.mkdir(parents=True, exist_ok=True)

    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active = body

    # The game lights the model with its own shader. Export only the
    # packed base color, keeping Cycles height and emission in the .blend.
    material = bpy.data.materials.new("Silas / uniform and skin")
    material.use_nodes = True
    tree = material.node_tree
    image = tree.nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images["Yard17_Albedo.png"]
    shader = tree.nodes["Principled BSDF"]
    shader.inputs["Roughness"].default_value = 0.73
    tree.links.new(image.outputs[0], shader.inputs["Base Color"])
    body.data.materials[0] = material

    animation = rig.animation_data
    animation.action = None
    for track in animation.nla_tracks:
        track.mute = False
    options = dict(use_selection=True, export_format="GLB", export_yup=True,
                   export_texcoords=True, export_normals=True, export_skins=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        near_path = Path(temp) / "yard17.glb"
        far_path = Path(temp) / "yard17_far.glb"
        bpy.ops.export_scene.gltf(
            filepath=str(near_path), export_animations=True,
            export_animation_mode="NLA_TRACKS", export_force_sampling=True,
            export_image_format="AUTO", **options)
        for track in animation.nla_tracks:
            track.mute = True
        animation.action = bpy.data.actions["Stagger"]
        decimate = body.modifiers.new("Distance mesh", "DECIMATE")
        decimate.ratio = 0.175
        bpy.ops.object.modifier_move_up(modifier=decimate.name)
        bpy.ops.export_scene.gltf(
            filepath=str(far_path), export_animations=False, export_apply=True,
            export_materials="NONE", **options)
        if not near_path.is_file() or not far_path.is_file():
            raise RuntimeError("Blender did not finish both character exports")
        for path in (near_path, far_path):
            path.replace(output / path.name)


if __name__ == "__main__":
    if not bpy.app.background:
        raise RuntimeError("Use background Blender to leave your working scene intact")
    export()
