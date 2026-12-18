"""Check nominal clearances in the assembled model. Run python3 design/check_clearances.py.

Wire segments are capsules. Boards and rectangular components use bounding boxes.
Rounded corners are conservatively square. Decorative traces, cylindrical details,
case features, solder fillets, tolerances, spare lead length and bend radii are
outside this test. Always check real parts with an unpowered dry fit.
"""
from itertools import combinations
from math import dist, hypot

from build import bounds, routes, sub, mul, vadd, round_scene


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def project(p, lo, hi):
    """Nearest point on an axis-aligned box."""
    return tuple(max(x, min(y, z)) for z, x, y in zip(p, lo, hi))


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


def segments(route):
    path = [p[:3] for p in route["p"]]
    return list(zip(path, path[1:]))


def wire_pairs():
    for first, second in combinations(routes, 2):
        if (first["label"].startswith("Header") and first["net"] == second["net"]
                and first["p"][0][:2] == second["p"][0][:2]):
            continue  # Intentional soldered joint on each of the four header pins.
        radius = first["r"] + second["r"]
        clearance, point = min(gap(a, b, c, d, on_line, radius)
                               for a, b in segments(first) for c, d in segments(second))
        yield clearance, point, first["label"], second["label"]


def wire_boxes():
    for route in routes:
        label = route["label"]
        path = segments(route)
        for name, lo, hi in bounds:
            if label.startswith("Header") and name.startswith(("01", "02")):
                continue  # These pins pass through the OLED and IMU bores.
            for i, (a, b) in enumerate(path):
                # Permit the first and last segments to meet their terminals.
                if i == 0 and dist(a, project(a, lo, hi)) < 1e-5:
                    continue
                if i == len(path) - 1 and dist(b, project(b, lo, hi)) < 1e-5:
                    continue
                # A segment cannot collide beyond its own expanded bounds.
                margin = route["r"] + .25
                if any(min(u, v) > y + margin or max(u, v) < x - margin
                       for u, v, x, y in zip(a, b, lo, hi)):
                    continue
                clearance, point = gap(a, b, lo, hi, project, route["r"])
                yield clearance, point, label, name


def box_pairs():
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
    print(f"Minimum separate wire gap {min(pairs)[0]:.3f} mm")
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
