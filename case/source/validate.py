"""Check the assembled case against the nominal components, controls and wiring.

Run /usr/bin/python3 -B case/source/validate.py from the project root.
Uses only the standard library. Coordinates follow design/build.py, in mm.
Only the print meshes are assumed closed. Electrical parts include open artwork,
so containment is sampled into printed solids, never into the electronics.
"""

import json
import math
from pathlib import Path
import struct


ASSEMBLY = Path(__file__).resolve().parents[1] / "Assembly.glb"
EPS = 0.00001  # GLB positions are single precision in metres.
AXES = range(3)


def sub(a, b):
    return a[0] - b[0], a[1] - b[1], a[2] - b[2]


def cross(a, b):
    return (a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0])


def dot(a, b):
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]


class Face:
    def __init__(self, a, b, c):
        self.points = a, b, c
        self.lo = tuple(map(min, zip(a, b, c)))
        self.hi = tuple(map(max, zip(a, b, c)))
        n = cross(sub(b, a), sub(c, a))
        length = math.hypot(*n)
        self.normal = tuple(t/length for t in n) if length else (0, 0, 0)

    def signed(self, p):
        return dot(self.normal, sub(p, self.points[0]))

    def covers(self, p):
        # Point projected onto this face lies inside its three half-planes.
        for i, q in enumerate(self.points):
            edge = sub(self.points[i-1], q)
            if dot(self.normal, cross(sub(p, q), edge)) < -EPS * math.hypot(*edge):
                return False
        return True

    def spans_xy(self, x, y):
        # Half-open edge rule counts just one triangle at a shared edge.
        inside = False
        for i, (u, v, _) in enumerate(self.points):
            a, b, _ = self.points[i-1]
            if (v > y) != (b > y) and x < u + (a-u)*(y-v)/(b-v):
                inside = not inside
        return inside


def cut(points, plane):
    """Intersect a triangle with a plane only when it genuinely straddles it."""
    d = [plane.signed(p) for p in points]
    if min(d) >= -EPS or max(d) <= EPS:
        return None
    end = []
    for i, p in enumerate(points):
        if (d[i] < 0) != (d[i-1] < 0):
            t = d[i] / (d[i] - d[i-1])
            end.append(tuple(x + t*(y-x) for x, y in zip(p, points[i-1])))
    return end


def crossing(a, b):
    # The two plane sections lie on the same line. Overlap the intervals
    # along its longest axis. Flat contacts like a lid seam are allowed.
    ab = cut(a.points, b)
    if not ab:
        return None
    ba = cut(b.points, a)
    if not ba:
        return None
    axis = max(AXES, key=lambda i: abs(ab[0][i] - ab[1][i]))
    lo, hi = sorted(ab, key=lambda p: p[axis])
    left, right = sorted(ba, key=lambda p: p[axis])
    start, stop = max(lo[axis], left[axis]), min(hi[axis], right[axis])
    if stop > start + EPS:
        t = ((start + stop)*0.5 - lo[axis]) / (hi[axis] - lo[axis])
        return tuple(x + t*(y-x) for x, y in zip(lo, hi))


def overlaps(a, b):
    return all(a.hi[i] > b.lo[i]+EPS and b.hi[i] > a.lo[i]+EPS for i in AXES)


class Tree:
    """Split triangles along their widest axis to prune pairs and ray tests."""
    def __init__(self, faces):
        self.lo = tuple(min(f.lo[i] for f in faces) for i in AXES)
        self.hi = tuple(max(f.hi[i] for f in faces) for i in AXES)
        self.children = ()
        self.faces = faces
        if len(faces) > 8:
            k = max(AXES, key=lambda i: self.hi[i] - self.lo[i])
            ordered = sorted(faces, key=lambda f: f.lo[k] + f.hi[k])
            m = len(ordered)//2
            self.children = Tree(ordered[:m]), Tree(ordered[m:])
            self.faces = ()

    def near(self, other):
        if overlaps(self, other):
            for child in self.children:
                yield from child.near(other)
            for face in self.faces:
                if overlaps(face, other):
                    yield face

    def above(self, x, y, z):
        if (self.lo[0]-EPS <= x <= self.hi[0]+EPS and self.lo[1]-EPS <= y <= self.hi[1]+EPS
                and self.hi[2]+EPS >= z):
            for child in self.children:
                yield from child.above(x, y, z)
            yield from self.faces

    def contains(self, p):
        if not all(self.lo[i]+EPS < p[i] < self.hi[i]-EPS for i in AXES):
            return False
        # +Z ray. Tiny lateral shift avoids exact projected mesh vertices.
        x, y, z = p[0] + EPS*.017, p[1] + EPS*.036, p[2]
        origin = (x, y, z)
        inside = False
        for face in self.above(x, y, z):
            d = face.signed(p)
            if abs(d) <= EPS and face.covers(p):
                return False  # Contact with a surface, even on a vertical wall.
            if face.signed(origin) * face.normal[2] < 0 and face.spans_xy(x, y):
                inside = not inside
        return inside


