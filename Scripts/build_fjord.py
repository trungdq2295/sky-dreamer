"""Builds /Game/Maps/Fjord from scratch. Run through Scripts/build_fjord.sh."""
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


def aurora_node(material, direction, steps):
    strength = materials.create_material_expression(material, unreal.MaterialExpressionCollectionParameter)
    strength.set_editor_property('collection', aurora_settings())
    strength.set_editor_property('parameter_name', 'Strength')
    time = materials.create_material_expression(material, unreal.MaterialExpressionTime)
    return custom(material, AURORA, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                  {'D': direction, 'T': time, 'Strength': strength, 'Steps': constant(material, float(steps))})


def view_direction(material, code, **inputs):
    position = materials.create_material_expression(material, unreal.MaterialExpressionWorldPosition)
    camera = materials.create_material_expression(material, unreal.MaterialExpressionCameraPositionWS)
    return custom(material, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, {'P': position, 'C': camera, **inputs})


def aurora_material():
    m = new_material('M_Aurora')
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property('two_sided', True)
    return finish(m, emissive_color=aurora_node(m, view_direction(m, 'return normalize(P - C);'), 56))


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
return fresnel * smoothstep(horizon - 2, horizon + 4, degrees(asin(saturate(r.z))));''', N=normal)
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
        sounds[name].set_editor_property('looping', name in ('Wind', 'Water'))
        assets.save_loaded_asset(sounds[name], only_if_is_dirty=False)
    return sounds


def add_footsteps(sounds):
    path = '/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'
    character = unreal.get_default_object(unreal.load_class(None, path + '.BP_ThirdPersonCharacter_C'))
    for setting, prefix in (('snow_steps', 'SnowStep'), ('wood_steps', 'WoodStep')):
        character.set_editor_property(setting, [s for name, s in sounds.items() if name.startswith(prefix)])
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

    play('Wind', sounds['Wind'], (-385, 0, 10), 0.28).set_editor_property('allow_spatialization', False)
    # Different pitches keep the copies of one recording from lining up.
    for x, y, pitch in ((-305, -14, 0.94), (-302, 16, 1.07), (-272, -2, 1.0), (-242, 3, 0.88)):
        audio = play('Water', sounds['Water'], (x, y, 0.2), 0.5, pitch)
        falloff = unreal.SoundAttenuationSettings()
        falloff.set_editor_property('attenuation_shape_extents', unreal.Vector(400, 0, 0))
        falloff.set_editor_property('falloff_distance', 7000)
        falloff.set_editor_property('distance_algorithm', unreal.AttenuationDistanceModel.NATURAL_SOUND)
        audio.set_editor_property('override_attenuation', True)
        audio.set_editor_property('attenuation_overrides', falloff)


def build_land(snow):
    landscape = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    spacing = terrain.SPACING * 100
    land = landscape.create_landscape(unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0),
                                      unreal.Vector(spacing, spacing, terrain.MAX_HEIGHT * 100 / 256),
                                      unreal.IntPoint(32, 32), 1, 63, snow)
    landscape.import_heightmap_from_file(land, 'Layer', os.path.join(PROJECT, 'Intermediate/fjord.r16'))
    land.set_actor_label('Land')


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
place('Sea', PLANE, water, (0, 0, 0), (60000, 60000, 1))
build_shore(red, wood, trim, snow, window)
build_sky()
build_aurora()
build_sound(sounds)
start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-385, 4, terrain.height(-385, 4) + 1.2) * 100)
start.set_actor_label('PlayerStart')
levels.save_current_level()
unreal.log_warning('FJORD BUILT')
