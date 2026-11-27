"""Dress the route with crystal growths owned by the main guarded crystals."""
import math
import random

import unreal


# Trail shoulders in metres, with target shard heights in centimetres.
TRAIL_GROWTHS = (
    ((23,-9,66),(11,-1,60),(1,-2,83),(-10,8,75),(-21,16,93),
     (-30,18,107),(-32,7,84),(-41,16,69)),
    ((-49,27,59),(-56,43,76),(-63,51,88),(-56,57,63),(-56,64,101),
     (-51,73,93),(-43,75,89),(-39,65,78),(-34,74,66)),
    ((3,74,60),(12,61,76),(18,69,81),(24,64,87),(27,52,71),
     (29,63,99),(32,54,101),(34,64,106),(36,53,98),(39,66,121),
     (42,52,103),(46,65,97),(52,72,74),(47,56,95),
     (61,34,63),(68,33,76),(74,36,85)),
)

# Horizontal rays hit the exposed rock around the mouth, including its overhang.
GROTTO_GROWTHS = (
    (49,46,98),(51,49,113),(53,51,128),(54,47,75),(55,53,119),
    (56,50,79),(57,55,118),(58,53,95),(59,55,129),(60,54,112),
    (61,56,103),(62,53,119),(63,51,85),(64,55,129),(65,48,108),
    (66,52,83),(67,55,120),(68,49,90),(70,54,98),(71,51,88),
)


def growth_halo_material(folder):
    assets = unreal.EditorAssetLibrary
    materials = unreal.MaterialEditingLibrary
    path = folder+'/M_MT_CrystalGrowthHalo'
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if mat and materials.get_material_property_input_node(mat,unreal.MaterialProperty.MP_OPACITY):
        return mat

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if mat:
        materials.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_MT_CrystalGrowthHalo',folder,unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    inputs = (
        ('UV',unreal.MaterialExpressionTextureCoordinate),
        ('Normal',unreal.MaterialExpressionPixelNormalWS),
        ('ViewDirection',unreal.MaterialExpressionCameraVectorWS),
    )
    falloff = materials.create_material_expression(mat,unreal.MaterialExpressionCustom,-380,100)
    falloff.set_editor_property('description','Soft radial falloff weighted by view angle')
    falloff.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for name,_ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    falloff.set_editor_property('inputs',pins)
    falloff.set_editor_property('code','''
float2 Offset = 2.0 * UV - 1.0;
float Radius = saturate(1.0 - dot(Offset, Offset));
float Facing = dot(Normal, ViewDirection);
return 0.23 * Radius * Radius * Radius * Facing * Facing;
''')
    for index,(name,kind) in enumerate(inputs):
        source = materials.create_material_expression(mat,kind,-690,index*155)
        assert materials.connect_material_expressions(source,'',falloff,name)
    tint = materials.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-370,-95)
    tint.set_editor_property('constant',unreal.LinearColor(1.35,.13,3.2,1.))
    assert materials.connect_material_property(tint,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert materials.connect_material_property(falloff,'',unreal.MaterialProperty.MP_OPACITY)
    materials.recompile_material(mat)
    assert assets.save_loaded_asset(mat,False)
    return mat


def place_crystal_growths(world, grotto, terrain, sites, growth_mesh, growth_visual=None):
    ignored = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Actor)
               if actor not in (grotto,terrain)]
    tip = growth_mesh.get_bounding_box().max.z
    assert tip > 0

    def mount(start,end,height,rng,surfaces,min_up):
        hit = unreal.SystemLibrary.line_trace_single(world,start,end,unreal.TraceTypeQuery.ECC_VISIBILITY,
            True,ignored,unreal.DrawDebugTrace.NONE,False)
        values = hit.to_tuple()
        if not values[0] or values[9] not in surfaces:
            return None
        point,normal = values[5],values[7]
        if normal.z < min_up:
            return None
        outward = normal if normal.z < .55 else normal*.40+unreal.Vector(0,0,.60)
        alignment = unreal.MathLibrary.make_rot_from_z(outward)
        rotation = unreal.MathLibrary.compose_rotators(unreal.Rotator(yaw=rng.uniform(-180,180)),alignment)
        vertical = height/tip
        width = vertical*rng.uniform(.89,1.24)
        return unreal.Transform(location=point-normal*(6+height*.07),rotation=rotation,
                                scale=unreal.Vector(width,width,vertical))

    def place_at(x,y,height,rng):
        return mount(unreal.Vector(x*100,y*100,9200),unreal.Vector(x*100,y*100,-5500),
                     height,rng,(grotto,terrain),.25)

    counts = []
    for index,(site,stations) in enumerate(zip(sites,TRAIL_GROWTHS,strict=True)):
        rng = random.Random(417+index)
        transforms = []
        for x,y,height in stations:
            lead = place_at(x,y,height,rng)
            if not lead:
                continue
            transforms.append(lead)
            angle = rng.uniform(0,math.tau)
            for offset in (0,2.4):
                radius = rng.uniform(.54,.93)
                shard = place_at(x+radius*math.cos(angle+offset),y+radius*math.sin(angle+offset),
                                 height*rng.uniform(.40,.68),rng)
                if shard and abs(shard.translation.z-lead.translation.z)<95:
                    transforms.append(shard)
        if index == 2:
            for y,z,height in GROTTO_GROWTHS:
                lead = mount(unreal.Vector(2150,y*100,z*100),unreal.Vector(5500,y*100,z*100),
                             height,rng,(grotto,),-1.)
                if lead:
                    transforms.append(lead)

        debris = []
        for transform in transforms:
            piece = unreal.Transform(location=transform.translation,scale=transform.scale3d*.9)
            piece.set_editor_property('rotation',transform.rotation)
            debris.append(piece)
        site.modify()
        for component,asset,placements in ((site.crystal_growths,growth_visual or growth_mesh,transforms),
                                            (site.crystal_growth_rubble,site.rubble.static_mesh,debris)):
            component.modify()
            component.set_static_mesh(asset)
            component.clear_instances()
            component.add_instances(placements,False,True,False)
        counts.append(len(transforms))
    return counts
