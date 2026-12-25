# Imports the staged Rocketbox soldiers into /Game/Rocketbox. Run prepare_rocketbox.ps1 first, then:
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities
import glob, os, unreal

STAGE = r"F:\source\repos\rocketbox_stage"
ROOT = "/Game/Rocketbox"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")


def run_import(filename, dest, name=None, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", filename)
    t.set_editor_property("destination_path", dest)
    if name:
        t.set_editor_property("destination_name", name)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    if options:
        t.set_editor_property("options", options)
    TOOLS.import_asset_tasks([t])


# ---- textures
for f in sorted(glob.glob(os.path.join(STAGE, "Textures", "*.tga"))):
    name = os.path.splitext(os.path.basename(f))[0]
    run_import(f, ROOT + "/Textures", name)
    tex = EAL.load_asset(ROOT + "/Textures/" + name)
    if name.endswith("_normal"):
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("flip_green_channel", True)
    EAL.save_loaded_asset(tex)


# ---- one master material: photo colour, optionally washed with the team colour, plus the normal map
def make_master():
    path = ROOT + "/M_Soldier"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = TOOLS.create_asset("M_Soldier", ROOT, unreal.Material, unreal.MaterialFactoryNew())

    def node(cls, x, y):
        return MEL.create_material_expression(m, cls, x, y)

    color = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, -200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("texture", EAL.load_asset(ROOT + "/Textures/sm002_body_color"))
    normal = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, 300)
    normal.set_editor_property("parameter_name", "Normal")
    normal.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    normal.set_editor_property("texture", EAL.load_asset(ROOT + "/Textures/sm002_body_normal"))
    team = node(unreal.MaterialExpressionVectorParameter, -700, 0)
    team.set_editor_property("parameter_name", "Team")
    team.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    amount = node(unreal.MaterialExpressionScalarParameter, -700, 180)
    amount.set_editor_property("parameter_name", "TeamAmount")
    amount.set_editor_property("default_value", 0.0)
    mul = node(unreal.MaterialExpressionMultiply, -420, -80)
    MEL.connect_material_expressions(color, "RGB", mul, "A")
    MEL.connect_material_expressions(team, "", mul, "B")
    mix = node(unreal.MaterialExpressionLinearInterpolate, -200, -180)
    MEL.connect_material_expressions(color, "RGB", mix, "A")
    MEL.connect_material_expressions(mul, "", mix, "B")
    MEL.connect_material_expressions(amount, "", mix, "Alpha")
    rough = node(unreal.MaterialExpressionConstant, -200, 100)
    rough.set_editor_property("r", 0.8)
    MEL.connect_material_property(mix, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


master = make_master()


def instance(slot):
    path = ROOT + "/Materials/" + slot
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    if not EAL.does_asset_exist(ROOT + "/Textures/" + slot + "_color"):
        return None
    mi = TOOLS.create_asset(slot, ROOT + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, master)
    for param, suffix in (("Color", "_color"), ("Normal", "_normal")):
        MEL.set_material_instance_texture_parameter_value(mi, param, EAL.load_asset(ROOT + "/Textures/" + slot + suffix))
    EAL.save_loaded_asset(mi)
    return mi


# ---- meshes: the men share one skeleton, the women another
def mesh_options(skeleton):
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True)
    o.set_editor_property("import_as_skeletal", True)
    o.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False)
    o.set_editor_property("import_animations", False)
    o.set_editor_property("create_physics_asset", False)
    if skeleton:
        o.set_editor_property("skeleton", skeleton)
    return o


skeletons = {}
for f in sorted(glob.glob(os.path.join(STAGE, "Meshes", "*.fbx"))):
    name = os.path.splitext(os.path.basename(f))[0]          # Military_Male_01
    g = "f" if "Female" in name else "m"
    run_import(f, ROOT + "/Meshes", name, mesh_options(skeletons.get(g)))
    mesh = EAL.load_asset(ROOT + "/Meshes/" + name)
    skeletons.setdefault(g, mesh.get_editor_property("skeleton"))
    mats = mesh.get_editor_property("materials")
    out = []
    for sm in mats:
        slot = str(sm.get_editor_property("imported_material_slot_name"))
        mi = instance(slot)
        unreal.log("ROCKET %s slot %s -> %s" % (name, slot, mi.get_name() if mi else "NONE"))
        if mi:
            sm.set_editor_property("material_interface", mi)
        out.append(sm)
    mesh.set_editor_property("materials", out)
    EAL.save_loaded_asset(mesh)

# ---- animations
for f in sorted(glob.glob(os.path.join(STAGE, "Anims", "*.fbx"))):
    name = os.path.splitext(os.path.basename(f))[0]          # m_walk_neutral
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", False)
    o.set_editor_property("import_animations", True)
    o.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    o.set_editor_property("skeleton", skeletons[name[0]])
    run_import(f, ROOT + "/Anims", name, o)
    unreal.log("ROCKET anim %s ok=%s" % (name, EAL.does_asset_exist(ROOT + "/Anims/" + name)))

EAL.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
for a in EAL.list_assets(ROOT, recursive=True):
    unreal.log("ROCKET asset " + a)
