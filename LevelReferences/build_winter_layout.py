"""Generate tree and prop placements for the Mountain Traverse winter art pass."""
from collections import defaultdict
import json
import math
import random
import struct
import zlib

from build_terrain import LANDMARKS, OUT, landscape_height, route_sample, smooth


def write_png(name, size, color_type, rows):
    def chunk(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))

    (OUT/(name+'.png')).write_bytes(
        b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',size,size,8,color_type,0,0,0))
        +chunk(b'IDAT',zlib.compress(b''.join(b'\0'+row for row in rows)))+chunk(b'IEND',b''))


def export_trail_mask():
    """Soften the packed snow at the edge of the authored paths."""
    size = 512
    rows = []
    for row in range(size):
        y = -128+256*(row+.5)/size
        values = []
        for col in range(size):
            x = -128+256*(col+.5)/size
            distance,_ = route_sample(x,y)
            values.append(round(255*(1-smooth(-1.15,.9,distance))))
        rows.append(bytes(values))

    write_png('T_MT_PackedSnowMask',size,0,rows)


def export_snow_detail():
    """Bake tileable snow relief. RG stores the normal and B stores reflectance."""
    size = 512
    rng = random.Random(268)

    def noise(cells_x, cells_y):
        points = [[rng.random() for _ in range(cells_x)] for _ in range(cells_y)]

        def coordinates(pixel, count):
            cell, fraction = divmod(pixel*count,size)
            t = fraction/size
            return cell,(cell+1)%count,t*t*(3-2*t)

        columns = [coordinates(pixel,cells_x) for pixel in range(size)]
        result = []
        for y in range(size):
            y0,y1,v = coordinates(y,cells_y)
            for x0,x1,u in columns:
                low = points[y0][x0]*(1-u)+points[y0][x1]*u
                high = points[y1][x0]*(1-u)+points[y1][x1]*u
                result.append(low*(1-v)+high*v)
        return result

    clumps = noise(17,21)
    grains = noise(43,52)
    crystals = noise(106,117)
    height = [.005*clump+.004*grain+.0013*crystal
              for clump,grain,crystal in zip(clumps,grains,crystals)]
    rows = []
    # The material repeats this tile every 1.8 m. Differentiate across the wrap.
    derivative = size/(2*1.8)
    for y in range(size):
        row = bytearray()
        for x in range(size):
            i = y*size+x
            dx = (height[y*size+(x+1)%size]-height[y*size+(x-1)%size])*derivative
            dy = (height[((y+1)%size)*size+x]-height[((y-1)%size)*size+x])*derivative
            inv_length = 1/math.sqrt(1+dx*dx+dy*dy)
            reflectance = .22*clumps[i]+.51*grains[i]+.27*crystals[i]
            row.extend((round(127.5*(1-dx*inv_length)),
                        round(127.5*(1-dy*inv_length)),round(255*reflectance)))
        rows.append(row)
    write_png('T_MT_SnowSurfaceDetail',size,2,rows)


def export_distant_spruce():
    """Build an opaque silhouette with irregular branch tiers and snow caps."""
    name = 'SM_MT_DistantSpruce'
    vertices = []
    faces = defaultdict(list)
    rng = random.Random(19)

    def ring(radius, height, phase, x=0., y=0., jagged=False):
        indices = []
        for i in range(8):
            angle = i*math.tau/8+phase
            reach_scale = (.82,.98) if i%2==0 else (.58,.78)
            reach = radius*rng.uniform(*(reach_scale if jagged else (.92,1.08)))
            vertices.append((x+reach*math.cos(angle), y+reach*math.sin(angle), height+rng.uniform(-.035,.035)))
            indices.append(len(vertices))
        return indices

    def join(lower, upper, material):
        for i in range(len(lower)):
            j = (i+1)%len(lower)
            faces[material].extend(((lower[i],lower[j],upper[j]),(lower[i],upper[j],upper[i])))

    join(ring(.14,-.3,0),ring(.075,3.8,0),'Needles')
    for radius,height in [(1.48,.86),(1.24,1.60),(.96,2.35),(.72,3.07),(.52,3.68)]:
        phase = rng.uniform(0,math.tau)
        x,y = rng.uniform(-.14,.14),rng.uniform(-.14,.14)
        lower = ring(radius*.40,height+.10,phase,x,y)
        edge = ring(radius,height,phase,x,y,True)
        shoulder = ring(radius*.54,height+.35,phase,x,y)
        tip = ring(radius*.075,height+(1.23 if height>3.5 else 1.06),phase,x,y)
        join(lower,edge,'Needles')
        join(edge,shoulder,'Needles')
        join(shoulder,tip,'SnowCap')
        faces['SnowCap'].extend((tip[0],tip[i],tip[i+1]) for i in range(1,len(tip)-1))

    (OUT/'winter_spruce.mtl').write_text(
        'newmtl Needles\nKd 0.08 0.16 0.16\nnewmtl SnowCap\nKd 0.40 0.49 0.53\n',encoding='ascii')
    with (OUT/(name+'.obj')).open('w',encoding='ascii') as out:
        out.write(f'mtllib winter_spruce.mtl\no {name}\ns 1\n')
        out.writelines(f'v {x*100:.3f} {-y*100:.3f} {z*100:.3f}\n' for x,y,z in vertices)
        for material,triangles in faces.items():
            out.write(f'usemtl {material}\n')
            out.writelines(f'f {c} {b} {a}\n' for a,b,c in triangles)


