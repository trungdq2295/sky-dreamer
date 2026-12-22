"""Builds /Game/Maps/Fjord from scratch. Run through Scripts/build_fjord.sh."""
import json
import math
import os
import sys

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, os.path.join(PROJECT, 'Scripts'))
import fjord_terrain as terrain

MAP = '/Game/Maps/Fjord'
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
CUBE = unreal.load_asset('/Engine/BasicShapes/Cube')
PLANE = unreal.load_asset('/Engine/BasicShapes/Plane')
SPHERE = unreal.load_asset('/Engine/BasicShapes/Sphere')
AURORA = open(os.path.join(PROJECT, 'Scripts/aurora.hlsl')).read()
SNOW = open(os.path.join(PROJECT, 'Scripts/snow.hlsl')).read()
CLOUDS = open(os.path.join(PROJECT, 'Scripts/clouds.hlsl')).read()
FLAMES = open(os.path.join(PROJECT, 'Scripts/flames.hlsl')).read()
FLAKES = open(os.path.join(PROJECT, 'Scripts/flakes.hlsl')).read()


def new_material(name):
    path = f'/Game/Materials/{name}'
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    return tools.create_asset(name, '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())


def constant(material, value):
    if isinstance(value, tuple):
        node = materials.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
        node.set_editor_property('constant', unreal.LinearColor(*value))
    else:
        node = materials.create_material_expression(material, unreal.MaterialExpressionConstant)
        node.set_editor_property('r', value)
    return node


def custom(material, code, output, inputs):
    node = materials.create_material_expression(material, unreal.MaterialExpressionCustom)
    node.set_editor_property('code', code)
    node.set_editor_property('output_type', output)
    pins = []
    for pin_name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', pin_name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    for pin_name, source in inputs.items():
        materials.connect_material_expressions(source, '', node, pin_name)
    return node


def finish(material, **outputs):
    for name, node in outputs.items():
        materials.connect_material_property(node, '', getattr(unreal.MaterialProperty, 'MP_' + name.upper()))
    materials.recompile_material(material)
    assets.save_loaded_asset(material)
    return material


def plain(name, color, roughness=0.85, glow=None):
    m = new_material(name)
    outputs = dict(base_color=constant(m, color), roughness=constant(m, roughness))
    if glow:
        outputs['emissive_color'] = constant(m, glow)
    return finish(m, **outputs)


def snow_material():
    m = new_material('M_Snow')
    m.set_editor_property('tangent_space_normal', False)
    inputs = dict(N=materials.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS),
                  P=materials.create_material_expression(m, unreal.MaterialExpressionWorldPosition),
                  C=materials.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS))
    color, normal = (custom(m, SNOW, unreal.CustomMaterialOutputType.CMOT_FLOAT3, {**inputs, 'Mode': constant(m, mode)})
                     for mode in (0.0, 1.0))
    return finish(m, base_color=color, normal=normal, roughness=constant(m, 0.75))


def aurora_settings():
    path = '/Game/Materials/MPC_Aurora'
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    settings = tools.create_asset('MPC_Aurora', '/Game/Materials', unreal.MaterialParameterCollection,
                                  unreal.MaterialParameterCollectionFactoryNew())
    strength = unreal.CollectionScalarParameter()
    strength.set_editor_property('parameter_name', 'Strength')
    strength.set_editor_property('default_value', 1.0)
    settings.set_editor_property('scalar_parameters', [strength])
    assets.save_loaded_asset(settings)
    return settings


def weather_settings():
    path = '/Game/Materials/MPC_Weather'
    settings = unreal.load_asset(path) if assets.does_asset_exist(path) else None
    settings = settings or tools.create_asset('MPC_Weather', '/Game/Materials', unreal.MaterialParameterCollection,
                                              unreal.MaterialParameterCollectionFactoryNew())

    # Parameters that are already there keep their identity, otherwise the materials that use them break.
    for kind, field, names in (
            (unreal.CollectionScalarParameter, 'scalar_parameters', ('Snow', 'CloudBrightness', 'AuroraTime', 'AuroraStrength', 'AuroraBurst', 'ShootingStar', 'Reindeer')),
            (unreal.CollectionVectorParameter, 'vector_parameters', ('Drift', 'ShootingStarHead', 'ShootingStarTail', 'ReindeerForward', 'ReindeerRight', 'ReindeerUp'))):
        parameters = list(settings.get_editor_property(field))
        there = [str(p.get_editor_property('parameter_name')) for p in parameters]
        for name in names:
            if name not in there:
                parameter = kind()
                parameter.set_editor_property('parameter_name', name)
                parameters.append(parameter)
        settings.set_editor_property(field, parameters)
    assets.save_loaded_asset(settings)
    return settings


WEATHER = weather_settings()


