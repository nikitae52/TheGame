"""Dress the existing battle arena using the Frostbound Overlook concept.

Run in Unreal Editor with L_BattleConstructorTest open. Generated meshes are
imported into BattleConstructor/Frostbound. The original ground stays as the
flat collision surface used by the hex grid.
"""

import math
import random
import shutil
from pathlib import Path

import unreal


ROOT = '/Game/BattleConstructor/Frostbound'
MT = '/Game/Prototype/MountainTraverse'
FOREST = '/Game/Stylized_Spruce_Forest/Meshes'
ARENA = '/Game/BattleConstructor/Maps/L_BattleConstructorTest'
V = unreal.Vector
TAU = math.tau
SAMPLES = 192


def cross(a, b):
    return a[0]*b[1] - a[1]*b[0]


def hull(points):
    def half(order):
        chain = []
        for p in order:
            while len(chain) > 1:
                a, b = chain[-2:]
                if cross((b[0]-a[0], b[1]-a[1]), (p[0]-a[0], p[1]-a[1])) > .0001:
                    break
                chain.pop()
            chain.append(p)
        return chain

    ordered = sorted(set(points))
    return half(ordered)[:-1] + half(reversed(ordered))[:-1]


def board_polygon(grid):
    size = grid.get_editor_property('HexSize') + 2.0
    width = math.sqrt(3)*size
    transform = grid.get_actor_transform()
    corners = []
    for q in range(grid.get_editor_property('GridWidth')):
        for row in range(grid.get_editor_property('GridHeight')):
            r = row - (q >> 1)
            for corner in range(6):
                angle = math.radians(30 + 60*corner)
                point = transform.transform_location(V(
                    (q+r*.5)*width + size*math.cos(angle),
                    r*1.5*size + size*math.sin(angle), 0))
                corners.append((point.x, point.y))
    center = tuple((min(values)+max(values))*.5 for values in zip(*corners))
    return center, hull([(x-center[0],y-center[1]) for x,y in corners])


class MeshSource:
    def __init__(self):
        self.vertices = []
        self.faces = []

    def point(self, x, y, z):
        self.vertices.append((x, y, z))
        return len(self.vertices)

    def face(self, *indices):
        for index in range(1,len(indices)-1):
            self.faces.append((indices[0],indices[index],indices[index+1]))

    def write(self, file):
        # Match the Y-flip of the project's original terrain OBJ exports.
        with file.open('w', encoding='ascii') as out:
            out.write(f'o {file.stem}\n')
            for x,y,z in self.vertices:
                out.write(f'v {x:.5f} {-y:.5f} {z:.5f}\n')
            for x,y,z in self.vertices:
                out.write(f'vt {x/400:.5f} {-y/400+z/600:.5f}\n')
            out.write('s 1\n')
            for a,b,c in self.faces:
                out.write(f'f {a}/{a} {c}/{c} {b}/{b}\n')


