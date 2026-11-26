"""Generate the original Mountain Traverse blockout meshes in project Saved/."""
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'Saved/MountainTraverse'
PLAYABLE_EAST = 167
LANDMARKS = {
    'Camp_Start': (-40, -91, 5), 'Camp_Recruiter': (-47, -96, 5.2),
    'Camp_DigNPC': (-25, -94, 5.2), 'Dig_Shelf': (9, -106, 7.1),
    'Encounter_A': (-24, -56, 11), 'Overlook': (47, -26, 19.2),
    'Overlook_Tip': (65, -25.5, 18.1),
    'Route_Junction': (35, -4, 22), 'Crystal_01': (-27, 10, 27),
    'Encounter_B': (-62, 39, 33), 'Crystal_02': (-44, 67, 39),
    'Encounter_C': (15, 65, 43), 'Crystal_03': (63, 67, 47),
    'Shortcut_Bend': (68, 38, 41),
}


def route_point(name, width):
    return (*LANDMARKS[name], width)


# Half widths are in metres. The shelf and junction open out and the rock passes tighten.
ROUTES = [
    [route_point('Camp_Start', 8), (-43, -75, 6, 3.0), (-36, -63, 8.4, 2.5),
     route_point('Encounter_A', 5), (-9, -51, 13.4, 3.3), (8, -51, 14.6, 2.8),
     (23, -41, 16.4, 3), (35, -32, 18.3, 3.5), route_point('Overlook', 7),
     (44, -15, 20.5, 4), route_point('Route_Junction', 5)],
    [route_point('Route_Junction', 5), (18, -5, 23.7, 3.2), (-3, 2, 25.1, 3),
     route_point('Crystal_01', 7.5), (-43, 12, 28, 3.6), (-53, 24, 30.7, 2.9),
     route_point('Encounter_B', 4.6), (-60, 52, 35.7, 2.6), route_point('Crystal_02', 7.0),
     (-25, 74, 42.8, 3.0), (-7, 71, 44.0, 3.7), route_point('Encounter_C', 6.2),
     (30, 57, 43.9, 3.2), (48, 61, 46, 3.5), route_point('Crystal_03', 6.7)],
    [route_point('Crystal_03', 6.7), (72, 56, 46.4, 3), (73, 47, 44.2, 2.8),
     route_point('Shortcut_Bend', 2.8), (65, 30, 38.5, 2.5), (54, 23, 35.8, 2.5),
     (48, 13, 32.0, 2.2), (46, 4, 28.1, 2.7), route_point('Route_Junction', 5)],
    [route_point('Camp_Recruiter', 4), route_point('Camp_Start', 8),
     route_point('Camp_DigNPC', 3.8), (-16,-99,5.6,2.2), (-7,-98,6.3,1.8),
     (2,-101,6.8,1.7), route_point('Dig_Shelf', 3.2)],
]


def smooth(a, b, value):
    t = min(1.0, max(0.0, (value - a) / (b - a)))
    return t*t*(3-2*t)


def spline(points):
    result = []
    for i in range(len(points)-1):
        a, b, c, d = (points[max(0, i-1)], points[i], points[i+1], points[min(len(points)-1, i+2)])
        count = max(4, math.ceil(math.dist(b[:2], c[:2])/1.85))
        for j in range(count):
            t = j/count
            result.append(tuple(0.5*((2*bv)+(-av+cv)*t+(2*av-5*bv+4*cv-dv)*t*t+(-av+3*bv-3*cv+dv)*t*t*t)
                                for av,bv,cv,dv in zip(a,b,c,d)))
    return result + [points[-1]]


SPLINES = [spline(route) for route in ROUTES]
SEGMENTS = []
for points in SPLINES:
    for a,b in zip(points, points[1:]):
        dx,dy=b[0]-a[0],b[1]-a[1]
        SEGMENTS.append((a,dx,dy,1/(dx*dx+dy*dy),b[2]-a[2],b[3]-a[3]))


def route_sample(x, y):
    nearest = float('inf')
    elevation, width = 0.0, 0.0
    for a,dx,dy,reciprocal,dz,dw in SEGMENTS:
        px,py=x-a[0],y-a[1]
        if abs(px)>32 or abs(py)>32:
            continue
        t=min(1.0,max(0.0,(px*dx+py*dy)*reciprocal))
        distance=(px-dx*t)**2+(py-dy*t)**2
        if distance < nearest:
            nearest=distance
            elevation=a[2]+dz*t
            width=a[3]+dw*t
    return math.sqrt(nearest)-width,elevation


def ripple(x,y):
    return (0.51*math.sin(0.13*x+0.22*y)+0.27*math.sin(-0.34*x+0.12*y)
            +0.14*math.cos(0.61*x+0.74*y)+0.08*math.sin(x*1.39-y*1.17))


def hill(x,y,cx,cy,rx,ry):
    return math.exp(-(((x-cx)/rx)**2+((y-cy)/ry)**2))