def weather_node(material, name, is_vector=False):
    node = materials.create_material_expression(material, unreal.MaterialExpressionCollectionParameter)
    node.set_editor_property('collection', WEATHER)
    node.set_editor_property('parameter_name', name)
    if not is_vector:
        return node
    mask = materials.create_material_expression(material, unreal.MaterialExpressionComponentMask)
    for channel, keep in dict(r=True, g=True, b=True, a=False).items():
        mask.set_editor_property(channel, keep)
    materials.connect_material_expressions(node, '', mask, '')
    return mask


def aurora_node(material, direction, steps):
    strength = materials.create_material_expression(material, unreal.MaterialExpressionCollectionParameter)
    strength.set_editor_property('collection', aurora_settings())
    strength.set_editor_property('parameter_name', 'Strength')
    return custom(material, AURORA, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                  {'D': direction, 'T': weather_node(material, 'AuroraTime'), 'Strength': strength,
                   'Mood': weather_node(material, 'AuroraStrength'), 'Burst': weather_node(material, 'AuroraBurst'),
                   'Steps': constant(material, float(steps))})


def view_direction(material, code, **inputs):
    position = materials.create_material_expression(material, unreal.MaterialExpressionWorldPosition)
    camera = materials.create_material_expression(material, unreal.MaterialExpressionCameraPositionWS)
    return custom(material, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'P': position, 'C': camera, **inputs})


def aurora_material():
    m = new_material('M_Aurora')
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property('two_sided', True)
    direction = view_direction(m, 'return normalize(P - C);')
    drawing = materials.create_material_expression(m, unreal.MaterialExpressionTextureObject)
    drawing.set_editor_property('texture', texture('T_Reindeer', unreal.TextureCompressionSettings.TC_GRAYSCALE, False, '/Game/Sky'))
    drawing.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    light = custom(m, '''
float3 way = Head - Tail;
float along = saturate(dot(D - Tail, way) / max(dot(way, way), 1e-6));
float off = length(D - Tail - along * way) / (0.0007 + 0.0009 * along);
float3 light = Aurora;
float facing = dot(D, Forward);
if (Reindeer > 0 && facing > 0.4) {
  float2 at = 2 / (1 + facing) * degrees(float2(dot(D, Right), dot(D, Up)));
  float2 uv = float2(at.x + 40, 28 - at.y) / float2(72, 52);
  if (all(uv > 0) && all(uv < 1)) light += float3(0.45, 0.76, 1) * pow(Drawing.SampleLevel(DrawingSampler, uv, 0).r, 1.4) * Reindeer * 0.05;
}
return light + float3(0.85, 0.95, 1) * exp(-off * off) * along * along * Star * 0.9;''',
                   unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                   {'D': direction, 'Aurora': aurora_node(m, direction, 56), 'Drawing': drawing,
                    'Reindeer': weather_node(m, 'Reindeer'), 'Forward': weather_node(m, 'ReindeerForward', True),
                    'Right': weather_node(m, 'ReindeerRight', True), 'Up': weather_node(m, 'ReindeerUp', True), 'Star': weather_node(m, 'ShootingStar'),
                    'Head': weather_node(m, 'ShootingStarHead', True), 'Tail': weather_node(m, 'ShootingStarTail', True)})
    return finish(m, emissive_color=light)


def water_material():
    m = new_material('M_Water')
    m.set_editor_property('tangent_space_normal', False)
    position = materials.create_material_expression(m, unreal.MaterialExpressionWorldPosition)
    camera = materials.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS)
    time = materials.create_material_expression(m, unreal.MaterialExpressionTime)
    normal = custom(m, '''
float2 p = P.xy * 0.01, slope = 0;
float2 dirs[5] = {float2(0.8,0.6), float2(-0.5,0.87), float2(0.96,-0.28), float2(0.1,1), float2(-0.9,-0.44)};
for (int i = 0; i < 5; i++) {
  float k = 0.35 * pow(1.9, i);
  slope += 1.4 * dirs[i] * cos(dot(p, dirs[i]) * k + T * sqrt(9.8 * k) * 0.55 + i * 2.1) * 0.011;
}
slope *= saturate(30000 / (length(P - C) + 1));
return normalize(float3(-slope, 1));''',
                    unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'P': position, 'C': camera, 'T': time})
    mirrored = view_direction(m, 'float3 r = reflect(normalize(P - C), N); r.z = abs(r.z); return r;', N=normal)
    facing = view_direction(m, '''
float3 v = normalize(P - C), r = reflect(v, N);
float fresnel = 0.02 + 0.98 * pow(1 - saturate(dot(-v, N)), 5);
float azimuth = degrees(abs(atan2(r.y, r.x)));
float horizon = lerp(0, 32, smoothstep(5, 48, azimuth));
return fresnel * smoothstep(horizon - 2, horizon + 4, degrees(asin(saturate(r.z)))) * (1 - 0.95 * smoothstep(0.1, 0.7, Snow));''',
                            N=normal, Snow=weather_node(m, 'Snow'))
    glow = materials.create_material_expression(m, unreal.MaterialExpressionMultiply)
    materials.connect_material_expressions(aurora_node(m, mirrored, 28), '', glow, 'A')
    materials.connect_material_expressions(facing, '', glow, 'B')
    return finish(m, emissive_color=glow, base_color=constant(m, (0.004, 0.010, 0.014)), roughness=constant(m, 0.06),
                  specular=constant(m, 0.5), normal=normal)


