"""Remove coplanar overlaps geometrically, preserving material and interpolated UVs."""
import bpy,math,json
import numpy as np
from mathutils import Vector
from collections import defaultdict
EPS=0.00005
def area(poly):
    return sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(poly,poly[1:]+poly[:1]))*.5
def half(poly,a,b,inside=True):
    result=[]
    def dist(p):return ((b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0]))*(1 if inside else -1)
    for p,q in zip(poly,poly[1:]+poly[:1]):
        dp,dq=dist(p),dist(q)
        if dp>=-1e-9:result.append(p)
        if (dp>1e-9 and dq< -1e-9) or (dp< -1e-9 and dq>1e-9):
            t=dp/(dp-dq);result.append((p[0]+t*(q[0]-p[0]),p[1]+t*(q[1]-p[1])))
    return result
def intersection(p,q):
    for a,b in zip(q,q[1:]+q[:1]):
        p=half(p,a,b)
        if len(p)<3:return []
    return p
def subtract(poly,cut):
    remain=poly;out=[]
    for a,b in zip(cut,cut[1:]+cut[:1]):
        ext=half(remain,a,b,False)
        if len(ext)>=3 and abs(area(ext))>1e-9:out.append(ext)
        remain=half(remain,a,b)
        if len(remain)<3:break
    return out
def collect(objects):
    records=[];groups=defaultdict(list)
    for o in objects:
        if o.type!='MESH':continue
        for f in o.data.polygons:
            vv=[o.matrix_world@o.data.vertices[o.data.loops[i].vertex_index].co for i in f.loop_indices]
            n=(o.matrix_world.to_3x3().inverted().transposed()@f.normal).normalized()
            ax=max(range(3),key=lambda k:abs(n[k]));axes=[i for i in range(3) if i!=ax]
            if abs(n[ax])<.99999:continue
            p=[(v[axes[0]],v[axes[1]]) for v in vv];sgn=1 if area(p)>0 else -1
            if sgn<0:p.reverse()
            if len(p)<3 or abs(area(p))<1e-9:continue
            uv=o.data.uv_layers.active
            uvs=[tuple(uv.data[i].uv) if uv else (0,0) for i in f.loop_indices]
            # Affine interpolation preserves the original texel placement on clipped planar faces.
            coeff=np.linalg.lstsq(np.array([[v[axes[0]],v[axes[1]],1] for v in vv]),np.array(uvs),rcond=None)[0]
            r={'o':o,'fi':f.index,'p':p,'parts':[p],'ax':ax,'axes':axes,'level':sum(v[ax] for v in vv)/len(vv),'sgn':sgn,'normal':n[ax],'mat':f.material_index,'uv':coeff}
            records.append(r);groups[(ax,round(r['level']/EPS))].append(r)
    return records,groups
def cleanup(objects,apply=False):
    records,groups=collect(objects);hits=[];changed=set()
    for axis in range(3):
        rs=sorted([r for r in records if r['ax']==axis],key=lambda r:r['level'])
        for i,a in enumerate(rs):
            for b in rs[i+1:]:
                gap=b['level']-a['level']
                if gap>.002:break
                if gap<EPS or a['o']==b['o'] or a['normal']*b['normal']<0:continue
                cross=intersection(a['p'],b['p'])
                if len(cross)>=3 and abs(area(cross))>1e-5:groups[(axis,'near',len(groups))]=[a,b]
    for key,rs in groups.items():
        # More specific trim and small props own their visible patch; broad backing faces are cut.
        rs.sort(key=lambda r:(0 if any(t in r['o'].name for t in ['Ceiling','DoorFrame','Wainscot','Skirting','Duct_']) else 1,abs(area(r['p']))))
        for j,a in enumerate(rs):
            for b in rs[j+1:]:
                if a['o']==b['o'] and a['fi']==b['fi']:continue
                ax0,ay0=min(x for x,y in a['p']),min(y for x,y in a['p']);ax1,ay1=max(x for x,y in a['p']),max(y for x,y in a['p'])
                bx0,by0=min(x for x,y in b['p']),min(y for x,y in b['p']);bx1,by1=max(x for x,y in b['p']),max(y for x,y in b['p'])
                if min(ax1,bx1)-max(ax0,bx0)<1e-7 or min(ay1,by1)-max(ay0,by0)<1e-7:continue
                cross=intersection(a['p'],b['p']);over=abs(area(cross)) if len(cross)>=3 else 0
                if over<1e-7:continue
                hits.append({'a':a['o'].name,'face_a':a['fi'],'b':b['o'].name,'face_b':b['fi'],'axis':key[0],'plane':a['level'],'gap_m':abs(a['level']-b['level']),'area_m2':over,'same_facing':a['normal']*b['normal']>0})
                if apply:
                    b['parts']=[part for p in b['parts'] for part in subtract(p,a['p'])];changed.add(b['o'])
                    if a['normal']*b['normal']<0:
                        a['parts']=[part for p in a['parts'] for part in subtract(p,b['p'])];changed.add(a['o'])
    if apply:
        byobj=defaultdict(dict)
        for r in records:byobj[r['o']][r['fi']]=r
        for o in changed:
            old=o.data;verts=[];faces=[];uvs=[];mats=[];inv=o.matrix_world.inverted()
            for f in old.polygons:
                r=byobj[o].get(f.index)
                if r:
                    for p in r['parts']:
                        if r['sgn']<0:p=list(reversed(p))
                        ids=[];tex=[]
                        for x,y in p:
                            co=[0,0,0];co[r['ax']]=r['level'];co[r['axes'][0]]=x;co[r['axes'][1]]=y
                            ids.append(len(verts));verts.append(tuple(inv@Vector(co)));tex.append(tuple(np.array([x,y,1])@r['uv']))
                        faces.append(ids);uvs.append(tex);mats.append(r['mat'])
                else:
                    faces.append(list(range(len(verts),len(verts)+len(f.vertices))))
                    verts.extend(tuple(old.vertices[i].co) for i in f.vertices)
                    uvs.append([tuple(old.uv_layers.active.data[i].uv) if old.uv_layers.active else (0,0) for i in f.loop_indices]);mats.append(f.material_index)
            me=bpy.data.meshes.new(o.name+'_CleanMesh');me.from_pydata(verts,[],faces);me.update()
            for m in old.materials:me.materials.append(m)
            lay=me.uv_layers.new(name='UVMap')
            for f,tex,mi in zip(me.polygons,uvs,mats):
                f.material_index=mi
                for li,t in zip(f.loop_indices,tex):lay.data[li].uv=t
            o.data=me
    return {'overlap_pairs':hits,'changed_objects':sorted(o.name for o in changed),'same_facing_pairs':sum(h['same_facing'] for h in hits),'opposing_contact_pairs':sum(not h['same_facing'] for h in hits)}
