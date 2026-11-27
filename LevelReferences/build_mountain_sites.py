"""Build local-space OBJ sources for the mountain cave and arcane outcrop."""
import math
import json
import random
from build_terrain import OUT, landscape_height, smooth, spline


class Surface:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.uv_overrides = {}

    def point(self, x, y, z, uv=None):
        self.vertices.append((x, y, z))
        index = len(self.vertices)
        if uv is not None:
            self.uv_overrides[index] = uv
        return index

    def face(self, material, *indices):
        for i in range(1, len(indices)-1):
            self.faces.append((material, (indices[0], indices[i], indices[i+1])))

    def write(self, name, terrain_origin=None):
        with (OUT/(name+'.obj')).open('w',encoding='ascii') as f:
            f.write(f'mtllib sites.mtl\no {name}\n')
            for x,y,z in self.vertices:
                f.write(f'v {100*x:.4f} {-100*y:.4f} {100*z:.4f}\n')
            for index,(x,y,z) in enumerate(self.vertices,1):
                if index in self.uv_overrides:
                    u,v = self.uv_overrides[index]
                elif terrain_origin:
                    u,v = (x+terrain_origin[0])/10,(y+terrain_origin[1])/10
                else:
                    u,v = x+.21*z,y+.42*z
                f.write(f'vt {u:.4f} {v:.4f}\n')
            if terrain_origin:
                f.write('s 1\n')
            for role in sorted({m for m,_ in self.faces}):
                f.write(f'usemtl {role}\n')
                for m,tri in self.faces:
                    if m==role:
                        f.write('f '+' '.join(f'{i}/{i}' for i in reversed(tri))+'\n')


def cave():
    """Carve a hooked passage out of a single irregular mountain shoulder."""
    surface=Surface()
    route=spline([(29,56,4.1),(41,59,4.5),(48,61,5.2),(55,64,6.3),(63,67,8.9),
                  (69,63,6.4),(72,57,4.4),(73,50,4.5),(72,44,4.5),(68,38,4.8),(62,25,4.1)])
    path=[(x,y,w,landscape_height(x,y)[0]) for x,y,w in route]
    step=1.25
    xs=[12+step*i for i in range(97)]
    ys=[12+step*i for i in range(82)]
    zs=[-58+step*i for i in range(123)]
    points=[]
    values=[]
    shell_values=[]
    columns=[]
    for y in ys:
        for x in xs:
            ground=landscape_height(x,y)[0]
            # Taper the shoulder into the terrain behind the cave and down to the valley.
            across=x-62+.30*(y-60)
            u=across/(45 if across>0 else 33)
            v=(y-61)/(43 if y<61 else 39)
            wave=1.2*math.sin(x*.29+y*.17)+.85*math.cos(.39*y-.12*x)+.42*math.sin(.76*y-.39*x)
            crest=wave+3.5*math.exp(-((x-62)/11)**2-((y-74)/12)**2)
            rim=1-math.hypot(u,v)+.036*wave
            top=min(ground+40*smooth(0,.72,rim),44+31*max(0,rim)**.67+crest)
            distance=float('inf')
            for a,b in zip(path,path[1:]):
                dx,dy=b[0]-a[0],b[1]-a[1]
                t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
                dist=math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)
                if dist<distance:
                    distance=dist
                    width=a[2]+t*(b[2]-a[2])
                    floor=a[3]+t*(b[3]-a[3])
            chamber=math.exp(-((x-63)/11)**2-((y-67)/9)**2)
            height=6.8+12*chamber+2.1*math.exp(-((y-48)/4)**2)
            rib=1-math.hypot((x-68.45)/1.85,(y-57.8)/2.45)
            columns.append((ground,rim,top,distance,width,floor,height,rib))
    for z in zs:
        for y_index,y in enumerate(ys):
            for x_index,x in enumerate(xs):
                ground,rim,top,distance,width,floor,height,rib=columns[y_index*len(xs)+x_index]
                rough=.23*math.sin(.68*x+.33*y+.54*z)+.17*math.sin(.79*y-.48*z)
                side=distance/(width+rough)
                vault=max(0,(z-floor-1.8)/(height-1.8))
                outside_gallery=(side**2+vault**2-1)*3
                shell=min(rim*30,top-z,z-ground+3.)
                rock=min(shell,max(outside_gallery,rib*2))
                points.append((x-63,y-60,z-47))
                values.append(rock)
                shell_values.append(shell)
    # Marching tetrahedra stitches the roof, both portals, the inner walls and the outer slopes.
    cache={}
    shell_depth={}
    def crossing(a,b):
        key=(min(a,b),max(a,b))
        if key not in cache:
            t=values[a]/(values[a]-values[b])
            cache[key]=surface.point(*(u+(v-u)*t for u,v in zip(points[a],points[b])))
            shell_depth[cache[key]]=shell_values[a]+(shell_values[b]-shell_values[a])*t
        return cache[key]
    def oriented(i,j,k,away):
        a,b,c=[surface.vertices[id-1] for id in (i,j,k)]
        ab=[v-u for u,v in zip(a,b)]
        ac=[v-u for u,v in zip(a,c)]
        normal=[ab[(n+1)%3]*ac[(n+2)%3]-ab[(n+2)%3]*ac[(n+1)%3] for n in range(3)]
        if sum(n*d for n,d in zip(normal,away))<0: j,k=k,j
        depth=(shell_depth[i]+shell_depth[j]+shell_depth[k])/3
        x=(a[0]+b[0]+c[0])/3+63
        y=(a[1]+b[1]+c[1])/3+60
        # Carry the exterior finish around each lip into the first bend.
        role='Weathered' if depth<.67 or x<48 or y<43 else 'Stone'
        surface.face(role,i,j,k)
    w=len(xs)
    plane=w*len(ys)
    for iz in range(len(zs)-1):
        for iy in range(len(ys)-1):
            for ix in range(w-1):
                a=iz*plane+iy*w+ix
                cube=[a,a+1,a+1+w,a+w,a+plane,a+plane+1,a+plane+1+w,a+plane+w]
                if all(values[i]>0 for i in cube) or all(values[i]<=0 for i in cube): continue
                for ids in ((0,1,2,6),(0,2,3,6),(0,3,7,6),(0,7,4,6),(0,4,5,6),(0,5,1,6)):
                    inside=[cube[i] for i in ids if values[cube[i]]>0]
                    outside=[cube[i] for i in ids if values[cube[i]]<=0]
                    if not inside or not outside: continue
                    away=[v-u for u,v in zip(points[inside[0]],points[outside[0]])]
                    if len(inside)==2:
                        a,b=inside
                        c,d=outside
                        p,q,r,s=crossing(a,c),crossing(a,d),crossing(b,d),crossing(b,c)
                        oriented(p,q,r,away)
                        oriented(p,r,s,away)
                    else:
                        one,many=(inside,outside) if len(inside)==1 else (outside,inside)
                        oriented(*(crossing(one[0],v) for v in many),away)
    surface.write('SM_MT_CrystalGrotto',terrain_origin=(63,60))