def place(label, mesh, material, location, size, yaw=0.0, roll=0.0):
    """Location and size in metres."""
    actor = actors.spawn_actor_from_object(mesh, unreal.Vector(*location) * 100, unreal.Rotator(roll, 0, yaw))
    actor.set_actor_scale3d(unreal.Vector(*size))
    actor.static_mesh_component.set_material(0, material)
    actor.set_actor_label(label)
    return actor


def add_run_key():
    path = '/Game/Input/Actions/IA_Run'
    run = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        'IA_Run', '/Game/Input/Actions', unreal.InputAction, unreal.InputAction_Factory())
    assets.save_loaded_asset(run)
    mapping = unreal.load_asset('/Game/Input/IMC_Default')
    mapping.unmap_all_keys_from_action(run)
    key = unreal.Key()
    key.import_text('LeftShift')
    mapping.map_key(run, key)
    # map_key does not mark the asset as changed, so a plain save skips it.
    assets.save_loaded_asset(mapping, only_if_is_dirty=False)
    path = '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'
    character = unreal.get_default_object(unreal.load_class(None, path + '.BP_ThirdPersonCharacter_C'))
    character.set_editor_property('run_action', run)
    assets.save_asset(path, only_if_is_dirty=False)


def import_sounds():
    folder = os.path.join(PROJECT, 'Intermediate/Sounds')
    sounds = {}
    for file in sorted(os.listdir(folder)):
        task = unreal.AssetImportTask()
        for name, value in dict(filename=os.path.join(folder, file), destination_path='/Game/Sounds',
                                automated=True, replace_existing=True, save=False).items():
            task.set_editor_property(name, value)
        tools.import_asset_tasks([task])
        name = file.removesuffix('.wav')
        sounds[name] = unreal.load_asset(f'/Game/Sounds/{name}')
        sounds[name].set_editor_property('looping', name in ('Wind', 'Water', 'Fire', 'Breath'))
        assets.save_loaded_asset(sounds[name], only_if_is_dirty=False)
    return sounds


def add_footsteps(sounds):
    path = '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'
    character = unreal.get_default_object(unreal.load_class(None, path + '.BP_ThirdPersonCharacter_C'))
    for setting, prefix in (('snow_steps', 'SnowStep'), ('wood_steps', 'WoodStep'),
                            ('water_steps', 'WaterStep'), ('swim_strokes', 'SwimStroke')):
        character.set_editor_property(setting, [s for name, s in sounds.items() if name.startswith(prefix)])
    character.set_editor_property('breath_sound', sounds['Breath'])
    assets.save_asset(path, only_if_is_dirty=False)


def build_sound(sounds):
    def play(label, sound, location, volume, pitch=1.0):
        actor = actors.spawn_actor_from_class(unreal.AmbientSound, unreal.Vector(*location) * 100)
        actor.set_actor_label(label)
        audio = actor.audio_component
        audio.set_sound(sound)
        audio.set_editor_property('volume_multiplier', volume)
        audio.set_editor_property('pitch_multiplier', pitch)
        return audio

    play('Wind', sounds['Wind'], (-385, 0, 10), 0.35).set_editor_property('allow_spatialization', False)
    # Different pitches keep the copies of one recording from lining up.
    for x, y, pitch in ((-305, -14, 0.94), (-302, 16, 1.07), (-272, -2, 1.0), (-242, 3, 0.88)):
        audio = play('Water', sounds['Water'], (x, y, 0.2), 0.5, pitch)
        falloff = unreal.SoundAttenuationSettings()
        falloff.set_editor_property('attenuation_shape_extents', unreal.Vector(400, 0, 0))
        falloff.set_editor_property('falloff_distance', 7000)
        falloff.set_editor_property('distance_algorithm', unreal.AttenuationDistanceModel.NATURAL_SOUND)
        audio.set_editor_property('override_attenuation', True)
        audio.set_editor_property('attenuation_overrides', falloff)