class Overlook:
    def __init__(self, polygon):
        self.edges = []
        for a,b in zip(polygon,polygon[1:]+polygon[:1]):
            edge = (b[0]-a[0],b[1]-a[1])
            self.edges.append((edge,cross(edge,a)))

    def field_radius(self, a):
        direction = (math.cos(a),math.sin(a))
        return min(offset/cross(edge,direction) for edge,offset in self.edges
                   if cross(edge,direction) < -.001)

    def margin(self, a):
        return (485 + 235*max(0.,-math.cos(a)) + 290*max(0.,-math.sin(a))**4
                + 53*math.sin(5*a+.6) + 27*math.sin(11*a))

    def shoulder(self, a, distance):
        if distance <= 155:
            return -1.2
        edge = self.margin(a)
        t = min(1.,(distance-155)/(edge-155))
        drift = 51 + 33*math.sin(3*a+.6) + 22*math.cos(7*a-1.6)
        return -1.2 + drift*math.sin(math.pi*t) - (22+17*math.sin(9*a))*t**4

    def terrain(self):
        mesh = MeshSource()
        center = mesh.point(0,0,-1.2)
        rings = [[] for _ in range(10)]
        for step in range(SAMPLES):
            a = step*TAU/SAMPLES
            x,y = math.cos(a),math.sin(a)
            board = self.field_radius(a)
            margin = self.margin(a)
            stratum = math.sin(13*a+.4) + .36*math.sin(27*a)
            slope = max(0.,-x)**5
            layout = [
                (board*.58,-1.2),
                (board+155,-1.2),
                (board+margin*.57,self.shoulder(a,margin*.57)),
                (board+margin-40,self.shoulder(a,margin-40)),
                (board+margin,self.shoulder(a,margin)),
                (board+margin+45+25*stratum+145*slope,-110-32*stratum),
                (board+margin+155+84*stratum+430*slope,-496-104*stratum),
                (board+margin+350+146*stratum+810*slope,-1150-158*stratum),
                (board+margin+1160+138*stratum,-2280-136*stratum),
                (board+margin+2700+130*stratum,-5100),
            ]
            for ring,(radius,z) in zip(rings,layout):
                ring.append(mesh.point(radius*x,radius*y,z))
        for i in range(SAMPLES):
            j = (i+1)%SAMPLES
            mesh.face(center,rings[0][i],rings[0][j])
            for inner,outer in zip(rings,rings[1:]):
                mesh.face(inner[i],outer[i],outer[j],inner[j])
        return mesh

    def field(self):
        mesh = MeshSource()
        center = mesh.point(0,0,-.55)
        edge = []
        for i in range(SAMPLES):
            a = i*TAU/SAMPLES
            r = sum(self.field_radius(a+k*.013) for k in range(-4,5))/9 + 86
            edge.append(mesh.point(r*math.cos(a),r*math.sin(a),-.55))
        for a,b in zip(edge,edge[1:]+edge[:1]):
            mesh.face(center,a,b)
        return mesh

    def inlay(self):
        mesh = MeshSource()
        smoothed = []
        for i in range(SAMPLES):
            a = i*TAU/SAMPLES
            # Round the decorative contour. The playable outline remains the runtime grid.
            smoothed.append(sum(self.field_radius(a+k*.013) for k in range(-4,5))/9 + 103)
        for i in range(SAMPLES):
            a,b = i*TAU/SAMPLES,(i+1)*TAU/SAMPLES
            for shift,width in ((0,6.0),(21,3.8)):
                ra,rb = smoothed[i]+shift,smoothed[(i+1)%SAMPLES]+shift
                mesh.face(mesh.point(ra*math.cos(a),ra*math.sin(a),1.6),
                          mesh.point((ra+width)*math.cos(a),(ra+width)*math.sin(a),1.6),
                          mesh.point((rb+width)*math.cos(b),(rb+width)*math.sin(b),1.6),
                          mesh.point(rb*math.cos(b),rb*math.sin(b),1.6))
        for a in (0,math.pi*.5,math.pi,math.pi*1.5):
            r = smoothed[round(a*SAMPLES/TAU)] + 13
            # Two concentric diamonds and side ticks at the four compass points.
            for size,stroke in ((29,4),(12,3)):
                for step in range(4):
                    points = [(size,0),(0,size*.76),(-size,0),(0,-size*.76)]
                    p,q = points[step],points[(step+1)%4]
                    def rotated(x,y):
                        return mesh.point((r+x)*math.cos(a)-y*math.sin(a),
                                          (r+x)*math.sin(a)+y*math.cos(a),2.1)
                    mesh.face(rotated(p[0],p[1]),rotated(q[0],q[1]),
                              rotated(q[0]*(1-stroke/size),q[1]*(1-stroke/size)),
                              rotated(p[0]*(1-stroke/size),p[1]*(1-stroke/size)))
        return mesh