def cliff_edge(y):
    # Sliding rock shelves taper toward the overlook. Their outline has no repeating corners.
    # Carry the floor under the eastern cave wall, including the landing below the ledge.
    cave_bank=12*smooth(29,43,y)*(1-smooth(61,75,y))
    overlook_bank=5.5*(1-smooth(3,14,abs(y+25.5)))
    overlook_tip=6.5*(1-smooth(1,6,abs(y+25.5)))
    return 60 + 22*smooth(-22,64,y)+4.1*math.sin(y*0.089)+2.3*math.cos(y*0.192)+cave_bank+overlook_bank+overlook_tip


def overlook_flank_weight(y):
    # The two side views from the overlook follow the entire valley-facing ridge.
    return smooth(-157,-86,y)*(1-smooth(85,146,y))


def valley_height(x,y):
    channel=172+37*math.sin(y*0.0065)-16*math.cos(y*0.021)
    gradient = -50 + min(14, abs(x-channel)*0.065)
    return gradient + 3.7*math.sin(y*.038+x*.024)+2.8*math.sin(x*.048-y*.018)+1.5*ripple(x*.64,y*.64)


def near_height(x,y):
    distance, path_z = route_sample(x,y)
    grade = 24+0.18*y
    mass = (27*hill(x,y,-88,-17,27,95) + 19*hill(x,y,-78,-92,42,22)
            +51*hill(x,y,-48,96,48,22) +44*hill(x,y,22,30,29,27)
            +21*hill(x,y,-20,36,21,32) +12*hill(x,y,4,-81,50,17)
            +19*hill(x,y,16,92,33,20) +9*hill(x,y,8,-23,20,20))
    local_noise = ripple(x,y)
    ground = grade + mass + 3.8*local_noise + 2.6*math.sin(.057*x-.081*y)
    # Low riven rock would frame the foreground once dressed with vegetation.
    ground += 5.8*hill(x,y,48,-38,13,4) + 4.7*hill(x,y,37,-18,6,6)
    shoulder = smooth(-.25,9.8+5*(1-smooth(-52,-26,y)),distance+0.9*local_noise)
    deck = path_z+0.22*local_noise
    shelf = deck+(ground-deck)*shoulder
    platform = math.hypot((x-51)/20, (y+25.5)/11)
    lookout = 1-smooth(.78,1.22,platform)
    lookout_floor = 19.25 - (x-47)*.065 + (y+26)*.035 + .18*local_noise
    shelf += (lookout_floor-shelf)*lookout
    # The upper cave floor ends in a rock lip. The drop continues into both banks.
    lip = 48.6 + .29*math.sin(x*.53)
    shelf += 5.4*smooth(lip-.20,lip+.20,y)*smooth(35,48,x)*(1-smooth(51,67,y))
    edge = x-cliff_edge(y)+local_noise*.85
    # Two breaks in slope form a shelf above the valley and exposed rock below it.
    drop = 0.73*smooth(-0.3,3.6,edge)+0.27*smooth(3.6,17.0,edge)
    valley = valley_height(x,y)
    height=shelf + (valley-shelf)*drop
    flank = overlook_flank_weight(y)*smooth(-13,-3,edge)
    if flank>0:
        # Follow the local ridge height down to the valley on either side of the lookout.
        slope_edge = edge+1.65*math.sin(y*.23)+2.8*math.sin(y*.058+.4)+.38*local_noise
        slope_drop = smooth(-5,70,slope_edge)
        ribs = (4.3*hill(x,y,85,-40,21,5.5)+3.7*hill(x,y,92,-20,25,6.8)
                +3.1*hill(x,y,79,-8,20,6)-2.2*hill(x,y,93,-30,23,4.5)
                +2.9*math.sin(y*.12+x*.045)+1.4*math.cos(y*.27-x*.074))
        deck_weight = 1-smooth(8,21,abs(y+25.5))
        slope_top = shelf+(lookout_floor-shelf)*deck_weight
        slope = slope_top+(valley-slope_top)*slope_drop
        slope += math.sin(math.pi*slope_drop)*(ribs+1.15*local_noise)
        height += (slope-height)*flank
        drop += (slope_drop-drop)*flank
    return height, distance, drop


# Broad foothills and several off-axis peaks produce separate reads across the valley.
PEAKS = [
    (324,-164,57,109,155), (364,105,48,105,182), (398,-375,60,155,193),
    (487,296,110,142,166), (504,-74,98,160,155), (571,-289,147,156,181),
    (614,118,175,182,160), (736,-41,228,226,185), (766,378,179,157,168),
    (806,-385,200,175,178), (893,160,229,193,185), (928,-156,190,185,163),
]


def distant_height(x,y):
    belt = 0.0
    for cx,cy,h,rx,ry in PEAKS:
        lean=.20*math.sin(cx*.017)
        px=(x-cx+lean*(y-cy))/rx; py=(y-cy)/ry
        theta=math.atan2(py,px)
        radius=math.hypot(px,py)/(1+.24*math.sin(3*theta+cx)+.12*math.sin(7*theta+cy))
        if radius<1.45:
            peak=h*(max(0,1-radius/1.45)**(1.24+.42*abs(math.sin(cx))))
            # Merge overlapping spurs into a range instead of stacking independent cones.
            belt=(belt**5+peak**5)**.2
    terrain=valley_height(x,y)+belt+smooth(225,390,x)*(6*ripple(x*.21,y*.21)+3*ripple(x*.54,y*.54))
    # The western border continues into a rounded shoulder outside the play space.
    terrain+= (55*hill(x,y,-180,38,115,215)+23*hill(x,y,-143,-176,93,90))*(1-smooth(-100,32,x))
    return terrain


