"""Cross-check a native RE3 scene trace with Python struct and the original schema."""

import math
from pathlib import Path
import struct
import uuid

from download_schemas import DEFAULT_MANIFEST, load_manifest, read_cached_schema, verify_schema
from schema_document import read_classes


def field_schema():
    manifest = load_manifest(DEFAULT_MANIFEST.with_name("reasy_manifest.json"))
    entry, = [e for e in manifest["schemas"] if e["id"] == "re3-legacy"]
    path = Path(__file__).resolve().parents[2] / "resources/metadata/schemas" / entry["filename"]
    data = read_cached_schema(path)
    verify_schema(data, entry)
    return {int(key, 16): value for key, value in read_classes(data, "reasy_json").items()}


FORMATS = {
    "Bool": "?", "S8": "b", "S16": "h", "S32": "i", "S64": "q",
    "U8": "B", "U16": "H", "U32": "I", "U64": "Q", "F32": "f", "F64": "d",
    "Object": "I", "UserData": "I", "Color": "4B", "RangeI": "2i", "Range": "2f",
    "Float2": "2f", "Float3": "3f", "Float4": "4f", "Int2": "2i", "Uint2": "2I",
    "Vec2": "2f8x", "Vec3": "3f4x", "Vec4": "4f", "Quaternion": "4f", "Mat4": "16f",
}


def check_value(token, raw, row):
    if token in ("String", "Resource"):
        text = raw[4:].decode("utf-16-le")
        if text and (not text.endswith("\0") or "\0" in text[:-1]):
            raise ValueError("Invalid counted UTF-16 field")
        expected = text[:-1]
    elif token in ("Guid", "GameObjectRef", "Uri"):
        expected = str(uuid.UUID(bytes_le=raw))
    elif token in FORMATS:
        if token == "Bool" and raw[0] > 1:
            raise ValueError("Noncanonical boolean")
        unpacked = struct.unpack("<" + FORMATS[token], raw)
        values = [None if isinstance(v, float) and not math.isfinite(v) else v for v in unpacked]
        expected = values[0] if len(values) == 1 else values
    elif row.get("opaque") and "value" not in row:
        return
    else:
        raise ValueError(f"Unexpected semantic value for {token}")
    if row["value"] != expected:
        raise ValueError(f"{token} value disagrees at byte {row['file_offset']}")


def verify_trace(data, report, schema):
    """Derive the cursor from the file header, independent of reported spans."""
    base, = struct.unpack_from("<Q", data, 56)
    count, external_count, _, table, offset, userdata = struct.unpack_from("<IIIQQQ", data, base + 12)
    start = cursor = base + offset
    external = {struct.unpack_from("<I", data, base + userdata + 16*i)[0]: i
                for i in range(external_count)}
    rsz = report["rsz"]
    if (not rsz["fields_decoded"] or len(rsz["instances"]) != count
            or len(external) != external_count):
        raise ValueError("Inconsistent instance inventory")
    fields = values = gaps = opaque = 0

    def take(row, align, size, string=False):
        nonlocal cursor, gaps
        at = (cursor + align - 1) // align * align
        if string:
            size = 4 + 2 * struct.unpack_from("<I", data, at)[0]
        end = at + size
        if (end > len(data) or row["file_offset"] != at or row["rsz_offset"] != at - base
                or row["payload_offset"] != at - start or row["size"] != size
                or row["gap_hex"] != data[cursor:at].hex() or row["raw_hex"] != data[at:end].hex()):
            raise ValueError(f"Field span disagrees at byte {at}")
        gaps += at - cursor
        cursor = end
        return data[at:end]

    for index, row in enumerate(rsz["instances"]):
        key, crc = struct.unpack_from("<II", data, base + table + index*8)
        if (row["index"] != index or int(row["type_id"], 16) != key or int(row["crc"], 16) != crc
                or row.get("external_row") != external.get(index)):
            raise ValueError(f"Instance identity disagrees at {index}")
        if index and (schema[key]["name"] != row["reasy_name"] or int(schema[key]["crc"], 16) != crc):
            raise ValueError(f"Schema mismatch at instance {index}")
        declared = [] if not index or index in external else schema[key]["fields"]
        if len(declared) != len(row["fields"]):
            raise ValueError(f"Different field count at instance {index}")
        for ordinal, (descriptor, field) in enumerate(zip(declared, row["fields"])):
            fields += 1
            if (field["ordinal"] != ordinal or any(field[k] != descriptor[k] for k in
                    ("type", "name", "array", "original_type")) or
                    field["alignment"] != descriptor["align"] or field["declared_size"] != descriptor["size"]):
                raise ValueError(f"Field identity disagrees at {index}/{ordinal}")
            if descriptor["array"]:
                length, = struct.unpack("<I", take(field, 4, 4))
                elements = field["elements"]
                if length != len(elements) or length != field["count"]:
                    raise ValueError(f"Array count disagrees at {index}/{ordinal}")
            else:
                elements = [field]
            token = descriptor["type"]
            for element, part in enumerate(elements):
                if descriptor["array"] and part["index"] != element:
                    raise ValueError("Wrong array element index")
                raw = take(part, descriptor["align"], descriptor["size"], token in ("String", "Resource"))
                check_value(token, raw, part)
                if token in ("Object", "UserData"):
                    target = part["value"]
                    ref = part["reference"]
                    if (target >= count or ref.get("external_row") != external.get(target)
                            or (target and ref["target_class"] != rsz["instances"][target]["reasy_name"])
                            or (target == 0) != (ref["relation"] == "null")):
                        raise ValueError(f"Invalid target at {index}/{ordinal}")
                values += 1
                opaque += int(part.get("opaque", False))
    totals = dict(field_count=fields, value_count=values, gap_bytes=gaps,
                  opaque_count=opaque, consumed_bytes=cursor - start)
    if cursor != len(data) or any(rsz["field_trace"][k] != v for k, v in totals.items()):
        raise ValueError("Field totals or payload endpoint disagree")
    return totals
