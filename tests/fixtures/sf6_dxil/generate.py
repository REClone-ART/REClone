"""Reproduce the original PS 6.6 fixtures with Microsoft DXC v1.10.2611.

Pass the paths to dxc and dxv. Compare the output by default. Use --write
to refresh fixtures intentionally. Normal CTest needs neither program.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile


def shaders():
    arena = "StructuredBuffer<uint4> BindlessBuffer : register(t0);"
    handle = "nointerpolation uint materialHandle : MATERIALHANDLE0"
    row = "const uint4 r = BindlessBuffer[(materialHandle >> 4) + 1];"
    image = "Texture2D<float4> image = ResourceDescriptorHeap[r.y];"
    data = "ByteAddressBuffer data = ResourceDescriptorHeap[r.z];"
    fetch = "image.Load(int3(0,0,0))"
    result = f"return {fetch} + asfloat(data.Load(0));"

    def ps(*lines, header=arena, inputs=handle):
        body = "".join(f"    {line}\n" for line in lines)
        return f"{header}\n\nfloat4 main({inputs}) : SV_Target {{\n{body}}}\n"

    pair = ps(row, image, data, result)
    tex = ps(row, image, f"return {fetch};")
    other = "nointerpolation uint x : TEXCOORD0"
    yield "direct", pair
    yield "redirected", pair.replace("r.y", "r.x").replace("r.z", "r.y").replace("+ 1", "+ 2")
    yield "shared_lane", pair.replace("r.z", "r.y")
    yield "index1", pair.replace("MATERIALHANDLE0", "MATERIALHANDLE1")
    yield "slot3", pair.replace("t0", "t3")
    yield "reserved", tex.replace("r.y", "r.w")
    yield "word_only", ps(row, "return asfloat(r.y);")
    yield "unused_word", ps(row, image, "return 0;")
    yield "modified_index", tex.replace("r.y", "r.y + 1")
    yield "wrong_stride", tex.replace("uint4", "uint2")
    yield "wrong_kind", tex.replace("Texture2D", "Texture3D").replace("int3(0,0,0)", "int4(0,0,0,0)")
    yield "size_and_load", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);", f"return {fetch} + asfloat(x);")
    yield "raw_dimensions", ps(row, data, "uint n;", "data.GetDimensions(n);", "return asfloat(n);")
    yield "second_input", ps(row, image, data, result[:-1] + " + asfloat(x);", inputs=f"{other}, {handle}")
    yield "schema_decoy", ps(row.replace("materialHandle", "x"), image, data,
                             result[:-1] + " + asfloat(materialHandle);", inputs=f"{handle}, {other}")
    yield "field4", ps(row.replace("uint4", "Record"), image.replace("r.y", "r.image"), f"return {fetch};",
                       header="struct Record { uint base; uint image; uint2 other; };\n" + arena.replace("uint4", "Record"))

    textures = "Texture2D<float4> images[128] : register(t1);"
    buffers = "ByteAddressBuffer bins[128] : register(t1);"
    load = "images[r.y].Load(int3(0,0,0))"
    raw = "asfloat(bins[r.z].Load(0))"
    yield "bound_texture", ps(row, f"return {load};", header=arena + "\n" + textures)
    yield "bound_raw", ps(row, f"return {raw};", header=arena + "\n" + buffers)
    pair_header = (arena + "\nTexture2D<float4> images[9] : register(t7);\n"
                   "ByteAddressBuffer bins[4] : register(t7, space3);")
    dynamic = raw.replace("r.z", "NonUniformResourceIndex(r.z)")
    yield "bound_pair", ps(row, f"return {load} + {dynamic};", header=pair_header)
    next_row = row.replace("+ 1", "+ 2")
    yield "bound_redirect", ps(next_row, "return images[r.x].Load(int3(0,0,0)) + asfloat(bins[r.y].Load(0));",
                               header=pair_header.replace("t7, space3", "t16"))
    yield "bound_zero", ps(row, "uint x,y;", "images[r.y].GetDimensions(x,y);", "return asfloat(x);",
                           header=arena.replace("t0", "t11") + "\nTexture2D<float4> images[9] : register(t0);")
    yield "bound_dimensions", ps(next_row, "uint n;", "bins[r.x].GetDimensions(n);", "return asfloat(n);",
                                 header=arena + "\n" + buffers)
    yield "bound_hybrid", ps(row, image, f"return {fetch} + {load};", header=arena + "\n" + textures)
    yield "bound_changed", ps(row, "return images[r.y+1].Load(int3(0,0,0)) + asfloat(bins[x].Load(0));",
                              header=pair_header, inputs=f"{handle}, {other}")
    yield "bound_unlimited", ps(row, f"return {load};", header=arena + "\n" + textures.replace("[128]", "[]"))
    yield "bound_shared", ps(row, f"return {load} + asfloat(bins[r.y].Load(0));", header=pair_header)
    yield "bound_uint", ps(row, f"return asfloat({load}.x);",
                           header=arena + "\n" + textures.replace("float4", "uint2"))
    yield "bound_tail", ps(row, "return images[r.w].Load(int3(0,0,0));", header=arena + "\n" + textures)
    cube = "TextureCube<int> cubes[7] : register(t33, space5);"
    slots = "struct Slots { uint words[2]; };"
    record = "struct Record { float base; Slots slots; uint other; };"
    yield "bound_cube", ps(row.replace("uint4", "Record"), "uint x,y;",
                           "cubes[NonUniformResourceIndex(r.slots.words[0])].GetDimensions(x,y);",
                           "return asfloat(x);",
                           header="\n".join((slots, record, arena.replace("uint4", "Record"), cube)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dxc", type=Path)
    parser.add_argument("dxv", type=Path)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        for name, source in shaders():
            src = Path(tmp) / (name + ".hlsl")
            dst = src.with_suffix(".dxil")
            src.write_bytes(source.encode("ascii"))
            subprocess.run([args.dxc.resolve(), "-T", "ps_6_6", "-E", "main", "-HV", "2021",
                            "-O3", "-Qstrip_reflect", "-Fo", dst.name, src.name], cwd=tmp, check=True)
            subprocess.run([args.dxv.resolve(), dst.name], cwd=tmp, check=True)
            target = Path(__file__).with_name(dst.name)
            if args.write:
                target.write_bytes(dst.read_bytes())
            elif target.read_bytes() != dst.read_bytes():
                raise SystemExit(f"Generated bytes differ for {name}")


if __name__ == "__main__":
    main()
