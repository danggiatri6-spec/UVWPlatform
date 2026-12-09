"""Conservative OBJ-to-Blender source-vertex correspondence authoring."""
from __future__ import annotations
import math
from collections import defaultdict
from pathlib import Path

class SourceVertexMapError(ValueError):
    pass

def read_obj_positions(path):
    """Read raw OBJ vertex records in file order; indices are zero-based."""
    positions = []
    try:
        with Path(path).open("r", encoding="utf-8", errors="strict") as stream:
            for line_number, line in enumerate(stream, 1):
                fields = line.split("#", 1)[0].split()
                if not fields or fields[0] != "v":
                    continue
                if len(fields) < 4:
                    raise SourceVertexMapError(f"OBJ line {line_number} has an incomplete vertex record")
                try:
                    xyz = tuple(float(value) for value in fields[1:4])
                    weight = float(fields[4]) if len(fields) >= 5 else 1.0
                except ValueError as exc:
                    raise SourceVertexMapError(f"OBJ line {line_number} has invalid vertex coordinates") from exc
                if (not all(math.isfinite(value) for value in xyz)
                        or not math.isfinite(weight) or weight == 0.0):
                    raise SourceVertexMapError(f"OBJ line {line_number} has non-finite coordinates or invalid homogeneous weight")
                positions.append(tuple(value / weight for value in xyz))
    except UnicodeDecodeError as exc:
        raise SourceVertexMapError("OBJ must be UTF-8 text") from exc
    if not positions:
        raise SourceVertexMapError("OBJ contains no vertex records")
    return positions

def transform_source_positions(source_positions, matrix):
    """Apply an explicit row-major affine 4x4 source-to-target transform."""
    if len(matrix) != 16:
        raise SourceVertexMapError("Source-to-mesh transform must contain 16 row-major values")
    values = tuple(float(value) for value in matrix)
    if not all(math.isfinite(value) for value in values):
        raise SourceVertexMapError("Source-to-mesh transform contains non-finite values")
    if any(abs(values[index] - expected) > 1e-12
           for index, expected in ((12, 0.0), (13, 0.0), (14, 0.0), (15, 1.0))):
        raise SourceVertexMapError("Source-to-mesh transform must be affine (last row 0,0,0,1)")
    transformed = []
    for index, position in enumerate(source_positions):
        if len(position) != 3:
            raise SourceVertexMapError(f"Source vertex {index} is not a 3D coordinate")
        x, y, z = (float(value) for value in position)
        if not all(math.isfinite(value) for value in (x, y, z)):
            raise SourceVertexMapError(f"Source vertex {index} has non-finite coordinates")
        result = (
            values[0] * x + values[1] * y + values[2] * z + values[3],
            values[4] * x + values[5] * y + values[6] * z + values[7],
            values[8] * x + values[9] * y + values[10] * z + values[11],
        )
        if not all(math.isfinite(value) for value in result):
            raise SourceVertexMapError(f"Transformed source vertex {index} is non-finite")
        transformed.append(result)
    return transformed


def build_source_vertex_map(source_positions, target_positions, tolerance=1e-6):
    """Map target vertices to unique nearby OBJ vertices.

    Coordinates must be in the same object-local space. A target is accepted
    only when exactly one source vertex lies within the Euclidean tolerance.
    Multiple target vertices may map to one source vertex (e.g. seam splits).
    """
    if isinstance(tolerance, bool) or not isinstance(tolerance, (int, float)):
        raise SourceVertexMapError("Tolerance must be a finite positive number")
    tolerance = float(tolerance)
    if not math.isfinite(tolerance) or tolerance <= 0:
        raise SourceVertexMapError("Tolerance must be a finite positive number")
    if not source_positions or not target_positions:
        raise SourceVertexMapError("Source and target meshes must both contain vertices")

    def checked(position, label, index):
        if len(position) != 3:
            raise SourceVertexMapError(f"{label} vertex {index} is not a 3D coordinate")
        xyz = tuple(float(value) for value in position)
        if not all(math.isfinite(value) for value in xyz):
            raise SourceVertexMapError(f"{label} vertex {index} has non-finite coordinates")
        return xyz

    def cell(position):
        return tuple(math.floor(value / tolerance) for value in position)

    source = [checked(p, "Source", i) for i, p in enumerate(source_positions)]
    targets = [checked(p, "Target", i) for i, p in enumerate(target_positions)]
    buckets = defaultdict(list)
    for source_id, position in enumerate(source):
        buckets[cell(position)].append((source_id, position))

    offsets = tuple((x, y, z) for x in (-1, 0, 1)
                    for y in (-1, 0, 1) for z in (-1, 0, 1))
    tolerance_squared = tolerance * tolerance
    result = []
    for target_id, position in enumerate(targets):
        base = cell(position)
        matches = []
        for offset in offsets:
            key = tuple(base[axis] + offset[axis] for axis in range(3))
            for source_id, candidate in buckets.get(key, ()):
                distance_squared = sum((position[axis] - candidate[axis]) ** 2 for axis in range(3))
                if distance_squared <= tolerance_squared:
                    matches.append(source_id)
                    if len(matches) > 1:
                        break
            if len(matches) > 1:
                break
        if not matches:
            raise SourceVertexMapError(
                f"Target vertex {target_id} has no OBJ source vertex within tolerance {tolerance:g}"
            )
        if len(matches) != 1:
            raise SourceVertexMapError(
                f"Target vertex {target_id} ambiguously matches multiple OBJ source vertices"
            )
        result.append(matches[0])
    return result
