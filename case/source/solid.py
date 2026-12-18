"""Small solid modeler for the case. Units are mm. No external dependencies.

A feature paints a convex volume solid or empty. To find its exposed faces,
discard the parts overwritten by later features, then keep only where the
previous material on the other side differs. Stitch the planar fragments
before triangulating so that even coplanar additions yield a single shell.
"""
from collections import Counter, defaultdict
from math import cos, sin, pi, sqrt, floor, ceil
from itertools import product

EPS = 1e-7

def sub(a,b):
    return a[0]-b[0], a[1]-b[1], a[2]-b[2]

def dot(a,b):
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]

def cross(a,b):
    x,y,z=a
    i,j,k=b
    return y*k-z*j,z*i-x*k,x*j-y*i

def unit(a):
    l=sqrt(dot(a,a))
    return tuple(t/l for t in a)

def center(p):
    return tuple(sum(a)/len(p) for a in zip(*p))

def bounds(p):
    return tuple((min(a),max(a)) for a in zip(*p))

def overlaps(a,b):
    return all(lo<=mx+EPS and hi>=mn-EPS for (lo,hi),(mn,mx) in zip(a,b))

def circle(x,y,r,n=48):
    return [(x+r*cos(2*pi*i/n), y+r*sin(2*pi*i/n)) for i in range(n)]

def rect(x,y,u,v,r=0,steps=10):
    assert x<u and y<v and 0<=r<=min(u-x,v-y)/2 + EPS
    if not r: return [(x,y),(u,y),(u,v),(x,v)]
    return [(a+r*cos((i+j/steps)*pi/2), b+r*sin((i+j/steps)*pi/2))
            for i,(a,b) in enumerate(((u-r,v-r),(x+r,v-r),(x+r,y+r),(u-r,y+r)))
            for j in range(steps+1)]

def xyz(p,z,axis):
    u,v=p
    return ((z,u,v),(v,z,u),(u,v,z))[axis]

class Feature:
    def __init__(self, add, a, b, bottom, top, axis):
        assert a<b and len(bottom)==len(top)
        p=[xyz(t,a,axis) for t in bottom]
        q=[xyz(t,b,axis) for t in top]
        self.box=bounds(p+q)
        self.add=add
        self.faces=[p[::-1],q]+[[p[i-1],p[i],q[i],q[i-1]] for i in range(len(p))]
        self.planes=[]
        for f in self.faces:
            n=unit(cross(sub(f[1],f[0]),sub(f[2],f[1])))
            d=dot(n,f[0])
            if any(dot(n,v)>d+EPS for v in p+q):
                raise ValueError('Profile must be convex, planar and counterclockwise')
            self.planes.append((n,d))

    def partition(self, poly, outward=None):
        """Return the inside polygon, plus a list of the exterior fragments."""
        if not overlaps(self.box,bounds(poly)): return None,[poly]
        cuts=[]
        for n,d in self.planes:
            delta=[dot(n,p)-d for p in poly]
            if min(delta)>EPS: return None,[poly]
            if max(delta)<=EPS:
                if outward and min(delta)>=-EPS and dot(n,outward)>0:
                    return None,[poly]
            else:
                cuts.append((n,d))
        inner=poly
        outside=[]
        for n,d in cuts:
            delta=[dot(n,p)-d for p in inner]
            if min(delta)>=-EPS: return None,[poly]
            if max(delta)<=EPS: continue
            left,right=[],[]
            for i,b in enumerate(inner):
                s,t=delta[i-1],delta[i]
                if (s < -EPS and t > EPS) or (t < -EPS and s > EPS):
                    h=s/(s-t)
                    c=tuple(u+h*(v-u) for u,v in zip(inner[i-1],b))
                    left.append(c)
                    right.append(c)
                if t<=EPS: left.append(b)
                if t>=-EPS: right.append(b)
            outside.append(right)
            inner=left
        return inner,outside

