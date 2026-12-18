"""Build the optional Natural Earth political overlay from four 1:10m cultural ZIPs.

Usage and attribution in third_party/maps/README.md. Keep the same tile grid,
projection inputs, integer precision and delta coding as the land atlas.
"""
import struct
import sys
from collections import defaultdict
from pathlib import Path

import shapefile
import shapely as geo

from build_atlas import COLS, ROWS, STEP, delta, quantize


def generate(folder):
    def layer(name):
        return shapefile.Reader(str(folder / f"ne_10m_admin_{name}.zip"))

    labels = defaultdict(list)
    for country, source in [(True, "0_countries"), (False, "1_states_provinces")]:
        with layer(source) as db:
            for r in db.iterRecords():
                if country:
                    lon, lat, level, name = r.LABEL_X, r.LABEL_Y, r.MIN_LABEL, r.NAME_EN
                else:
                    lon, lat, level, name = r.longitude, r.latitude, r.min_label, r.name_en or r.name
                if not name or lon is None or lat is None or abs(lon) >= 180 or abs(lat) >= 90:
                    continue
                label = name.upper().encode("utf-8")
                if len(label) > 76:
                    continue
                col = int((lon + 180) // STEP)
                row = int((lat + 90) // STEP)
                x, y = quantize(lon + 180 - col * STEP), quantize(lat + 90 - row * STEP)
                rank = (128 if country else 0) + 127 - min(127, max(0, round((level or 0) * 8)))
                labels[row * COLS + col].append((rank, x, y, label))

    # Separate primary borders, large state lines and fine local divisions
    # so a world view can skip the last two stream ranges without decoding.
    groups = [[], [], []]
    for country, source in [(True, "0_boundary_lines_land"), (False, "1_states_provinces_lines")]:
        with layer(source) as db:
            for row in db.iterShapeRecords():
                r = row.record
                if country and (r.TYPE != "Land" or r.FEATURECLA in {"Overlay limit", "Lease limit"}):
                    continue
                # Some state edges (including Colorado and Kansas) are coded
                # as statistical meta bounds in the same Admin-1 dataset.
                if not country and not r.FEATURECLA.startswith("Admin-1 "):
                    continue
                group = 0 if country else 1 if r.SCALERANK <= 4 else 2
                shape = row.shape
                ends = list(shape.parts) + [len(shape.points)]
                for a, b in zip(ends, ends[1:]):
                    if b - a < 2:
                        continue
                    line = geo.LineString(shape.points[a:b])
                    line = line.simplify(.008 if country else .013, preserve_topology=False)
                    groups[group].append(line)
    trees = [geo.STRtree(lines) for lines in groups]

    def lines(tree, west, south):
        box = geo.box(west, south, west + STEP, south + STEP)
        out = bytearray()
        for i in sorted(tree.query(box)):
            cut = geo.intersection(tree.geometries[i], box)
            for part in geo.get_parts(cut):
                if part.geom_type != "LineString" or part.is_empty:
                    continue
                pts = [(quantize(lon - west), quantize(lat - south)) for lon, lat in part.coords]
                if part.bounds[2] == west or part.bounds[3] == south:
                    continue  # A border on a tile seam belongs to the preceding tile.
                out.extend(struct.pack("<H", len(pts)))
                x = y = 0
                for u, v in pts:
                    delta(out, u - x)
                    delta(out, v - y)
                    x, y = u, v
        return out

    offsets, payload = [], bytearray()
    for tile in range(COLS * ROWS):
        offsets.append(len(payload))
        west = tile % COLS * STEP - 180
        south = tile // COLS * STEP - 90
        paths = [lines(tree, west, south) for tree in trees]
        names = labels.get(tile, [])
        if not names and not any(paths):
            continue
        payload.extend(struct.pack("<HHH", *map(len, paths)))
        for path in paths:
            payload.extend(path)
        for rank, x, y, name in sorted(names, reverse=True):
            payload.extend(struct.pack("<HHBB", x, y, rank, len(name)))
            payload.extend(name)
    offsets.append(len(payload))
    target = Path(__file__).resolve().parents[1] / "third_party/maps/borders.bin"
    target.write_bytes(b"ADM1" + struct.pack(f"<{len(offsets)}I", *offsets) + payload)
    print(f"{sum(map(len, labels.values())):,} labels, {target.stat().st_size:,} bytes in {target}")


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