def ruined_gate():
    mesh = MeshSource()
    rng = random.Random(48)
    def masonry(polygon,depth):
        front = [mesh.point(-depth*.5,y,z) for y,z in polygon]
        back = [mesh.point(depth*.5,y,z) for y,z in polygon]
        mesh.face(*reversed(front))
        mesh.face(*back)
        for i in range(len(front)):
            j = (i+1)%len(front)
            mesh.face(front[i],front[j],back[j],back[i])

    for side in (-1,1):
        for column, (z,height,width,depth) in enumerate((
                (0,26,82,92),(28,47,63,69),(77,44,61,72),(123,44,60,67),(169,21,76,80))):
            y = side*115 + rng.uniform(-5,5)
            a,b = y-width/2, y+width/2
            bevel = 4+(column%3)
            masonry([(a+bevel,z),(b-bevel,z),(b,z+bevel),(b,z+height-bevel),
                     (b-bevel,z+height),(a+bevel,z+height),(a,z+height-bevel),(a,z+bevel)],depth)
    for i in range(9):
        a = i*math.pi/9 + .008
        b = (i+1)*math.pi/9 - .008
        outer = 151 + rng.uniform(-4,5)
        vertices = [(outer*math.cos(a),190+outer*.73*math.sin(a)),
                    (outer*math.cos(b),190+outer*.73*math.sin(b)),
                    (85*math.cos(b),190+85*.73*math.sin(b)),
                    (85*math.cos(a),190+85*.73*math.sin(a))]
        masonry(vertices,67+rng.uniform(-7,8))
    return mesh