class Solid:
    def __init__(self):
        self.features=[]

    def loft(self, add, a, b, p, q=None, axis=2):
        self.features.append(Feature(add,a,b,p,p if q is None else q,axis))

    def box(self, add, x,y,z,u,v,w, r=0):
        self.loft(add,z,w,rect(x,y,u,v,r))

    def bore(self, add, x,y,z,w,r,s=None,axis=2,n=48):
        self.loft(add,z,w,circle(x,y,r,n),circle(x,y,r if s is None else s,n),axis)

    def surface(self):
        for i,f in enumerate(self.features):
            for face,(normal,_) in zip(f.faces,f.planes):
                bb=bounds(face)
                pending=[face]
                for j in range(len(self.features)-1,-1,-1):
                    if not pending: break
                    g=self.features[j]
                    if j==i or not overlaps(bb,g.box): continue
                    remain=[]
                    for poly in pending:
                        inside,outside=g.partition(poly, normal if j<i else None)
                        if inside and j<i and g.add!=f.add:
                            yield inside if f.add else inside[::-1]
                        remain.extend(outside)
                    pending=remain
                if f.add: yield from pending

    def mesh(self):
        return stitch(self.surface())

def stitch(polys):
    # Quantize well below printer resolution. Search only edges lacking a
    # reciprocal mate, with a spatial hash to locate intermediate vertices.
    faces=[]
    edges=Counter()
    for poly in polys:
        vs=[]
        for v in poly:
            p=tuple(round(x,6) for x in v)
            if not vs or p!=vs[-1]: vs.append(p)
        if vs[0]==vs[-1]: vs.pop()
        if len(vs)<3: continue
        faces.append(vs)
        for i,v in enumerate(vs):
            edges[vs[i-1],v]+=1
    gaps=[(a,b) for a,b in edges if edges[b,a]==0]
    buckets=defaultdict(set)
    for a,b in gaps:
        for v in (a,b): buckets[tuple(floor(s) for s in v)].add(v)
    splits={}
    for a,b in gaps:
        d=sub(b,a)
        d2=dot(d,d)
        candidates=[]
        for key in product(*(range(floor(min(s,t)-.00001),floor(max(s,t)+.00001)+1) for s,t in zip(a,b))):
            for p in buckets.get(key,()):
                if p==a or p==b: continue
                h=dot(sub(p,a),d)/d2
                if 0<h<1 and all(abs(x+h*u-y)<.000002 for x,y,u in zip(a,p,d)):
                    candidates.append((h,p))
        if candidates: splits[a,b]=[v for _,v in sorted(candidates)]
    tris=[]
    for face in faces:
        p=[]
        for i,v in enumerate(face):
            p.extend(splits.get((face[i-1],v),()))
            p.append(v)
        if len(p)==3: tris.append(tuple(p))
        else:
            mid=center(p)
            tris.extend((mid,p[i-1],v) for i,v in enumerate(p))
    return tris

def inspect(name, tris):
    edges=defaultdict(list)
    volume=0
    for i,(a,b,c) in enumerate(tris):
        n=cross(sub(b,a),sub(c,a))
        if dot(n,n)<1.e-18: raise ValueError(f'{name} zero area {(a,b,c)}')
        volume+=dot(n,a)/6
        for edge in ((a,b),(b,c),(c,a)):
            edges[edge].append(i)
    bad=[(a,b) for a,b in edges if len(edges[a,b])!=1 or (b,a) not in edges]
    if bad: raise ValueError(f'{name} has {len(bad)} non-manifold edges: {bad[:5]}')
    linked=defaultdict(set)
    for (a,b),faces in edges.items():
        linked[faces[0]].add(edges[b,a][0])
    seen=set()
    todo=[0]
    while todo:
        i=todo.pop()
        if i not in seen:
            seen.add(i)
            todo.extend(linked[i]-seen)
    if len(seen)!=len(tris) or volume<=0:
        raise ValueError(f'{name} has disconnected surfaces or inverted shell ({len(seen)}/{len(tris)}, {volume})')
    print(f'{name:14} {len(tris):6} triangles, one closed shell, {volume/1000:6.2f} cm³')
    return volume