def export_snow_flurry():
    """Generate tiny flakes with a random phase per flake for vertex animation."""
    name = 'SM_MT_SnowFlurry'
    rng = random.Random(64)
    vertices = []
    phases = []
    faces = []
    for _ in range(600):
        x,y = rng.uniform(21,64),rng.uniform(-48,-16)
        if (x-43)**2/22**2+(y+32)**2/16**2>1:
            continue
        z = landscape_height(x,y)[0]*100+12
        radius = rng.uniform(.55,1.32)
        angle = rng.uniform(0,math.tau)
        start = len(vertices)+1
        x,y = 100*x,100*y
        for i in range(4):
            theta = angle+i*math.tau/4
            vertices.append((x+radius*math.cos(theta),y+radius*math.sin(theta),z))
        vertices.extend(((x,y,z+radius*.72),(x,y,z-radius*.72)))
        phases.append(rng.random())
        for i in range(4):
            j = (i+1)%4
            faces.extend(((start+i,start+j,start+4),(start+j,start+i,start+5)))
    with (OUT/(name+'.obj')).open('w',encoding='ascii') as out:
        out.write(f'o {name}\n')
        out.writelines(f'v {x:.3f} {-y:.3f} {z:.3f}\n' for x,y,z in vertices)
        out.writelines(f'vt {phase:.5f} 0\n' for phase in phases)
        for index,(a,b,c) in enumerate(faces):
            uv = index//8+1
            out.write(f'f {c}/{uv} {b}/{uv} {a}/{uv}\n')