def landscape_height(x,y):
    # Continue the shoulder past the mesh join before blending into distant terrain.
    east_blend_start = 101+62*overlook_flank_weight(y)
    outside=max((-x-92)/40,(x-east_blend_start)/17,(-y-119)/39,(y-102)/50)
    blend=smooth(-0.09,1,outside)
    if blend>=1:
        return distant_height(x,y), math.inf, 1
    height,distance,drop=near_height(x,y)
    return height+(distant_height(x,y)-height)*blend,distance,drop


MATERIALS = ('Shelf', 'Trail', 'Stone', 'Valley', 'Distance')


def export_grid(name, xs, ys, collision, near_rect=None):
    vertices=[]
    for j,y in enumerate(ys):
        for i,x in enumerate(xs):
            # Sub-cell jitter avoids a visible triangulated grid on cliff faces.
            if near_rect and not (i in (0,len(xs)-1) or j in (0,len(ys)-1)):
                x+=.19*math.sin(i*39.521+j*17.73)
                yj=y+.19*math.cos(i*15.038-j*23.11)
            else:
                yj=y
            z,distance,drop=landscape_height(x,yj)
            vertices.append((x,yj,z,distance,drop))
    faces={material:[] for material in MATERIALS}
    for j in range(len(ys)-1):
        for i in range(len(xs)-1):
            idx=j*len(xs)+i
            if not collision and -92<=xs[i]<PLAYABLE_EAST and -119<=ys[j]<102:
                continue
            a,b,c,d=idx,idx+1,idx+len(xs)+1,idx+len(xs)
            for tri in ((a,b,c),(a,c,d)) if (i+j)%2==0 else ((a,b,d),(b,c,d)):
                pts=[vertices[v] for v in tri]
                x,y,z=(sum(p[k] for p in pts)/3 for k in range(3))
                u,v,w=pts
                scale=max(math.hypot(v[0]-u[0],v[1]-u[1]),math.hypot(w[0]-u[0],w[1]-u[1]))
                rise=max(p[2] for p in pts)-min(p[2] for p in pts)
                rounded_flank = overlook_flank_weight(y)>.25 and x>cliff_edge(y)-13
                if not collision or rounded_flank:
                    # A shared finish keeps triangle and mesh borders out of the panorama.
                    mat='Valley'
                elif 0.13<sum(p[4] for p in pts)/3<0.94 or rise/scale>0.78:
                    mat='Stone'
                elif x>cliff_edge(y)+8:
                    mat='Valley'
                elif sum(p[3] for p in pts)/3 < (-0.35+.65*ripple(x,y)):
                    mat='Trail'
                else:
                    mat='Shelf'
                faces[mat].append(tuple(idx+1 for idx in reversed(tri)))
    file=OUT/(name+'.obj')
    with file.open('w',encoding='ascii') as out:
        out.write(f'mtllib blockout.mtl\no {name}\n')
        for x,y,z,_,_ in vertices:
            # OBJ import mirrors Y. Reverse the winding for the reflected source basis.
            out.write(f'v {x*100:.3f} {-y*100:.3f} {z*100:.3f}\n')
        for x,y,_,_,_ in vertices:
            out.write(f'vt {x/10:.4f} {y/10:.4f}\n')
        for material,triangles in faces.items():
            if triangles:
                out.write(f'usemtl {material}\n')
                out.writelines(f'f {a}/{a} {b}/{b} {c}/{c}\n' for a,b,c in triangles)
    return file


def axis(lo,hi,step):
    count=math.ceil((hi-lo)/step)
    return [lo+(hi-lo)*i/count for i in range(count+1)]


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'blockout.mtl').write_text(''.join(f'newmtl {m}\nKd 0.5 0.5 0.5\n' for m in MATERIALS),encoding='ascii')
    xs=axis(-92,101,1.18)+axis(101,PLAYABLE_EAST,2.7)[1:]
    ys=axis(-119,102,1.18)
    # Reuse the exact edge samples, avoiding cracks where the two heightfields join.
    outer_x=axis(-420,-92,7)[:-1]+xs+axis(PLAYABLE_EAST,1120,8)[1:]
    outer_y=axis(-646,-119,8)[:-1]+ys+axis(102,688,8)[1:]
    export_grid('SM_MT_PlayableRelief',xs,ys,True,True)
    export_grid('SM_MT_ValleyAndRanges',outer_x,outer_y,False)
    targets={name:[100*x,100*y,100*landscape_height(x,y)[0]] for name,(x,y,_) in LANDMARKS.items()}
    (OUT/'landmarks.json').write_text(json.dumps(targets,indent=2),encoding='utf-8')
    print(f'Generated {len(targets)} landmarks and two continuous terrain meshes in {OUT}')


if __name__=='__main__':
    main()