def import_file(file, folder, name=None):
    task = unreal.AssetImportTask()
    name = name or os.path.splitext(os.path.basename(file))[0]
    for key, value in dict(filename=file, destination_path=folder, destination_name=name,
                           automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    return unreal.load_asset(f'{folder}/{name}')


def texture(name, compression, srgb, folder='/Game/Trees'):
    result = import_file(os.path.join(PROJECT, 'Art', name + '.png'), folder)
    result.set_editor_property('compression_settings', compression)
    result.set_editor_property('srgb', srgb)
    assets.save_loaded_asset(result, only_if_is_dirty=False)
    return result


def sample(material, image, kind):
    node = materials.create_material_expression(material, unreal.MaterialExpressionTextureSample)
    node.set_editor_property('texture', image)
    node.set_editor_property('sampler_type', kind)
    return node


def bough_material():
    color = texture('T_Bough', unreal.TextureCompressionSettings.TC_DEFAULT, True)
    snow = texture('T_BoughSnow', unreal.TextureCompressionSettings.TC_MASKS, False)
    # Keeps far branches from thinning out to nothing.
    color.set_editor_property('do_scale_mips_for_alpha_coverage', True)
    color.set_editor_property('alpha_coverage_thresholds', unreal.Vector4(0, 0, 0, 0.4))
    assets.save_loaded_asset(color, only_if_is_dirty=False)
    m = new_material('M_Bough')
    materials.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property('two_sided', True)
    m.set_editor_property('opacity_mask_clip_value', 0.4)
    needles = sample(m, color, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    mask = sample(m, snow, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    side = materials.create_material_expression(m, unreal.MaterialExpressionTwoSidedSign)
    position = materials.create_material_expression(m, unreal.MaterialExpressionWorldPosition)
    root = materials.create_material_expression(m, unreal.MaterialExpressionObjectPositionWS)
    time = materials.create_material_expression(m, unreal.MaterialExpressionTime)
    facing = materials.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS)
    look = {'Needles': needles, 'Mask': mask, 'Side': side, 'N': facing}
    base = custom(m, 'return lerp(Needles * 0.75, float3(0.82, 0.86, 0.92), Mask.b * (N.z < 0.5 ? 0.4 : Side > 0 ? 1 : 0.12));',
                  unreal.CustomMaterialOutputType.CMOT_FLOAT3, look)
    through = custom(m, 'return Needles * 0.35 * (1 - Mask.b);', unreal.CustomMaterialOutputType.CMOT_FLOAT3, look)
    # Stands in for moonlight bounced off the snow, because Lumen is off (see DefaultEngine.ini).
    fill = custom(m, 'return Base * float3(0.9, 1, 1.0) * 0.011;', unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'Base': base})
    normal = custom(m, 'return normalize(float3(Mask.rg * 2 - 1, 1));', unreal.CustomMaterialOutputType.CMOT_FLOAT3, look)
    sway = custom(m, """
float height = max(0, P.z - R.z) / 1000;
float phase = dot(R.xy, float2(0.0013, 0.0021));
float bend = height * height * (2.2 * sin(T * 0.7 + phase) + 1.1 * sin(T * 1.9 + phase * 2.3));
float flutter = 0.5 * sin(T * 3.1 + dot(P, float3(0.021, 0.017, 0.013)));
return float3(bend, bend * 0.5, flutter);""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'P': position, 'R': root, 'T': time})
    materials.connect_material_property(needles, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    return finish(m, base_color=base, emissive_color=fill, subsurface_color=through, normal=normal, roughness=constant(m, 0.85),
                  specular=constant(m, 0.2), world_position_offset=sway)


def bark_material():
    m = new_material('M_Bark')
    materials.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    color = sample(m, texture('T_Bark', unreal.TextureCompressionSettings.TC_DEFAULT, True), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    normal = sample(m, texture('T_BarkNormal', unreal.TextureCompressionSettings.TC_NORMALMAP, False),
                    unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    return finish(m, base_color=color, normal=normal, roughness=constant(m, 0.9))


def plant_forest():
    folder = os.path.join(PROJECT, 'Intermediate/Trees')
    looks = {'Bough': bough_material(), 'Bark': bark_material()}
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    with open(os.path.join(folder, 'forest.json')) as f:
        forest = json.load(f)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    for kind in range(3):
        name = f'Spruce{kind + 1}'
        if assets.does_asset_exist(f'/Game/Trees/{name}'):
            assets.delete_asset(f'/Game/Trees/{name}')
        mesh = import_file(os.path.join(folder, name + '_0.obj'), '/Game/Trees', name)
        nanite = mesh.get_editor_property('nanite_settings')
        nanite.set_editor_property('enabled', False)
        meshes.set_nanite_settings(mesh, nanite)
        for level in (1, 2):
            meshes.import_lod(mesh, level, os.path.join(folder, f'{name}_{level}.obj'))
        for i, slot in enumerate(mesh.static_materials):
            mesh.set_material(i, looks['Bark' if 'Bark' in str(slot.material_slot_name) else 'Bough'])
        meshes.set_lod_screen_sizes(mesh, [1.0, 0.22, 0.07])
        # Only the trunk is solid, so you can brush through the branches.
        meshes.remove_collisions(mesh)
        trunk = unreal.KSphylElem()
        for key, value in dict(center=unreal.Vector(0, 0, 200), radius=(17, 13, 8)[kind], length=400).items():
            trunk.set_editor_property(key, value)
        body = mesh.get_editor_property('body_setup')
        shapes = body.get_editor_property('agg_geom')
        shapes.set_editor_property('sphyl_elems', [trunk])
        body.set_editor_property('agg_geom', shapes)
        assets.save_loaded_asset(mesh, only_if_is_dirty=False)
        unreal.log_warning(f'{name}: {mesh.get_num_lods()} levels, {[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]} '
                           f'{[str(s.material_slot_name) for s in mesh.static_materials]} {mesh.get_bounding_box().max}')
        path = f'/Game/Trees/FT_{name}'
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        plant = tools.create_asset(f'FT_{name}', '/Game/Trees', unreal.FoliageType_InstancedStaticMesh, unreal.FoliageType_InstancedStaticMeshFactory())
        plant.set_editor_property('mesh', mesh)
        solid = plant.get_editor_property('body_instance')
        solid.import_text(solid.export_text().replace('CollisionEnabled=NoCollision', 'CollisionEnabled=QueryAndPhysics'))
        solid.set_editor_property('collision_profile_name', 'BlockAll')
        plant.set_editor_property('body_instance', solid)
        assets.save_loaded_asset(plant, only_if_is_dirty=False)
        spots = [unreal.Transform(unreal.Vector(x * 100, y * 100, z * 100), unreal.Rotator(0, 0, turn), unreal.Vector(size, size, size))
                 for x, y, z, turn, size, k in forest if k == kind]
        unreal.InstancedFoliageActor.add_instances(world, plant, spots)


def build_land(snow):
    landscape = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    spacing = terrain.SPACING * 100
    land = landscape.create_landscape(unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0),
                                      unreal.Vector(spacing, spacing, terrain.MAX_HEIGHT * 100 / 256),
                                      unreal.IntPoint(32, 32), 1, 63, snow)
    landscape.import_heightmap_from_file(land, 'Layer', os.path.join(PROJECT, 'Intermediate/fjord.r16'))
    land.set_actor_label('Land')
    # Its shadow in the light of lamps is striped, and hides the glow of the campfire.
    land.set_editor_property('cast_shadow', False)
    for part in land.get_components_by_class(unreal.LandscapeComponent):
        part.set_cast_shadow(False)


def build_shore(red, wood, trim, snow, window):
    ground = terrain.height(-395, 12)
    x, y = -395, 12
    place('CabinWalls', CUBE, red, (x, y, ground + 1.5), (6, 5, 3.2))
    for side in (-1, 1):
        place('CabinRoof', CUBE, snow, (x, y + side * 1.55, ground + 4.0), (6.8, 3.7, 0.25), roll=side * 35)
    place('CabinGable', CUBE, red, (x, y, ground + 3.5), (5.9, 2.4, 1.2))
    place('CabinChimney', CUBE, trim, (x - 1.5, y + 0.8, ground + 5.2), (0.6, 0.6, 1.4))
    for offset in (-1.4, 1.4):
        place('CabinWindow', CUBE, window, (x + 3.0, y + offset, ground + 1.8), (0.06, 0.9, 1.0))
        place('CabinFrame', CUBE, trim, (x + 2.98, y + offset, ground + 1.8), (0.06, 1.1, 1.2))
    place('CabinDoor', CUBE, trim, (x, y - 2.5, ground + 1.1), (1.0, 0.08, 2.1))
    lamp = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x + 4.0, y, ground + 1.9) * 100)
    lamp.set_actor_label('CabinGlow')
    light = lamp.point_light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property('intensity_units', unreal.LightUnits.LUMENS)
    light.set_intensity(40)
    light.set_editor_property('use_temperature', True)
    light.set_editor_property('temperature', 2300)
    light.set_attenuation_radius(3500)
    light.set_editor_property('source_radius', 40)

    deck = 1.1
    start, end = -320, -238
    count = end - start
    for i in range(count * 3):
        place('PierPlank', CUBE, wood, (start + i / 3 + 0.16, 0, deck), (0.30, 2.6, 0.08))
    for i in range(0, count + 1, 6):
        for side in (-1.2, 1.2):
            place('PierPost', CUBE, wood, (start + i, side, deck - 2.2), (0.22, 0.22, 5.0))


def build_sky():
    sky = actors.spawn_actor_from_class(unreal.CelestialVaultDaySequenceActor, unreal.Vector(0, 0, 0))
    sky.set_actor_label('Sky')
    for name, value in dict(year=2026, month=unreal.Month.DECEMBER, day=19, gmt_time_zone=1.0,
                            latitude=69.65, longitude=18.96, north_offset=90.0, moon_scale=1.0).items():
        sky.set_editor_property(name, value)
    for name, hours in dict(initial_time_of_day=21.0, time_per_cycle=24.0).items():
        value = unreal.DaySequenceTime()
        value.import_text(f'(Hours={int(hours)},Minutes=0,Seconds=0)')
        sky.set_editor_property(name, value)
    sky.set_time_of_day_preview(21.0)
    sky.get_editor_property('volumetric_cloud_component').set_visibility(False)
    sky.get_editor_property('exponential_height_fog_component').set_editor_property('enable_volumetric_fog', False)
    fog = sky.get_editor_property('exponential_height_fog_component')
    fog.set_fog_density(fog.get_editor_property('fog_density') * 0.4)
    # The plugin names its star material by an old path that packaged games cannot follow.
    if assets.does_asset_exist('/Game/Materials/MI_Stars'):
        assets.delete_asset('/Game/Materials/MI_Stars')
    star_material = tools.create_asset('MI_Stars', '/Game/Materials', unreal.MaterialInstanceConstant,
                                       unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(
        star_material, unreal.load_asset('/CelestialVault/Materials/MI_Stars_EnergyConservative'))
    assets.save_loaded_asset(star_material)
    stars = next(c for c in sky.get_components_by_class(unreal.InstancedStaticMeshComponent) if c.get_name() == 'Stars')
    stars.set_material(0, star_material)
    camera = sky.get_editor_property('global_post_process_volume')
    settings = camera.get_editor_property('settings')
    settings.set_editor_property('override_auto_exposure_bias', True)
    settings.set_editor_property('auto_exposure_bias', 1.3)
    camera.set_editor_property('settings', settings)


def cloud_material():
    m = new_material('M_Clouds')
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('two_sided', True)
    clouds = custom(m, CLOUDS, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                    {'D': view_direction(m, 'return normalize(P - C);'), 'Snow': weather_node(m, 'Snow'),
                     'Brightness': weather_node(m, 'CloudBrightness'),
                     'T': materials.create_material_expression(m, unreal.MaterialExpressionTime)})
    return finish(m, emissive_color=custom(m, 'return Clouds.rgb;', unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'Clouds': clouds}),
                  opacity=custom(m, 'return Clouds.a;', unreal.CustomMaterialOutputType.CMOT_FLOAT1, {'Clouds': clouds}))


def flake_material(name, spread, size):
    m = new_material(name)
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('two_sided', True)
    # Drawn after the image smoothing, which would smear dots this small. That pass has no depth test, so the shader does it.
    m.set_editor_property('translucency_pass', unreal.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR)
    lamp = (-391.0 * 100, 12.0 * 100, (terrain.height(-395, 12) + 1.9) * 100)
    inputs = dict(P=materials.create_material_expression(m, unreal.MaterialExpressionWorldPosition),
                  C=materials.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS),
                  UV=materials.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate),
                  T=materials.create_material_expression(m, unreal.MaterialExpressionTime),
                  Snow=weather_node(m, 'Snow'), Drift=weather_node(m, 'Drift', True),
                  Spread=constant(m, spread), Size=constant(m, size))
    move, light, cover = (part.split('\n', 1)[1] for part in FLAKES.split('// ---')[1:])
    pixel = dict(P=inputs['P'], C=inputs['C'], UV=inputs['UV'], Spread=inputs['Spread'], Size=inputs['Size'],
                 Depth=materials.create_material_expression(m, unreal.MaterialExpressionSceneDepth))
    return finish(m, world_position_offset=custom(m, move, unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs),
                  emissive_color=custom(m, light, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                                        {'P': inputs['P'], 'Lamp': constant(m, lamp), 'Brightness': weather_node(m, 'CloudBrightness')}),
                  opacity=custom(m, cover, unreal.CustomMaterialOutputType.CMOT_FLOAT1, pixel))


def build_weather():
    clouds = place('Clouds', SPHERE, cloud_material(), (0, 0, 0), (38000, 38000, 38000))
    clouds.static_mesh_component.set_collision_profile_name('NoCollision')
    clouds.static_mesh_component.set_editor_property('cast_shadow', False)
    # In front of the aurora, the stars and the Moon, behind the flakes.
    clouds.static_mesh_component.set_editor_property('translucency_sort_priority', 50)
    mesh = import_file(os.path.join(PROJECT, 'Intermediate/Weather/Flakes.obj'), '/Game/Weather', 'Flakes')
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', False)
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, nanite)
    # The shader moves the flakes to wherever the player is, so they must never be culled.
    for side in ('positive_bounds_extension', 'negative_bounds_extension'):
        mesh.set_editor_property(side, unreal.Vector(2000000, 2000000, 2000000))
    assets.save_loaded_asset(mesh, only_if_is_dirty=False)
    for name, spread, size in (('Near', 0.8, 1.5), ('Mid', 2.0, 2.4), ('Far', 5.0, 5.0)):
        flakes = place(f'Snowfall{name}', mesh, flake_material(f'M_Snowfall{name}', spread, size), (0, 0, 0), (1, 1, 1))
        flakes.static_mesh_component.set_collision_profile_name('NoCollision')
        flakes.static_mesh_component.set_editor_property('cast_shadow', False)
        flakes.static_mesh_component.set_editor_property('translucency_sort_priority', 100)


def flame_materials(fire):
    """The flames at two depths, the sparks and the glowing ash."""
    stand, burn, rise, ash = (part.split('\n', 1)[1] for part in FLAMES.split('// ---')[1:])
    vector, spot = unreal.CustomMaterialOutputType.CMOT_FLOAT3, tuple(v * 100 for v in fire)

    def glowing(name):
        m = new_material(name)
        m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
        m.set_editor_property('two_sided', True)
        return m, dict(P=materials.create_material_expression(m, unreal.MaterialExpressionWorldPosition),
                       C=materials.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS),
                       UV=materials.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate),
                       T=materials.create_material_expression(m, unreal.MaterialExpressionTime), Fire=constant(m, spot))

    result = []
    for name, near in (('M_FlameBack', -12.0), ('M_FlameFront', 14.0)):
        m, inputs = glowing(name)
        depth = constant(m, near)
        result.append(finish(m, world_position_offset=custom(m, stand, vector, {**{k: inputs[k] for k in ('P', 'C', 'UV', 'Fire')}, 'Near': depth}),
                             emissive_color=custom(m, burn, vector, {'UV': inputs['UV'], 'T': inputs['T'], 'Near': depth})))
    m, inputs = glowing('M_Sparks')
    result.append(finish(m, world_position_offset=custom(m, rise, vector, inputs), emissive_color=custom(
        m, 'return float3(1, 0.36, 0.06) * 1.6 * saturate(1 - 2 * length(UV - 0.5));', vector, {'UV': inputs['UV']})))
    m, inputs = glowing('M_Ash')
    result.append(finish(m, emissive_color=custom(m, ash, vector, {k: inputs[k] for k in ('P', 'T', 'Fire')})))
    return result


def build_camp(wood, sounds):
    x, y = -384, 10
    fire = (x, y, terrain.height(x, y))
    cloth = {name: plain(f'M_{name}', color, rough) for name, color, rough in (
        ('Parka', (0.42, 0.17, 0.025), 0.75), ('Fur', (0.42, 0.34, 0.25), 0.95), ('Scarf', (0.28, 0.025, 0.02), 0.95),
        ('Trousers', (0.03, 0.035, 0.05), 0.9), ('Boots', (0.075, 0.04, 0.02), 0.7), ('Mittens', (0.28, 0.025, 0.02), 0.95),
        ('Skin', (0.50, 0.27, 0.18), 0.6), ('Eyes', (0.02, 0.012, 0.01), 0.8),
        ('Hat', (0.05, 0.09, 0.16), 0.95), ('Kayak', (0.30, 0.025, 0.015), 0.35), ('Rim', (0.02, 0.02, 0.022), 0.6),
        ('Paddle', (0.32, 0.2, 0.08), 0.5), ('Stone', (0.16, 0.16, 0.17), 0.9), ('Charred', (0.025, 0.018, 0.015), 0.95))}
    cloth['Wood'] = wood
    cloth['Ember'] = plain('M_Ember', (0.05, 0.02, 0.01), glow=(1.2, 0.22, 0.03))

    def shape(name):
        mesh = import_file(os.path.join(PROJECT, 'Art', name + '.obj'), '/Game/Camp', name)
        nanite = mesh.get_editor_property('nanite_settings')
        nanite.set_editor_property('enabled', False)
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        editor.set_nanite_settings(mesh, nanite)
        for i, slot in enumerate(mesh.get_editor_property('static_materials')):
            material = cloth.get(str(slot.get_editor_property('imported_material_slot_name')))
            if material:
                mesh.set_material(i, material)
        assets.save_loaded_asset(mesh, only_if_is_dirty=False)
        return mesh

    def put(label, mesh, spot, yaw=0.0):
        actor = actors.spawn_actor_from_object(mesh, unreal.Vector(*spot) * 100, unreal.Rotator(0, 0, yaw))
        actor.set_actor_label(label)
        return actor

    def seat(spot, yaw):
        actor = actors.spawn_actor_from_class(unreal.SkyDreamerSeat, unreal.Vector(*spot) * 100, unreal.Rotator(0, 0, yaw))
        actor.set_actor_label('Seat')

    figure = [shape('Sitter' + part) for part in ('Legs', 'Body', 'Head', 'Arms', 'Stick', 'Paddle')]
    path = '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'
    unreal.get_default_object(unreal.load_class(None, path + '.BP_ThirdPersonCharacter_C')).set_editor_property('sitter_meshes', figure)
    assets.save_asset(path, only_if_is_dirty=False)

    put('Campfire', shape('Campfire'), fire).static_mesh_component.set_collision_profile_name('BlockAll')
    spots = [('Log', x - 2.1, y, 0.0), ('Chair', x - 1.02, y + 1.84, -61.0)]
    log, chair = shape('Log'), shape('Chair')
    for (name, sx, sy, yaw), mesh in zip(spots, (log, chair)):
        put(name, mesh, (sx, sy, terrain.height(sx, sy)), yaw)
        seat((sx, sy, terrain.height(sx, sy)), yaw)

    # The lookout at the top of the trail up the mountain, facing down the fjord.
    lx, ly, lz = terrain.LOOKOUT
    view = math.degrees(math.atan2(-ly, 300 - lx))
    ahead = lambda d, side=0.0: (lx + d * math.cos(math.radians(view)) - side * math.sin(math.radians(view)),
                                 ly + d * math.sin(math.radians(view)) + side * math.cos(math.radians(view)))
    rest = ahead(terrain.LOOKOUT_RADIUS - 1.2)
    put('Boulder', shape('Boulder'), (*rest, terrain.height(*rest) - 0.02), view)
    seat((*rest, terrain.height(*rest) - 0.02), view)
    pile = ahead(-2.0, -3.5)
    put('Cairn', shape('Cairn'), (*pile, terrain.height(*pile) - 0.1), 30.0).static_mesh_component.set_collision_profile_name('BlockAll')

    end, deck = -240.0, 1.14
    # The kayak waits beside the end of the pier, facing out over the fjord.
    kayak = actors.spawn_actor_from_class(unreal.SkyDreamerKayak, unreal.Vector(end - 3.5, 2.7, 0.02) * 100, unreal.Rotator(0, 0, 4))
    kayak.set_actor_label('Kayak')
    kayak.get_components_by_class(unreal.StaticMeshComponent)[0].set_static_mesh(shape('Kayak'))
    kayak.set_editor_property('strokes', [s for name, s in sounds.items() if name.startswith('PaddleStroke')])
    place('Bench', CUBE, wood, (end, 0, deck + 0.41), (0.42, 1.7, 0.06))
    for side in (-0.7, 0.7):
        place('BenchLeg', CUBE, wood, (end, side, deck + 0.19), (0.34, 0.08, 0.38))
    seat((end, 0, deck), 0.0)

    back, front, sparks, ash = flame_materials(fire)
    pieces = [place(f'Flame{i}', PLANE, m, (x, y, fire[2] + 0.6), (1.5, 1.5, 1)) for i, m in enumerate((back, front))]
    pieces.append(place('Ash', PLANE, ash, (x, y, fire[2] + 0.09), (0.8, 0.8, 1)))
    pieces.append(place('Sparks', shape('Sparks'), sparks, fire, (1, 1, 1)))
    for piece in pieces:
        piece.static_mesh_component.set_collision_profile_name('NoCollision')
        piece.static_mesh_component.set_editor_property('cast_shadow', False)
        piece.static_mesh_component.set_editor_property('bounds_scale', 4.0)
    light = actors.spawn_actor_from_class(unreal.SkyDreamerCampfire, unreal.Vector(x, y, fire[2] + 0.62) * 100)
    light.set_actor_label('CampfireLight')

    crackle = actors.spawn_actor_from_class(unreal.AmbientSound, unreal.Vector(x, y, fire[2] + 0.4) * 100)
    crackle.set_actor_label('CampfireSound')
    crackle.audio_component.set_sound(sounds['Fire'])
    crackle.audio_component.set_editor_property('volume_multiplier', 0.55)
    falloff = unreal.SoundAttenuationSettings()
    falloff.set_editor_property('attenuation_shape_extents', unreal.Vector(250, 0, 0))
    falloff.set_editor_property('falloff_distance', 3000)
    falloff.set_editor_property('distance_algorithm', unreal.AttenuationDistanceModel.NATURAL_SOUND)
    crackle.audio_component.set_editor_property('override_attenuation', True)
    crackle.audio_component.set_editor_property('attenuation_overrides', falloff)


def build_aurora():
    dome = place('Aurora', SPHERE, aurora_material(), (0, 0, 0), (40000, 40000, 40000))
    dome.static_mesh_component.set_collision_profile_name('NoCollision')
    dome.static_mesh_component.set_editor_property('cast_shadow', False)
    # Drawn first, otherwise it hides the Moon.
    dome.static_mesh_component.set_editor_property('translucency_sort_priority', -10)
    glow = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(0, -62, 180))
    glow.set_actor_label('AuroraGlow')
    light = glow.get_component_by_class(unreal.DirectionalLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_intensity(0.012)
    light.set_light_color(unreal.LinearColor(0.25, 1.0, 0.5))
    light.set_editor_property('cast_shadows', False)
    light.set_editor_property('atmosphere_sun_light', False)


add_run_key()
sounds = import_sounds()
add_footsteps(sounds)
snow = snow_material()
water = water_material()
red = plain('M_CabinRed', (0.22, 0.018, 0.012))
wood = plain('M_Wood', (0.075, 0.055, 0.042))
trim = plain('M_Trim', (0.5, 0.48, 0.44))
window = plain('M_Window', (0.1, 0.06, 0.02), glow=(1.0, 0.42, 0.12))

if assets.does_asset_exist(MAP):
    assets.delete_asset(MAP)
levels.new_level(MAP)
build_land(snow)
plant_forest()
sea = place('Sea', PLANE, water, (0, 0, 0), (60000, 60000, 1))
sea.static_mesh_component.set_collision_profile_name('NoCollision')
build_shore(red, wood, trim, snow, window)
build_camp(wood, sounds)
build_sky()
build_aurora()
build_weather()
build_sound(sounds)
start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-385, 4, terrain.height(-385, 4) + 1.2) * 100)
start.set_actor_label('PlayerStart')
levels.save_current_level()
unreal.log_warning('FJORD BUILT')