def main():
    rng = random.Random(40)
    groups = defaultdict(list)
    trees = ['SM_Spruce_01','SM_Spruce_02','SM_Spruce_04','SM_Spruce_06']

    def place(mesh, x, y, scale, kind, embed=0.):
        height = landscape_height(x,y)[0]-embed
        groups[kind+':'+mesh].append((round(x*100,2),round(y*100,2),round(height*100,2),
                                      round(rng.uniform(0,360),2),round(scale,3)))

    # Leave the trail and the open valley-facing part of the overlook clear.
    placed = []
    for cx,cy,rx,ry,count in [(27,-49,15,9,14),(37,-23,14,10,17),(39,-43,13,10,18),
                              (51,-37,9,6,9),(53,-15,8,5,8),(31,-12,10,7,7)]:
        for _ in range(count*5):
            x,y = cx+rng.uniform(-rx,rx),cy+rng.uniform(-ry,ry)
            if ((x-cx)/rx)**2+((y-cy)/ry)**2>1 or route_sample(x,y)[0]<1.4:
                continue
            if 43<x and -32<y<-20:
                continue
            if any(math.hypot(x-a,y-b)<2.9 for a,b in placed):
                continue
            z = landscape_height(x,y)[0]
            slope = abs(landscape_height(x+1,y)[0]-z)+abs(landscape_height(x,y+1)[0]-z)
            if slope>1.5:
                continue
            mesh = rng.choice(trees)
            size = rng.uniform(.48,.89)
            if rng.random()<.12:
                mesh,size = 'SM_Small_Spruce_01',rng.uniform(1.12,2.1)
            place(mesh,x,y,size,'NearTree')
            placed.append((x,y))

    # Bands of trees under the snow line frame the basin, with open snowfields between them.
    near_placed = placed
    placed = []
    for cx,cy,rx,ry,count in [(130,-93,34,75,90),(149,48,38,65,105),(222,-120,49,66,78),
                              (228,64,59,69,95),(304,-70,55,49,70),(338,60,45,71,65),
                              (210,-7,36,36,31)]:
        added = 0
        for _ in range(count*5):
            x,y = cx+rng.uniform(-rx,rx),cy+rng.uniform(-ry,ry)
            if ((x-cx)/rx)**2+((y-cy)/ry)**2>1:
                continue
            if any(math.hypot(x-a,y-b)<4.9 for a,b in placed):
                continue
            z = landscape_height(x,y)[0]
            slope = abs(landscape_height(x+2,y)[0]-z)+abs(landscape_height(x,y+2)[0]-z)
            if slope>2.4 or z>84:
                continue
            rng.choice(trees)  # Keep the existing sizes and locations of the valley stands.
            place('SM_MT_DistantSpruce',x,y,rng.uniform(.90,1.65),'FarTree')
            placed.append((x,y))
            added += 1
            if added==count:
                break

    for x,y,scale in [(34,-37,1.25),(43,-32,1.30),(48,-34,.90),(53,-31,1.6),
                      (59,-30,1.42),(57,-20,1.0),(61,-21,1.15),(46,-20,.80),
                      (29,-38,.92),(28,-31,.75),(39,-25,.85),(61,-28,1.28)]:
        place(rng.choice(['SM_RockPack_Rock_02','SM_RockPack_Rock_04','SM_RockPack_Rock_07']),x,y,scale,'Rock')
    for x,y in [(39,-31),(42,-31),(47,-21),(58,-30),(59,-21),(52,-29),(48,-34),
                (35,-36),(46,-20),(28,-37),(32,-34),(56,-21),(61,-28)]:
        place(rng.choice(['SM_Dry_Bush_01','SM_Dry_Bush_02']),x,y,rng.uniform(1.3,2.3),'Bush')

    # Stands above the camp, on the ascent and along both sides of the high trail.
    stands = [
        (-56,-78,13,13,12),(-28,-75,11,10,10),(-42,-49,13,11,13),
        (-12,-62,12,9,9),(8,-39,17,10,12),(19,-21,14,13,9),
        (6,12,19,10,12),(-24,-4,17,8,10),(-40,26,13,10,11),
        (-72,28,11,17,14),(-69,57,10,14,11),(-49,81,14,11,12),
        (-18,83,17,10,11),(-12,58,13,9,10),(13,77,13,9,12),
        (30,42,13,9,10),(49,30,8,8,8),(66,26,8,8,8),
    ]
    props = {
        'Rock': (['SM_RockPack_Rock_02','SM_RockPack_Rock_04','SM_RockPack_Rock_07'],(.52,1.6)),
        'Bush': (['SM_Dry_Bush_01','SM_Dry_Bush_02','SM_Spruce_Bush_01'],(.68,1.55)),
        'Debris': (['SM_Log_01','SM_Branch_01'],(.65,1.25)),
        'Stone': (['SM_Small_Rock_01','SM_Small_Rock_02','SM_Small_Rock_03'],(.75,1.65)),
    }
    set_pieces = ['Camp_Recruiter','Camp_DigNPC','Dig_Shelf','Encounter_A','Encounter_B',
                  'Encounter_C','Crystal_01','Crystal_02','Crystal_03','Shortcut_Bend']
    prop_placed = []
    for cx,cy,rx,ry,count in stands:
        trees_added = props_added = 0
        for _ in range(count*9):
            x,y = cx+rng.uniform(-rx,rx),cy+rng.uniform(-ry,ry)
            if ((x-cx)/rx)**2+((y-cy)/ry)**2>1 or (27<x<74 and 49<y<78):
                continue
            if any(math.dist((x,y),LANDMARKS[key][:2])<7.5 for key in set_pieces):
                continue
            clearance = route_sample(x,y)[0]
            if clearance<.72 or clearance>22:
                continue
            z = landscape_height(x,y)[0]
            slope = math.hypot(landscape_height(x+1,y)[0]-z,landscape_height(x,y+1)[0]-z)
            if slope>1.05:
                continue
            if trees_added<count and clearance>2.6 and all(math.hypot(x-a,y-b)>3.4 for a,b in near_placed):
                size = rng.uniform(.48,.93)
                mesh = rng.choice(trees)
                if rng.random()<.20:
                    mesh,size = 'SM_Small_Spruce_01',rng.uniform(1.05,1.8)
                place(mesh,x,y,size,'TrailTree')
                near_placed.append((x,y))
                trees_added += 1
            elif props_added<count-3 and clearance<10 and all(math.hypot(x-a,y-b)>1.2 for a,b in prop_placed):
                kind = rng.choices(list(props),weights=(3,4,1,5))[0]
                meshes,scales = props[kind]
                place(rng.choice(meshes),x,y,rng.uniform(*scales),kind)
                prop_placed.append((x,y))
                props_added += 1
            if trees_added==count and props_added==count-3:
                break

    def fill_foothills(stands):
        for cx,cy,rx,ry,count in stands:
            added = 0
            for _ in range(count*9):
                x,y = cx+rng.uniform(-rx,rx),cy+rng.uniform(-ry,ry)
                if ((x-cx)/rx)**2+((y-cy)/ry)**2>1:
                    continue
                if any(math.hypot(x-a,y-b)<5.8 for a,b in placed):
                    continue
                z = landscape_height(x,y)[0]
                slope = math.hypot(landscape_height(x+3,y)[0]-z,landscape_height(x,y+3)[0]-z)/3
                if slope>.56 or z>68:
                    continue
                place('SM_MT_DistantSpruce',x,y,rng.uniform(1.08,1.92),'FarTree',embed=.28)
                placed.append((x,y))
                added += 1
                if added==count:
                    break

    # Extend the valley stands along the southern basin and the far northern foothills.
    fill_foothills([
        (108,-194,31,47,38),(165,-231,42,49,49),(109,-289,40,49,39),
        (236,-251,47,52,49),(178,-333,51,54,51),(96,-369,42,49,36),
        (247,122,33,31,34),(292,150,36,31,40),(334,187,43,36,44),
        (382,157,39,30,35),(410,219,49,33,43),(326,254,36,35,29),
    ])

    # Accents on the shoulders of the route. Keep the path, overlooks and encounter pads clear.
    occupied = near_placed + [
        (x/100,y/100) for name,poses in groups.items()
        if name.split(':')[0] in props
        for x,y,*_ in poses
    ]
    shoulders = [
        (-47,-84,8,('Debris','Stone','Bush')),(-11,-100,8,('Rock','Stone','Bush')),
        (-40,-65,9,('Rock','Debris','Stone')),(-12,-52,9,('Bush','Stone','Rock')),
        (13,-47,9,('Rock','Stone','Debris')),(34,-33,8,('Bush','Debris','Stone')),
        (32,-9,9,('Rock','Stone','Bush')),(8,-2,9,('Debris','Stone','Bush')),
        (-11,5,9,('Rock','Stone','Bush')),(-45,21,9,('Debris','Rock','Stone')),
        (-60,52,10,('Rock','Stone','Bush')),(-35,73,9,('Debris','Stone','Rock')),
        (-12,73,9,('Bush','Rock','Stone')),(26,61,9,('Debris','Bush','Stone')),
        (54,23,8,('Rock','Bush','Stone')),
    ]
    for cx,cy,radius,kinds in shoulders:
        for kind in kinds:
            for _ in range(42):
                x,y = cx+rng.uniform(-radius,radius),cy+rng.uniform(-radius,radius)
                if math.hypot(x-cx,y-cy)>radius or not 1.3<route_sample(x,y)[0]<6.2:
                    continue
                if (43<x and -32<y<-20) or (27<x<74 and 49<y<78):
                    continue
                if any(math.dist((x,y),LANDMARKS[key][:2])<7.5 for key in set_pieces):
                    continue
                if any(math.hypot(x-a,y-b)<1.65 for a,b in occupied):
                    continue
                z = landscape_height(x,y)[0]
                slope = math.hypot(landscape_height(x+1,y)[0]-z,landscape_height(x,y+1)[0]-z)
                if slope>.65:
                    continue
                meshes,scales = props[kind]
                place(rng.choice(meshes),x,y,rng.uniform(*scales),kind)
                occupied.append((x,y))
                break

    # These stands are visible straight ahead from the overlook, below the high ridges.
    fill_foothills([
        (281,-18,38,32,31),(341,-52,42,31,36),(355,23,43,33,40),
        (399,-89,42,31,34),(419,-20,40,44,40),(435,58,42,32,33),
    ])
    # Beyond the playable ridge, carry the forest into the western shoulder and both end views.
    fill_foothills([
        (-132,-47,30,43,28),(-185,28,43,55,36),(-245,-32,53,53,40),
        (-283,83,49,54,33),(-340,14,36,48,25),
        (-122,-160,36,38,24),(-164,-231,46,45,30),(-72,-286,49,52,30),
        (-25,-193,45,37,28),(34,-246,43,43,27),
        (-128,157,38,37,29),(-177,222,46,49,32),(-42,171,40,34,28),
        (49,169,38,39,28),(110,211,47,42,29),
        (146,137,43,37,32),(184,-36,43,36,30),(280,64,35,34,29),
    ])

    OUT.mkdir(parents=True,exist_ok=True)
    export_distant_spruce()
    export_snow_flurry()
    export_snow_detail()
    export_trail_mask()
    (OUT/'winter_layout.json').write_text(json.dumps(groups,indent=2),encoding='utf-8')
    print({kind:sum(len(v) for k,v in groups.items() if k.split(':')[0]==kind)
           for kind in ('NearTree','TrailTree','FarTree','Rock','Bush','Debris','Stone')})


if __name__ == '__main__':
    main()