class Part:
    def __init__(self, name, triangles):
        self.name = name
        self.faces = [Face(*tri) for tri in triangles]
        self.faces = [f for f in self.faces if any(f.normal)]
        self.tree = Tree(self.faces)

    def moved(self, shift):
        return Part(f"{self.name} (+{shift:g} mm)", (
            [(x+shift, y, z) for x, y, z in face.points] for face in self.faces))

    def samples(self):
        seen = set()
        for f in self.faces:
            for p in f.points:
                if p not in seen:
                    seen.add(p)
                    yield p
            yield tuple(sum(axis)/3 for axis in zip(*f.points))

    def conflict(self, other):
        if not overlaps(self.tree, other.tree):
            return None
        for f in other.faces:
            for g in self.tree.near(f):
                p = crossing(f, g)
                if p:
                    return "surface crossing", p
        for p in other.samples():
            if self.tree.contains(p):
                return "point inside " + self.name, p
        if other.name.startswith("Case / "):
            for p in self.samples():
                if other.tree.contains(p):
                    return "point inside " + other.name, p


def read_assembly(path):
    # The project's writer emits non-indexed FLOAT triangles and translations.
    data = path.read_bytes()
    size, = struct.unpack_from("<I", data, 12)
    doc = json.loads(data[20:20+size])
    binary = memoryview(data)[28+size:]
    for node in doc["nodes"]:
        name = " ".join(node["name"].split())
        if any(k in node for k in ("matrix", "rotation", "scale", "children")):
            raise ValueError(f"Unsupported transform on {name}. Rebuild with design/build.py's GLB writer.")
        dx, dz, dy = node["translation"]
        triangles = []
        for primitive in doc["meshes"][node["mesh"]]["primitives"]:
            acc = doc["accessors"][primitive["attributes"]["POSITION"]]
            view = doc["bufferViews"][acc["bufferView"]]
            if ("indices" in primitive or primitive.get("mode", 4) != 4 or acc["count"] % 3
                    or acc["componentType"] != 5126 or acc["type"] != "VEC3" or view.get("byteStride", 12) != 12):
                raise ValueError(f"Expected non-indexed float triangles for {name}.")
            offset = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
            coords = struct.iter_unpack("<3f", binary[offset:offset + 12*acc["count"]])
            points = ((17+1000*(x+dx), 23.5+1000*(y+dy), 1000*(z+dz)) for x, z, y in coords)
            triangles.extend(zip(points, points, points))
        part = Part(name, triangles)
        yield part
        travel = node.get("extras", {}).get("travel_mm", 0)
        if travel and not name.startswith("Case / "):
            for i in range(1, 5):
                yield part.moved(i * travel / 4)


def box(name, lo, hi):
    """Closed axis-aligned gauge. Coordinates share the PCB datum."""
    faces = []
    for k in AXES:
        for side in (0, 1):
            ring = []
            for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                pick = (side, u, v)
                ring.append(tuple((lo, hi)[pick[i-k]][i] for i in AXES))
            a, b, c, d = ring
            faces.extend([(a, b, c), (c, d, a)])
    return Part(name, faces)


def probe(name, x, y, lo=9.57, hi=20, diameter=1.8):
    """Circumscribe the probe with a polygon to err on the tight side."""
    n = 48
    radius = diameter / (2*math.cos(math.pi/n))
    ring = [(x + radius*math.cos(i*math.tau/n), y + radius*math.sin(i*math.tau/n)) for i in range(n)]
    faces = []
    for i, p in enumerate(ring):
        q = ring[i-1]
        a, b, c, d = (*p, lo), (*q, lo), (*q, hi), (*p, hi)
        faces.extend([(a, b, c), (c, d, a), (a, b, (x, y, lo)), (c, d, (x, y, hi))])
    return Part(name, faces)


def ring_turn(y):
    """One turn of a seated 25 mm OD split ring, 1.6 mm round wire."""
    def p(i, j):
        theta = math.tau*i/128
        phi = math.tau*j/16
        radius = 11.70 + .80*math.cos(phi)
        return (-16.20 + radius*math.cos(theta), y + .80*math.sin(phi),
                -3.10 + radius*math.sin(theta))
    faces = []
    for i in range(128):
        for j in range(16):
            a, b, c, d = p(i,j), p(i+1,j), p(i+1,j+1), p(i,j+1)
            faces.extend([(a,b,c), (c,d,a)])
    return Part(f"Ring turn at y={y:.2f}", faces)


