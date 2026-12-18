"""Check nominal clearances in the assembled model. Run python3 design/check_clearances.py.

Sampled wire bends and bare leads use capsules. Component bodies and splices
use conservative bounding boxes. Traces, unmodeled solder, case features,
tolerances, spare lead length and real-world wire bend limits are
outside this test. Always check real parts with an unpowered dry fit.
"""
from itertools import combinations
from math import dist, hypot

from build import bounds, routes, leads, sub, mul, vadd, round_scene, diaphragm, POSITIVE, BRASS


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def project(p, lo, hi):
    """Nearest point on an axis-aligned box."""
    return tuple(max(x, min(y, z)) for z, x, y in zip(p, lo, hi))


def on_disc(p, centre, size):
    """Nearest point on a cylindrical layer of the sounder or rim pads."""
    x,y,z = centre
    radius, top = size
    dx,dy = p[0]-x, p[1]-y
    scale = radius / max(radius, hypot(dx,dy))
    return x+scale*dx, y+scale*dy, max(z,min(top,p[2]))


def on_line(p, a, b):
    delta = sub(b, a)
    t = dot(sub(p, a), delta) / dot(delta, delta)
    return vadd(a, mul(delta, max(0, min(1, t))))


def gap(a, b, c, d, nearest, radius):
    """Minimize squared distance to the convex target along the segment AB."""
    ab = sub(b, a)
    lo, hi = 0, 1
    for _ in range(36):
        t = (lo + hi) / 2
        p = vadd(a, mul(ab, t))
        delta = sub(p, nearest(p, c, d))
        # The slope of squared distance is 2 times this dot product.
        if dot(delta, ab) < 0:
            lo = t
        else:
            hi = t
    return dist(p, nearest(p, c, d)) - radius, p


def segments(route, joint=None):
    path = [p[:3] for p in route["p"]]
    if joint:
        # Trim only the common splice where two conductors intentionally meet.
        if path[-1] == joint:
            path.reverse()
        while len(path) > 1 and dist(path[1],joint) < .6:
            path.pop(0)
        if len(path) < 2:
            return []
        path[0] = vadd(joint, mul(sub(path[1],joint), .6/dist(path[1],joint)))
    return list(zip(path, path[1:]))


def wire_pairs():
    for first, second in combinations(routes+leads, 2):
        if (first["label"].startswith("Header") and first["net"] == second["net"]
                and first["p"][0][:2] == second["p"][0][:2]):
            continue  # Intentional soldered joint on each of the four header pins.
        joint = None
        if first["net"] == second["net"]:
            joint = next((p[:3] for p in (first["p"][0], first["p"][-1])
                          if p in (second["p"][0], second["p"][-1])), None)
        radius = first["r"] + second["r"]
        # Most pairs are too far apart to need the distance solver.
        best = None
        other = segments(second, joint)
        for a, b in segments(first, joint):
            lo = [min(x, y)-radius-.25 for x, y in zip(a, b)]
            hi = [max(x, y)+radius+.25 for x, y in zip(a, b)]
            for c, d in other:
                if any(min(u, v)>y or max(u, v)<x for u, v, x, y in zip(c, d, lo, hi)):
                    continue
                value = gap(a, b, c, d, on_line, radius)
                if best is None or value < best:
                    best = value
        if best:
            yield *best, first["label"], second["label"]


def wire_boxes():
    targets = [(name,a,b,project,a,b) for name,a,b in bounds]
    for name,(x,y,z),(r,top) in diaphragm:
        targets.append((name,(x-r,y-r,z),(x+r,y+r,top),on_disc,(x,y,z),(r,top)))
    for route in routes+leads:
        label = route["label"]
        path = segments(route)
        for name, lo, hi, nearest, first, second in targets:
            if label.startswith("Header") and name.startswith(("01", "02")):
                continue  # These pins pass through the OLED and IMU bores.
            # Allow contact at a terminal until the insulation first clears
            # it. Continue testing the rest of the curve for re-entry.
            start, stop = 0, len(path)
            def distance(p):
                return dist(p, nearest(p, first, second))
            if distance(path[0][0]) < 1e-5:
                while start < stop and distance(path[start][0]) < route["r"]:
                    start += 1
            # The exposed wire tip is soldered to the thin electrode. Its
            # end cap can extend into the backing layers at that joint.
            terminal = nearest is on_disc and path[-1][1] in (POSITIVE, BRASS)
            if distance(path[-1][1]) < 1e-5 or terminal:
                while stop > start and distance(path[stop-1][1]) < route["r"]:
                    stop -= 1
            for a, b in path[start:stop]:
                # A segment cannot collide beyond its own expanded bounds.
                margin = route["r"] + .25
                if any(min(u, v) > y + margin or max(u, v) < x - margin
                       for u, v, x, y in zip(a, b, lo, hi)):
                    continue
                clearance, point = gap(a, b, first, second, nearest, route["r"])
                # Avoid flagging the sample exactly where a lead leaves its
                # own terminal. Still report every overlap after that exit.
                if clearance >= 0 and ((start and dist(point, path[start][0]) < 1e-6)
                                       or (stop<len(path) and dist(point, path[stop-1][1]) < 1e-6)):
                    continue
                yield clearance, point, label, name


def box_pairs():
    for name, centre, (radius, top) in diaphragm:
        for other, lo, hi in bounds:
            if other.startswith('10   Piezo'):continue  # Solder on electrodes.
            p = project(centre,lo,hi)
            radial = dist(centre[:2],p[:2])-radius
            axial = max(lo[2]-top,centre[2]-hi[2])
            clearance = max(radial,axial)
            if clearance>0:clearance = hypot(max(0,radial),max(0,axial))
            yield clearance,p,name,other
    for (first, a, b), (second, c, d) in combinations(bounds, 2):
        if first == second:
            continue
        offsets = [max(u - y, x - v) for u, v, x, y in zip(a, b, c, d)]
        separation = (hypot(*(max(0, n) for n in offsets))
                      if max(offsets) > 0 else max(offsets))
        # Flush standoffs touching their boards are intentional.
        if abs(separation) > 1e-6:
            yield separation, tuple(map(max, a, c)), first, second


def check(results):
    issues = {}
    for value, p, label, other in results:
        if value < .25:
            pair = label, other
            issues[pair] = min((value, p), issues.get(pair, (float("inf"), ())))
    for pair, (value, p) in sorted(issues.items(), key=lambda entry: entry[1]):
        flag = "OVERLAP" if value < -1e-6 else "measure"
        where = tuple(round(x, 2) for x in p)
        print(f"{flag} {value:+.3f} mm near {where}    {pair[0]} / {pair[1]}")
    return sum(value < -1e-6 for value, p in issues.values())


def check_study(name):
    print(name)
    pairs = list(wire_pairs())
    if pairs and min(pairs)[0] < .25:
        print(f"Minimum wire or lead gap outside joints {min(pairs)[0]:.3f} mm")
    print("Measure gaps below 0.25 mm during a dry fit. Coordinates use the V1 rear PCB origin in mm.")
    count = check(pairs) + check(wire_boxes()) + check(box_pairs())
    print(f"{count} modeled overlaps. Verify all close fits on actual parts.")
    return count


if __name__ == "__main__":
    count = check_study("V1 / OLED")
    _, scene, bounds = round_scene()
    routes = scene['routes']
    count += check_study("V2 / round TFT concept · circular faces excluded")
    if count:
        print("Adjust the listed parts or wire points in design/build.py, then rerun this check before assembling.")
    raise SystemExit(bool(count))