class ArenaEditor:
    def __init__(self):
        self.levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = self.editor.get_editor_world()
        assert self.world.get_path_name().split('.')[0] == ARENA and not self.levels.is_in_play_in_editor()
        self.scene = {actor.get_actor_label():actor for actor in self.actors.get_all_level_actors()}
        self.assets = unreal.EditorAssetLibrary
        self.tools = unreal.AssetToolsHelpers.get_asset_tools()
        self.materials = unreal.MaterialEditingLibrary
        project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
        self.output = project/'Saved/ArenaDesign'
        self.output.mkdir(parents=True,exist_ok=True)
        backup = self.output/'L_BattleConstructorTest_before_frostbound.umap'
        if not backup.exists():
            shutil.copy2(project/'Content/BattleConstructor/Maps/L_BattleConstructorTest.umap',backup)

    def load(self, path):
        item = self.assets.load_asset(path)
        assert item,path
        return item

    def mesh_asset(self, name, geometry, material):
        file = self.output/(name+'.obj')
        geometry.write(file)
        options = unreal.FbxImportUI()
        options.set_editor_property('automated_import_should_detect_type',False)
        options.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_STATIC_MESH)
        options.set_editor_property('import_materials',False)
        options.set_editor_property('import_textures',False)
        settings = options.static_mesh_import_data
        settings.set_editor_property('auto_generate_collision',False)
        settings.set_editor_property('combine_meshes',True)
        settings.set_editor_property('generate_lightmap_u_vs',False)
        task = unreal.AssetImportTask()
        for key,value in dict(filename=str(file), destination_path=ROOT, options=options,
                              automated=True, replace_existing=True, save=False).items():
            task.set_editor_property(key,value)
        self.tools.import_asset_tasks([task])
        mesh, = task.get_objects()
        assert isinstance(mesh,unreal.StaticMesh) and mesh.get_name()==name,name
        for i,_ in enumerate(mesh.get_editor_property('static_materials')):
            mesh.set_material(i,material)
        assert self.assets.save_loaded_asset(mesh,False)
        return mesh

    def color_material(self, name, color, glow, metallic, roughness):
        path = ROOT+'/'+name
        material = self.assets.load_asset(path) if self.assets.does_asset_exist(path) else None
        material = material or self.tools.create_asset(name,ROOT,unreal.Material,unreal.MaterialFactoryNew())
        material.set_editor_property('two_sided',True)
        for value,prop,y in ((color,unreal.MaterialProperty.MP_BASE_COLOR,0),
                             (glow,unreal.MaterialProperty.MP_EMISSIVE_COLOR,115),
                             (metallic,unreal.MaterialProperty.MP_METALLIC,210),
                             (roughness,unreal.MaterialProperty.MP_ROUGHNESS,285)):
            node_class = unreal.MaterialExpressionConstant3Vector if isinstance(value,tuple) else unreal.MaterialExpressionConstant
            node = (self.materials.get_material_property_input_node(material,prop)
                    or self.materials.create_material_expression(material,node_class,-350,y))
            if isinstance(value,tuple):
                node.set_editor_property('constant',unreal.LinearColor(*value,1.0))
            else:
                node.set_editor_property('r',value)
            assert self.materials.connect_material_property(node,'',prop)
        self.materials.recompile_material(material)
        assert self.assets.save_loaded_asset(material,False)
        return material

    def sky_material(self):
        path = ROOT+'/M_FA_BrightOvercast'
        if self.assets.does_asset_exist(path):
            return self.load(path)
        material = self.assets.duplicate_asset(MT+'/Winter/M_MT_OvercastSky',path)
        morning = self.load(MT+'/Winter/T_MT_MorningSky')
        for cls in (unreal.MaterialExpressionTextureSample,unreal.MaterialExpressionTextureObject):
            for node in unreal.ObjectIterator(cls):
                if node.get_outer() == material:
                    original = node.get_editor_property('texture')
                    if original and original.get_name() == 'T_MT_OvercastSky':
                        node.set_editor_property('texture',morning)
        self.materials.recompile_material(material)
        assert self.assets.save_loaded_asset(material,False)
        return material

    def field_material(self):
        path = ROOT+'/M_FA_Trodden_Snow'
        material = self.load(path) if self.assets.does_asset_exist(path) else None
        if material:
            normal = self.materials.get_material_property_input_node(material,unreal.MaterialProperty.MP_NORMAL)
            if isinstance(normal,unreal.MaterialExpressionTextureSample):
                self.connect_snow_normal(material,normal)
                self.materials.recompile_material(material)
                assert self.assets.save_loaded_asset(material,False)
            return material
        material = self.tools.create_asset('M_FA_Trodden_Snow',ROOT,unreal.Material,unreal.MaterialFactoryNew())
        textures = '/Game/Stylized_Spruce_Forest/Textures/Landscape/Snow/'
        def node(cls,x,y):
            return self.materials.create_material_expression(material,cls,x,y)
        albedo = node(unreal.MaterialExpressionTextureSample,-510,-75)
        albedo.set_editor_property('texture',self.load(textures+'T_Snow_Albedo'))
        normal = node(unreal.MaterialExpressionTextureSample,-520,160)
        normal.set_editor_property('texture',self.load(textures+'T_Snow_Normal'))
        tint = node(unreal.MaterialExpressionConstant3Vector,-465,40)
        tint.set_editor_property('constant',unreal.LinearColor(.49,.59,.72,1.))
        blend = node(unreal.MaterialExpressionMultiply,-215,-55)
        assert self.materials.connect_material_expressions(albedo,'RGB',blend,'A')
        assert self.materials.connect_material_expressions(tint,'',blend,'B')
        assert self.materials.connect_material_property(blend,'',unreal.MaterialProperty.MP_BASE_COLOR)
        self.connect_snow_normal(material,normal)
        rough = node(unreal.MaterialExpressionConstant,-330,255)
        rough.set_editor_property('r',.88)
        assert self.materials.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
        self.materials.recompile_material(material)
        assert self.assets.save_loaded_asset(material,False)
        return material

    def connect_snow_normal(self, material, texture_sample):
        texture_sample.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        decode = self.materials.create_material_expression(material,unreal.MaterialExpressionConstantBiasScale,-220,160)
        decode.set_editor_property('bias',-.5)
        decode.set_editor_property('scale',2.)
        assert self.materials.connect_material_expressions(texture_sample,'RGB',decode,'')
        assert self.materials.connect_material_property(decode,'',unreal.MaterialProperty.MP_NORMAL)

    def winter_foliage(self):
        name = 'BP_FA_WinterFoliage'
        path = ROOT+'/'+name
        collection_path = '/Game/Stylized_Spruce_Forest/MPC/MPC_Global'
        if self.assets.does_asset_exist(path):
            blueprint = self.load(path)
        else:
            factory = unreal.BlueprintFactory()
            factory.set_editor_property('parent_class',unreal.Actor.static_class())
            blueprint = self.tools.create_asset(name,ROOT,unreal.Blueprint,factory)
            library = unreal.BlueprintEditorLibrary
            for name in ('UserConstructionScript','EventGraph'):
                graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(blueprint,name)
                title = 'Construction Script' if name == 'UserConstructionScript' else 'Event BeginPlay'
                event = next(node for node in graph.list_all_nodes() if node.get_node_title()==title)
                call = graph.add_call_function_node('/Script/Engine.KismetMaterialLibrary.SetScalarParameterValue')
                call.set_node_pos(unreal.IntPoint(280,0))
                assert call.find_input_pin('Collection').set_pin_value(collection_path+'.MPC_Global')
                assert call.find_input_pin('ParameterName').set_pin_value('Winter')
                assert call.find_input_pin('ParameterValue').set_pin_value('1.0')
                assert event.find_output_pin('then').try_create_connection(call.find_input_pin('execute'))
            library.compile_blueprint(blueprint)
            assert self.assets.save_loaded_asset(blueprint,False)
        if 'FA_Winter_Foliage' not in self.scene:
            actor = self.actors.spawn_actor_from_class(blueprint.generated_class(),V())
            assert actor
            actor.set_actor_label('FA_Winter_Foliage')
            actor.set_folder_path('Frostbound Overlook/04 Atmosphere')
        unreal.MaterialLibrary.set_scalar_parameter_value(self.world,self.load(collection_path),'Winter',1.)

    def place(self, cls, label, position, yaw=0., group='01 Battlefield'):
        position = V(*position)
        rotation = unreal.Rotator(yaw=yaw)
        actor = self.scene.get(label)
        if actor is None:
            actor = self.actors.spawn_actor_from_class(cls,position,rotation)
            self.scene[label] = actor
        assert isinstance(actor,cls),label
        actor.modify()
        actor.set_actor_label(label)
        actor.set_folder_path('Frostbound Overlook/'+group)
        actor.set_actor_location_and_rotation(position,rotation,False,True)
        return actor

    @staticmethod
    def decorate(component, shadows=True):
        component.modify()
        component.set_collision_profile_name('NoCollision')
        component.set_editor_property('generate_overlap_events',False)
        component.set_editor_property('can_ever_affect_navigation',False)
        component.set_editor_property('cast_shadow',shadows)

    def prop(self, label, mesh, point, size=(1.,1.,1.), yaw=0, group='02 Landmarks', material=None, shadows=True):
        actor = self.place(unreal.StaticMeshActor,label,point,yaw,group)
        actor.set_actor_scale3d(V(*size))
        component = actor.static_mesh_component
        component.set_static_mesh(mesh)
        component.set_visibility(True)
        self.decorate(component,shadows)
        if material:
            component.set_material(0,material)
        return actor

    def landscape(self, overlook, center, snow, brass):
        origin = (*center,0.)
        shelf = self.mesh_asset('SM_FA_Overlook',overlook.terrain(),snow)
        field = self.mesh_asset('SM_FA_Field',overlook.field(),self.field_material())
        perimeter = self.mesh_asset('SM_FA_Inlay',overlook.inlay(),brass)
        self.prop('FA_Sculpted_Ridge',shelf,origin,group='01 Battlefield')
        self.prop('FA_Trodden_Snow',field,origin,group='01 Battlefield',shadows=False)
        self.prop('FA_Field_Inlay',perimeter,origin,group='01 Battlefield',shadows=False)
        far = self.load(MT+'/Meshes/SM_MT_ValleyAndRanges')
        material = self.load(MT+'/Winter/M_MT_DistantSnow')
        self.prop('FA_Valley_Floor',self.load('/Engine/BasicShapes/Plane'),(12000.,0.,-6550.),
                  (1250.,1250.,1.),group='03 Valley',material=material,shadows=False)
        return self.prop('FA_Valley_And_Ranges',far,(-4500,1600,-3680),(.88,.9,.51),
                         group='03 Valley',material=material,shadows=False)

    def landmarks(self, overlook, center, stone):
        def place(label,mesh,a,d,height,yaw=0.,sink=0.):
            bound = mesh.get_bounding_box()
            scale = height/(bound.max.z-bound.min.z)
            radius = overlook.field_radius(a)+d
            return self.prop(label,mesh,(center[0]+radius*math.cos(a),center[1]+radius*math.sin(a),
                                         overlook.shoulder(a,d) - bound.min.z*scale - sink),
                             (scale,scale,scale),yaw)

        ruin = self.mesh_asset('SM_FA_Watchgate',ruined_gate(),stone)
        a = -1.32
        place('FA_Ruined_Watchgate',ruin,a,overlook.margin(a)-148,315.,-16.,17.)
        banner = self.load(MT+'/Camp/blue_banner_3d_model')
        for i,a in enumerate((-.98,.73),1):
            place(f'FA_Watch_Banner_{i:02}',banner,a,overlook.margin(a)-54,168.,27.-i*24,9.)

        rock_paths = [FOREST+f'/Rocks/SM_Small_Rock_0{i}' for i in range(1,4)]
        rocks = [self.load(path) for path in rock_paths]
        bush = self.load(FOREST+'/Plants/SM_Dry_Bush_01')
        rng = random.Random(198)
        rock_angles = [a+rng.uniform(-.20,.20) for a,count in
                       ((-2.81,5),(-1.78,8),(-.69,6),(.27,5),(1.41,7),(2.55,5)) for _ in range(count)]
        for i,a in enumerate(rock_angles):
            d = max(210.,overlook.margin(a)-rng.uniform(52,252))
            rock = place(f'FA_Rim_Stone_{i:02}',rocks[i%3],a,d,rng.uniform(26,113),rng.uniform(0,360),15.)
            rock.static_mesh_component.set_material(0,snow_material(self))
        for i in range(18):
            a = (i+rng.uniform(-.30,.30))*TAU/18
            d = overlook.margin(a)-rng.uniform(90,148)
            place(f'FA_Winter_Brush_{i:02}',bush,a,d,rng.uniform(48,85),rng.uniform(0,360),4.)

        # Trees step down below the shelf. Terrain and ornaments remain clear from the orbit camera.
        trees = [self.load(FOREST+f'/Trees/SM_Spruce_0{i}') for i in (1,2,4,6)]
        for i,a in enumerate((-2.94,-2.62,-2.29,-1.96,-1.72,-1.54,-1.40,-1.13,-.97,
                               .59,.84,1.15,1.42,1.65,1.84,2.13,2.40,2.67,2.93,3.15)):
            edge = overlook.field_radius(a)+overlook.margin(a)
            distance = rng.uniform(58,175)
            radius = edge+distance
            z = -165 - distance*1.52 + 180*max(0.,-math.cos(a))**4
            height = rng.uniform(455,665)
            mesh = trees[i%len(trees)]
            box = mesh.get_bounding_box()
            scale = height/(box.max.z-box.min.z)
            spruce = self.prop(f'FA_Ledge_Spruce_{i:02}',mesh,
                               (center[0]+radius*math.cos(a),center[1]+radius*math.sin(a),z-box.min.z*scale),
                               (scale,scale,scale),rng.uniform(0,360),group='02 Landmarks')
            spruce.static_mesh_component.set_forced_lod_model(1)

        cliff = self.load('/Game/RocksPackDEMO/Environment/Rocks/SM_RockPack_Cliff_07_B')
        cliff_alt = self.load('/Game/RocksPackDEMO/Environment/Rocks/SM_RockPack_Cliff_07_D')
        for i,a in enumerate((-.94,-.66,-.41,-.09,.17,.41,.69,.97,1.19)):
            radius = overlook.field_radius(a)+overlook.margin(a)+94 + rng.uniform(-17,42)
            self.prop(f'FA_Cliff_Outcrop_{i:02}',cliff if i%2 else cliff_alt,
                      (center[0]+radius*math.cos(a),center[1]+radius*math.sin(a),-390-rng.uniform(0,134)),
                      (rng.uniform(.39,.65),rng.uniform(.36,.58),rng.uniform(.60,.91)),math.degrees(a)+rng.uniform(-28,33),
                      group='03 Valley',material=snow_material(self),shadows=False)

    def forest(self, valley):
        parent = self.place(unreal.StaticMeshActor,'FA_Valley_Forest',(0.,0.,0.),group='03 Valley')
        self.decorate(parent.static_mesh_component,False)
        instancing = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        component = parent.get_component_by_class(unreal.HierarchicalInstancedStaticMeshComponent)
        if not component:
            handles = instancing.k2_gather_subobject_data_for_instance(parent)
            parameters = unreal.AddNewSubobjectParams()
            parameters.set_editor_property('parent_handle',handles[0])
            parameters.set_editor_property('new_class',unreal.HierarchicalInstancedStaticMeshComponent.static_class())
            handle,error = instancing.add_new_subobject(parameters)
            assert not str(error),str(error)
            data = instancing.k2_find_subobject_data_from_handle(handle)
            component = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)
        assert isinstance(component,unreal.HierarchicalInstancedStaticMeshComponent)
        component.modify()
        component.set_static_mesh(self.load(MT+'/Winter/SM_MT_DistantSpruce'))
        self.decorate(component,False)
        component.clear_instances()
        valley.static_mesh_component.set_collision_profile_name('BlockAll')
        ignored = [a for a in self.scene.values() if a!=valley]
        clusters = [
            (3600,-2850,960,1100,40),(5100,-120,1100,1550,62),(4900,3200,1800,1200,55),
            (8200,-3150,2000,1100,70),(10100,1300,1700,2200,92),(13700,5900,2700,1450,67),
            (16100,-5300,2200,2350,80),(18000,450,1900,2450,64),(22600,3600,2900,2400,54),
            (4600,5500,1900,1650,65),(7800,6850,2400,1800,70),(10200,8800,2000,1800,72),
        ]
        rng = random.Random(433)
        for cx,cy,sx,sy,count in clusters:
            for _ in range(count):
                x = rng.gauss(cx,sx*.61)
                y = rng.gauss(cy,sy*.61)
                if x < 2800:
                    continue
                hit = unreal.SystemLibrary.line_trace_single(
                    self.world,V(x,y,30000),V(x,y,-15000),unreal.TraceTypeQuery.ECC_VISIBILITY,
                    True,ignored,unreal.DrawDebugTrace.NONE,False)
                if not hit or hit.to_tuple()[9]!=valley or hit.to_tuple()[6].z < .68:
                    continue
                point = hit.to_tuple()[5]
                if point.z > -700:
                    continue
                scale = rng.uniform(.72,1.35)
                transform = unreal.Transform()
                transform.set_editor_property('translation',point-V(0,0,24))
                transform.set_editor_property('rotation',unreal.Rotator(yaw=rng.uniform(0,360)).quaternion())
                transform.set_editor_property('scale3d',V(scale,scale,scale))
                component.add_instance(transform)
        self.decorate(valley.static_mesh_component,False)
        print('Valley forest instances',component.get_instance_count())
        assert component.get_instance_count()>150

    def lighting(self):
        sphere = self.load('/Engine/MapTemplates/Sky/SM_SkySphere')
        self.prop('FA_Cloudbreak_Sky',sphere,(0.,0.,0.),(125,125,125),
                  group='04 Atmosphere',material=self.sky_material(),shadows=False)
        sun = self.scene['DirectionalLight']
        sun.modify()
        sun.set_actor_rotation(unreal.Rotator(pitch=-38,yaw=153),True)
        component = sun.light_component
        component.modify()
        component.set_mobility(unreal.ComponentMobility.MOVABLE)
        component.set_intensity(2.8)
        component.set_light_color(unreal.LinearColor(1.,.965,.885,1.))
        component.set_forward_shading_priority(1)
        component.set_editor_property('light_source_angle',2.2)
        fill = self.place(unreal.DirectionalLight,'FA_Cold_Fill',(0.,0.,1200.),group='04 Atmosphere')
        fill.set_actor_rotation(unreal.Rotator(pitch=-58,yaw=-38),True)
        fill.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        fill.light_component.set_intensity(1.05)
        fill.light_component.set_light_color(unreal.LinearColor(.64,.79,1.,1.))
        fill.light_component.set_editor_property('cast_shadows',False)
        fill.light_component.set_editor_property('atmosphere_sun_light',False)
        sky = self.scene['SkyLight'].light_component
        sky.modify()
        sky.set_mobility(unreal.ComponentMobility.MOVABLE)
        sky.set_intensity(1.45)
        sky.set_editor_property('sky_distance_threshold',31000.)
        sky.set_light_color(unreal.LinearColor(.82,.91,1.,1.))
        fog = self.place(unreal.ExponentialHeightFog,'FA_Valley_Mist',(0.,0.,-1510.),group='04 Atmosphere')
        component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        component.modify()
        for key,value in dict(fog_density=.038,fog_height_falloff=.131,start_distance=1850.).items():
            component.set_editor_property(key,value)
        component.set_fog_inscattering_color(unreal.LinearColor(.38,.47,.59,1.))
        sky.recapture_sky()

    def build(self):
        grid = next(actor for actor in self.scene.values() if isinstance(actor,unreal.TGHexGridManager))
        assert grid.get_editor_property('ObstacleChance') == 0.
        center,polygon = board_polygon(grid)
        overlook = Overlook(polygon)
        snow = snow_material(self)
        brass = self.color_material('M_FA_Worn_Gold',(.58,.34,.11),(.34,.19,.055),.26,.59)
        lines = self.color_material('M_FA_Grid_Lines',(.45,.40,.34),(.21,.17,.13),0.,.9)
        stone = self.load(MT+'/Materials/M_MT_Stone')
        with unreal.ScopedEditorTransaction('Dress the Frostbound Overlook arena'):
            ground = self.scene['Constructor Test Ground'].static_mesh_component
            ground.modify()
            ground.set_visibility(False)
            grid.modify()
            pick_mesh = grid.get_editor_property('HexMeshComponent')
            pick_mesh.modify()
            pick_mesh.set_visibility(False)
            pick_mesh.set_editor_property('cast_shadow',False)
            grid_lines = grid.get_editor_property('GridLinesMeshComponent')
            grid_lines.modify()
            grid_lines.set_material(0,lines)
            valley = self.landscape(overlook,center,snow,brass)
            self.landmarks(overlook,center,stone)
            self.forest(valley)
            self.winter_foliage()
            self.lighting()
        camera = V(-3260,-1470,2080)
        self.editor.set_level_viewport_camera_info(camera,unreal.MathLibrary.find_look_at_rotation(camera,V(1050,160,-440)))
        assert self.levels.save_current_level()


def snow_material(editor):
    return editor.load(MT+'/Winter/MI_MT_PackedSnow')


if __name__ == '__main__':
    ArenaEditor().build()