def hardware(shells):
    # The ring can turn out through the side. Test two adjacent loops
    # without pretending to simulate spring deformation during installation.
    for y in [1.45, 3.05]:
        ring = ring_turn(y)
        for body in shells:
            yield body, ring
    for x,y in [(-4.35,10.05),(38.35,2.25),(-4.75,42.80),(38.75,42.80)]:
        # Ignore intentional thread engagement in the front pilot. Check
        # clearance around the core and shank, head and approach instead.
        for body in shells:
            for gauge in (probe("Screw head",x,y,12.80,14.50,4.10),
                          probe("Screw pilot core",x,y,2.80,12.80,1.60),
                          probe("Screwdriver access",x,y,14.50,20,3.50)):
                yield body,gauge
            if body.name.startswith("Case / Back"):
                yield body,probe("M2 shank",x,y,7.2,12.8,2.)


def pairs(parts):
    shells, contents = [], []
    for part in parts:
        (shells if part.name.startswith("Case / ") else contents).append(part)
    if not shells or not contents:
        raise ValueError("Select the assembled case GLB containing both the print parts and the electronics.")
    yield from hardware(shells)
    # Receptacle ends at X=35.77. The rectangular cable shoulder starts
    # immediately outside the receptacle, with no reliance on a long plug.
    gauges = [
        box("USB-C plug body (14 × 7 mm)", (35.78, 6.9, 6.55), (47, 20.9, 13.55)),
        box("OLED straight sight line", (3.57, 7.2, -10), (30.43, 34.06, -2.85)),
        probe("RESET access", 32.87, 6.8),
        probe("BOOT access", 32.87, 21),
        probe("Keyring passage", -4.35, 2.25, -10, 20, 4.2),
    ]
    for i, gauge in enumerate(gauges):
        for other in contents + shells + gauges[:i]:
            yield gauge, other
    for i, part in enumerate(shells):
        for other in contents + shells[:i]:
            yield part, other
        if part.name.startswith("Case / Button"):
            for step in range(1, 6):
                pressed = part.moved(step/5)
                for other in contents + shells:
                    if other is part or (step > 1 and other.name.startswith("07 Action button")):
                        continue  # The switch plunger intentionally moves after 0.2 mm.
                    yield pressed, other


def exposed_border(front):
    """Probe the inactive glass 0.02 mm outside each pixel row and column."""
    for i in range(128):
        step = (i+0.5)*26.86/128
        for x, y in ((3.55, 7.2+step), (30.45, 7.2+step), (3.57+step, 7.18), (3.57+step, 34.08)):
            if not any(f.signed((x, y, -2.85))*f.normal[2] > 0 and f.spans_xy(x, y)
                       for f in front.tree.above(x, y, -10)):
                yield x, y


def check(parts):
    parts = list(parts)
    for prefix in ("Case / Front", "Case / Back", "Case / Button", "Case / Divider",
                   "01 SH1107", "07 Action button", "08 Slide actuator"):
        if not any(p.name.startswith(prefix) for p in parts):
            raise ValueError(f"Missing {prefix}. Rebuild the assembled case GLB before checking it.")
    if sum(p.name.startswith("08 Slide actuator") for p in parts) != 5:
        raise ValueError("Expected five slide positions. Check the actuator's travel_mm in design/build.py.")
    count = errors = 0
    for part, other in pairs(parts):
        count += 1
        issue = part.conflict(other)
        if issue:
            errors += 1
            reason, point = issue
            print(f"Overlap between {part.name} and {other.name} ({reason}) near {tuple(round(v, 3) for v in point)} mm.")
    print(f"{errors} conflicts in {count} pairs. Tested face crossings and sampled containment.")
    print("Included a 14 × 7 mm USB plug body, the full 26.86 mm display, Ø1.8 mm RESET and BOOT probes, and a Ø4.2 mm keyring gauge.")
    print("Sampled five slide positions and six cap positions up to 1 mm including initial switch contact.")
    print("Checked four screw paths and two seated 25 mm ring turns. Thread fit, ring installation and strength require physical checks.")
    front = next(p for p in parts if p.name.startswith("Case / Front"))
    exposed = list(exposed_border(front))
    print(f"Inactive glass visible head-on at {len(exposed)} of 512 border samples.")
    if exposed:
        errors += 1
        print(f"Reduce or reposition the inner aperture near {tuple(round(v, 3) for v in exposed[0])} mm.")
    if errors:
        print("Coordinates start at the top left of the rear PCB. Increase the indicated relief or reposition the affected feature, then rebuild and recheck.")
    print("This tests the nominal digital assembly only. Check real leads, solder and moving clearances during dry fit.")
    return errors


if __name__ == "__main__":
    raise SystemExit(bool(check(read_assembly(ASSEMBLY))))