def crystal():
    mesh=Surface()
    rng=random.Random(813)
    def shard(x,y,r,h,dx,dy,rock=False):
        n=rng.choice([5,6,7])
        phase=rng.random()*6
        angles=[phase+2*math.pi*(i+rng.uniform(-.15,.15))/n for i in range(n)]
        widths=[r*rng.uniform(.83,1.13) for _ in angles]
        def ring(t,scale):
            return [mesh.point(x+dx*t+w*scale*math.cos(a),y+dy*t+w*scale*math.sin(a),
                               -.13+h*t+rng.uniform(-.045,.045)*h) for a,w in zip(angles,widths)]
        base,mid,neck=ring(0,.68),ring(.32,1),ring(.74,.77)
        tip=mesh.point(x+dx+r*.16,y+dy,h-.1)
        for j in range(n):
            k=(j+1)%n
            role='Basalt' if rock else rng.choice(['Amethyst','Amethyst','Violet'])
            mesh.face(role,base[j],base[k],mid[k],mid[j])
            mesh.face(role,mid[j],mid[k],neck[k],neck[j])
            mesh.face('Basalt' if rock else rng.choice(['Violet','Amethyst','Lilac']),neck[j],neck[k],tip)
            # Narrow bright seams trace selected facet edges.
            if not rock and j%3==0:
                for p,q,s,t in [(mid[j],neck[j],mid[k],neck[k]),(neck[j],tip,neck[k],tip)]:
                    def inset(a,b):
                        v,u=mesh.vertices[a-1],mesh.vertices[b-1]
                        return mesh.point(v[0]*.966+u[0]*.034+.007*math.cos(angles[j]),
                                          v[1]*.966+u[1]*.034+.007*math.sin(angles[j]),v[2]*.966+u[2]*.034)
                    if q==t:
                        mesh.face('Vein',p,inset(p,s),q)
                    else:
                        mesh.face('Vein',p,inset(p,s),inset(q,t),q)
    shard(-.2,.06,.63,3.45,-.49,.19)
    shard(.44,-.15,.43,2.13,.59,-.21)
    shard(-.69,-.12,.32,1.58,-.58,-.43)
    for i in range(13):
        a=i*2.4
        x,y=rng.uniform(.5,1.05)*math.cos(a),rng.uniform(.4,.9)*math.sin(a)
        shard(x,y,rng.uniform(.17,.34),rng.uniform(.44,1.21),x*.47,y*.47)
    for i in range(11):
        a=i*2.4
        shard(.81*math.cos(a),.70*math.sin(a),rng.uniform(.36,.64),rng.uniform(.3,.7),.05,-.08,True)
    mesh.write('SM_MT_ArcaneOutcrop')
    # Three orthogonal, depth-tested cards give the growths a soft glow from any view.
    for horizontal,vertical in (((2.65,0,0),(0,2.65,0)),
                                ((2.65,0,0),(0,0,2.22)),
                                ((0,2.65,0),(0,0,2.22))):
        corners = []
        for u,v in ((0,0),(1,0),(1,1),(0,1)):
            point = tuple(center + (2*u-1)*a + (2*v-1)*b
                          for center,a,b in zip((-.12,0,1.46),horizontal,vertical))
            corners.append(mesh.point(*point,uv=(u,v)))
        mesh.face('GrowthHalo',*corners)
    mesh.write('SM_MT_ArcaneGrowth')
    # The cleared site has the same footprint, with snapped, dark, low splinters.
    mesh=Surface()
    for i in range(24):
        a=i*2.4
        r=rng.uniform(.12,1.31)
        shard(r*math.cos(a),r*math.sin(a),rng.uniform(.16,.41),
              rng.uniform(.17,.51),.22*math.cos(a),.22*math.sin(a),True)
    mesh.write('SM_MT_SpentCrystal')
    mesh=Surface()
    shard(0,0,.21,.68,.12,-.06)
    mesh.write('SM_MT_FlyingShard')

    # The fused crystals form a closed cross-section through the cave walls.
    mesh=Surface()
    columns=[(-5.9,4.7),(-4.4,6.4),(-2.8,8.0),(-1.3,6.9),(.15,9.0),(1.7,7.8),(3.1,6.5),(4.5,7.0),(5.9,4.9)]
    faces=[]
    for side in (-1,1):
        rows=[]
        for y,top in columns:
            rows.append([mesh.point(side*(.85+rng.uniform(-.32,.4)),y+.14*math.sin(z+y),z)
                         for z in (-1.85,1.0,3.65,top)])
        faces.append(rows)
    front,back=faces
    for i in range(len(columns)-1):
        for j in range(3):
            a,b,c,d=front[i][j],front[i+1][j],front[i+1][j+1],front[i][j+1]
            mesh.face('Basalt' if j==0 else 'Amethyst',a,d,c)
            mesh.face('Violet' if j else 'Basalt',a,c,b)
            mesh.face('Amethyst',back[i][j],back[i+1][j],back[i+1][j+1],back[i][j+1])
        mesh.face('Basalt',front[i][0],front[i+1][0],back[i+1][0],back[i][0])
        mesh.face('Lilac',front[i][3],back[i][3],back[i+1][3],front[i+1][3])
    for j in range(3):
        mesh.face('Basalt',front[0][j],back[0][j],back[0][j+1],front[0][j+1])
        mesh.face('Basalt',front[-1][j],front[-1][j+1],back[-1][j+1],back[-1][j])
    for x,y,r,h,dx,dy in [(-.8,-3.4,.82,4.8,-.9,-.7),(-1.0,-1.8,.74,6.1,-1.0,.32),
                        (-1.1,.05,1.06,8.2,-1.25,-.16),(-1.0,1.55,.83,5.35,-.8,.66),
                        (-.8,3.13,.72,4.4,-.68,.52),(.78,1.05,.95,6.9,1.2,.44)]:
        shard(x,y,r,h,dx,dy)
    mesh.write('SM_MT_CrystalSeal')


def export_site_materials():
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'sites.mtl').write_text(''.join(f'newmtl {s}\nKd .5 .5 .5\n' for s in
        ['Stone','Weathered','Basalt','Amethyst','Violet','Lilac','Vein','GrowthHalo']),encoding='ascii')


if __name__=='__main__':
    export_site_materials()
    cave()
    crystal()
    positions={'Crystal_01_Cluster':(-27,13.7),'Crystal_02_Cluster':(-45.5,70.5),
               'Crystal_03_Cluster':(41.5,59.2),'Guardian_A':(-20.5,9.4),
               'Guardian_B':(-49.5,64.6),'Guardian_C':(34.0,57.5),
               'Drop_Upper':(73,50.7),'Drop_Lower':(73,46.3)}
    (OUT/'site_positions.json').write_text(json.dumps({key:[100*x,100*y,100*landscape_height(x,y)[0]]
        for key,(x,y) in positions.items()},indent=2))
