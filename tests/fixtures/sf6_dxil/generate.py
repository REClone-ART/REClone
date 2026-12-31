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

    images = "Texture2D<float4> images[9] : register(t7);"
    sampler = "SamplerState s : register(s0);"
    header = "\n".join((arena, images, sampler))
    yield "sample_level", ps(row, "return images[r.y].SampleLevel(s,float2(0,0),0);", header=header)
    yield "sample_redirect", ps(next_row,
                                "return images[NonUniformResourceIndex(r.x)].SampleLevel("
                                "s,float2(-0.25,0.5),1.5,int2(-8,7));",
                                header=header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    # Two samplers have the same register in different spaces. A third
    # sampler only participates in an unrelated, fixed texture access.
    yield "sample_pair", ps(row, "return images[r.y].SampleLevel(a,float2(0,0),1) +",
                            "       other.SampleLevel(s,float2(0,0),2) +",
                            "       images[r.y].SampleLevel(b,float2(0,0),3);",
                            header=header + "\nTexture2D<float4> other : register(t16);\n"
                            "SamplerState a : register(s2);\nSamplerState b : register(s2, space4);")
    samplers = "SamplerState samplers[4] : register(s4, space5);"
    yield "sample_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                            f"return asfloat(x) + {fetch} + image.SampleLevel(samplers[2],float2(0,0),4);",
                            header=arena + "\n" + samplers)
    yield "sample_cube", ps(row, "return images[r.y].SampleLevel(s,float3(0,1,0),-0.5);",
                            header=header.replace("Texture2D", "TextureCube"))
    yield "sample_linear", ps(row, "return images[r.y].SampleLevel(s,0.25,2,4) +",
                              "       slices[r.y].SampleLevel(s,float2(0.5,2),1,-1);",
                              header=header.replace("Texture2D", "Texture1D") +
                              "\nTexture1DArray<float4> slices[4] : register(t16);")
    yield "sample_spatial", ps(row, "return images[r.y].SampleLevel(s,float3(0,1,2),0,int2(2,3)) +",
                               "       volume[r.y].SampleLevel(s,float3(1,2,3),0,int3(3,2,1));",
                               header=header.replace("Texture2D", "Texture2DArray") +
                               "\nTexture3D<float4> volume[8] : register(t16);")
    yield "sample_dynamic", ps(row, "return images[r.y].SampleLevel(samplers[NonUniformResourceIndex(r.z)],"
                               "float2(asfloat(r.x),0.5),asfloat(r.w));",
                               header="\n".join((arena, images, samplers)))
    yield "sample_heap_sampler", ps(row, "SamplerState state = SamplerDescriptorHeap[r.z];",
                                    "return images[r.y].SampleLevel(state,float2(0,0),0);",
                                    header=arena + "\n" + images)

    # Sample and SampleLevel have distinct opcodes. Only Sample permits
    # an unused last argument. Explicit zero and undef must stay distinct.
    yield "implicit_direct", ps(row, "return images[r.y].Sample(s,float2(0,0));", header=header)
    yield "implicit_zero", ps(row, "return images[r.y].Sample(s,float2(0,0),int2(0,0),0);", header=header)
    yield "implicit_redirect", ps(next_row,
                                  "return images[NonUniformResourceIndex(r.x)].Sample("
                                  "s,float2(-0.25,0.5),int2(-8,7),1.5);",
                                  header=header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "implicit_dynamic", ps(row, "return images[r.y].Sample(samplers[NonUniformResourceIndex(r.z)],"
                                 "float2(asfloat(r.x),0.5),int2(-1,2),asfloat(r.w));",
                                 header="\n".join((arena, images, samplers)))
    yield "implicit_pair", ps(row, "return images[r.y].Sample(a,float2(0,0)) +",
                              "       other.Sample(s,float2(0,0)) +",
                              "       images[r.y].SampleLevel(b,float2(0,0),3) +",
                              "       images[r.y].Sample(b,float2(1,0),int2(1,-2),2);",
                              header=header + "\nTexture2D<float4> other : register(t16);\n"
                              "SamplerState a : register(s2);\nSamplerState b : register(s2, space4);")
    yield "implicit_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                              f"return asfloat(x) + {fetch} + image.Sample(samplers[2],float2(0,0));",
                              header=arena + "\n" + samplers)
    yield "implicit_cube", ps(row, "return images[r.y].Sample(s,float3(0,1,0));",
                              header=header.replace("Texture2D", "TextureCube"))
    yield "implicit_linear", ps(row, "return images[r.y].Sample(s,0.25,4,0.5) +",
                                "       slices[r.y].Sample(s,float2(0.5,2),-1);",
                                header=header.replace("Texture2D", "Texture1D") +
                                "\nTexture1DArray<float4> slices[4] : register(t16);")
    yield "implicit_spatial", ps(row, "return images[r.y].Sample(s,float3(0,1,2),int2(2,3)) +",
                                 "       volume[r.y].Sample(s,float3(1,2,3),int3(3,2,1),2);",
                                 header=header.replace("Texture2D", "Texture2DArray") +
                                 "\nTexture3D<float4> volume[8] : register(t16);")
    yield "implicit_heap_sampler", ps(row, "SamplerState state = SamplerDescriptorHeap[r.z];",
                                      "return images[r.y].Sample(state,float2(0,0));",
                                      header=arena + "\n" + images)

    # SampleBias has two trailing floats. The bias is mandatory, even
    # when zero. Only the optional minimum LOD clamp may be omitted.
    yield "bias_direct", ps(row, "return images[r.y].SampleBias(s,float2(0,0),-0.75);", header=header)
    yield "bias_redirect", ps(next_row,
                              "return images[NonUniformResourceIndex(r.x)].SampleBias("
                              "s,float2(-0.25,0.5),-0.5,int2(-8,7),32);",
                              header=header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "bias_dynamic", ps(row, "return images[r.y].SampleBias(samplers[NonUniformResourceIndex(r.z)],"
                             "float2(asfloat(r.x),0.5),asfloat(r.x),int2(-1,2),asfloat(r.w));",
                             header="\n".join((arena, images, samplers)))
    yield "bias_pair", ps(row, "return images[r.y].SampleBias(a,float2(0,0),0,int2(0,0),0) +",
                          "       other.SampleBias(s,float2(0,0),1) +",
                          "       images[r.y].Sample(b,float2(0,0)) +",
                          "       images[r.y].SampleLevel(a,float2(0,0),2) +",
                          "       images[r.y].SampleBias(b,float2(1,0),3);",
                          header=header + "\nTexture2D<float4> other : register(t16);\n"
                          "SamplerState a : register(s2);\nSamplerState b : register(s2, space4);")
    # DXC limits the source bias of 16 to 15.99 in the emitted instruction.
    yield "bias_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                          f"return asfloat(x) + {fetch} + image.SampleBias(samplers[2],float2(0,0),16);",
                          header=arena + "\n" + samplers)
    shapes = "\n".join((arena, sampler, "Texture1D<float4> ramp[4] : register(t1);",
                        "Texture1DArray<float4> lines[4] : register(t5);",
                        "Texture2DArray<float4> slices[4] : register(t9);",
                        "Texture3D<float4> volumes[4] : register(t13);",
                        "TextureCube<float4> cubes[4] : register(t17);"))
    yield "bias_shapes", ps(row, "return ramp[r.y].SampleBias(s,0.25,-16,4,0.5) +",
                            "       lines[r.y].SampleBias(s,float2(0.5,2),1,-1) +",
                            "       slices[r.y].SampleBias(s,float3(0,1,2),2,int2(2,3)) +",
                            "       volumes[r.y].SampleBias(s,float3(1,2,3),3,int3(3,2,1),2) +",
                            "       cubes[r.y].SampleBias(s,float3(0,1,0),-0.5);", header=shapes)
    yield "bias_heap_sampler", ps(row, "SamplerState state = SamplerDescriptorHeap[r.z];",
                                  "return images[r.y].SampleBias(state,float2(0,0),-1);",
                                  header=arena + "\n" + images)

    # SampleGrad has separate X and Y gradient vectors. A slice contributes
    # a coordinate only. A cube has three gradient components and no offsets.
    gradients = "float2(0.25,-0.5),float2(0.75,1)"
    yield "grad_direct", ps(row, f"return images[r.y].SampleGrad(s,float2(0,0),{gradients});", header=header)
    yield "grad_redirect", ps(next_row, "return images[NonUniformResourceIndex(r.x)].SampleGrad("
                              f"s,float2(-0.25,0.5),{gradients},int2(-8,7),1.5);",
                              header=header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "grad_dynamic", ps(row, "float x = asfloat(r.x), w = asfloat(r.w);",
                             "return images[r.y].SampleGrad(samplers[NonUniformResourceIndex(r.z)],"
                             "float2(x,0.5),float2(x,w),float2(w,x+1),int2(-1,2),x);",
                             header="\n".join((arena, images, samplers)))
    yield "grad_pair", ps(row, f"return images[r.y].SampleGrad(a,float2(0,0),{gradients},int2(0,0),0) +",
                          f"       other.SampleGrad(s,float2(0,0),{gradients}) +",
                          "       images[r.y].Sample(b,float2(0,0)) +",
                          "       images[r.y].SampleBias(b,float2(0,0),-1) +",
                          "       images[r.y].SampleLevel(a,float2(0,0),2) +",
                          "       images[r.y].SampleGrad(b,float2(1,0),float2(0,0),float2(0,0));",
                          header=header + "\nTexture2D<float4> other : register(t16);\n"
                          "SamplerState a : register(s2);\nSamplerState b : register(s2, space4);")
    yield "grad_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                          f"return asfloat(x) + {fetch} + image.SampleGrad(samplers[2],float2(0,0),{gradients});",
                          header=arena + "\n" + samplers)
    yield "grad_shapes", ps(row, "return ramp[r.y].SampleGrad(s,0.25,1,-2,4,0.5) +",
                            "       lines[r.y].SampleGrad(s,float2(0.5,2),3,4,-1) +",
                            f"       slices[r.y].SampleGrad(s,float3(0,1,2),{gradients},int2(2,3)) +",
                            "       volumes[r.y].SampleGrad(s,float3(1,2,3),float3(1,2,3),float3(4,5,6),"
                            "int3(3,2,1),2) +",
                            "       cubes[r.y].SampleGrad(s,float3(0,1,0),float3(-1,0,1),float3(0,-2,3));",
                            header=shapes)
    yield "grad_heap_sampler", ps(row, "SamplerState state = SamplerDescriptorHeap[r.z];",
                                  f"return images[r.y].SampleGrad(state,float2(0,0),{gradients});",
                                  header=arena + "\n" + images)

    # SampleCmp uses a comparison sampler and a required comparison value.
    # Omitting the final clamp and passing an explicit zero are distinct.
    depth = "Texture2D<float> depth[9] : register(t7);"
    comparison = "SamplerComparisonState cmp : register(s0);"
    cmp_array = "SamplerComparisonState tests[4] : register(s4, space5);"
    cmp_header = "\n".join((arena, depth, comparison))
    yield "cmp_direct", ps(row, "return depth[r.y].SampleCmp(cmp,float2(0,0),0.375);", header=cmp_header)
    yield "cmp_redirect", ps(next_row,
                             "return depth[NonUniformResourceIndex(r.x)].SampleCmp("
                             "cmp,float2(-0.25,0.5),0.25,int2(-8,7),1.5);",
                             header=cmp_header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "cmp_dynamic", ps(row, "float x = asfloat(r.x);",
                            "return depth[r.y].SampleCmp(tests[NonUniformResourceIndex(r.z)],"
                            "float2(x,0.5),asfloat(r.w),int2(-1,2),x);",
                            header="\n".join((arena, depth, cmp_array)))
    yield "cmp_pair", ps(row, "return depth[r.y].SampleCmp(cmp,float2(0,0),0,int2(0,0),0) +",
                         "       fixedDepth.SampleCmp(cmp,float2(0,0),1) +",
                         "       depth[r.y].Sample(s,float2(0,0)) +",
                         "       depth[r.y].SampleBias(s,float2(0,0),1) +",
                         "       depth[r.y].SampleLevel(s,float2(0,0),2) +",
                         f"       depth[r.y].SampleGrad(s,float2(0,0),{gradients}) +",
                         "       depth[r.y].SampleCmp(cmp,float2(1,0),32);",
                         header=cmp_header + "\nTexture2D<float> fixedDepth : register(t16);\n"
                         "SamplerState s : register(s0, space4);")
    yield "cmp_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                         f"return asfloat(x) + {fetch} + image.SampleCmp(tests[2],float2(0,0),-0.5);",
                         header=arena + "\n" + cmp_array)
    yield "cmp_shapes", ps(row, "return ramp[r.y].SampleCmp(cmp,0.25,0.5,4,0.75) +",
                           "       lines[r.y].SampleCmp(cmp,float2(0.5,2),1,-1) +",
                           "       slices[r.y].SampleCmp(cmp,float3(0,1,2),-1,int2(2,3)) +",
                           "       cubes[r.y].SampleCmp(cmp,float3(0,1,0),2);",
                           header=shapes.replace(sampler, comparison))
    yield "cmp_cube_heap", ps(row, "TextureCube<float> cube = ResourceDescriptorHeap[r.y];",
                              "return cube.SampleCmp(cmp,float3(0,1,0),0.25);",
                              header=arena + "\n" + comparison)
    yield "cmp_heap_sampler", ps(row, "SamplerComparisonState state = SamplerDescriptorHeap[r.z];",
                                 "return depth[r.y].SampleCmp(state,float2(0,0),0.5);",
                                 header=arena + "\n" + depth)

    # SampleCmpLevelZero ends at the comparison value. Its argument types
    # match Sample and SampleLevel, which use an ordinary sampler instead.
    yield "cmp_zero_direct", ps(row, "return depth[r.y].SampleCmpLevelZero(cmp,float2(0,0),0.375);",
                                header=cmp_header)
    yield "cmp_zero_redirect", ps(next_row, "return depth[NonUniformResourceIndex(r.x)].SampleCmpLevelZero("
                                  "cmp,float2(-0.25,0.5),0.25,int2(-8,7));",
                                  header=cmp_header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "cmp_zero_dynamic", ps(row, "float x = asfloat(r.x), w = asfloat(r.w);",
                                 "SamplerComparisonState state = tests[NonUniformResourceIndex(r.z)];",
                                 "return depth[r.y].SampleCmpLevelZero(state,float2(x,0.5),w,int2(-1,2)) +",
                                 "       depth[r.y].SampleCmpLevelZero(state,float2(w,x+1),w);",
                                 header="\n".join((arena, depth, cmp_array)))
    yield "cmp_zero_pair", ps(row, "return depth[r.y].SampleCmpLevelZero(cmp,float2(0,0),0) +",
                              "       fixedDepth.SampleCmpLevelZero(cmp,float2(0,0),1) +",
                              "       depth[r.y].SampleCmp(cmp,float2(0,0),0,int2(0,0),0) +",
                              "       depth[r.y].Sample(s,float2(0,0)) +",
                              "       depth[r.y].SampleLevel(s,float2(0,0),0) +",
                              "       depth[r.y].SampleCmpLevelZero(cmp,float2(1,0),32);",
                              header=cmp_header + "\nTexture2D<float> fixedDepth : register(t16);\n"
                              "SamplerState s : register(s0, space4);")
    yield "cmp_zero_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                              f"return asfloat(x) + {fetch} + image.SampleCmpLevelZero(tests[2],float2(0,0),-0.5);",
                              header=arena + "\n" + cmp_array)
    yield "cmp_zero_shapes", ps(row, "return ramp[r.y].SampleCmpLevelZero(cmp,0.25,0.5,4) +",
                                "       lines[r.y].SampleCmpLevelZero(cmp,float2(0.5,2),1,-1) +",
                                "       slices[r.y].SampleCmpLevelZero(cmp,float3(0,1,2),-1,int2(2,3)) +",
                                "       cubes[r.y].SampleCmpLevelZero(cmp,float3(0,1,0),2);",
                                header=shapes.replace(sampler, comparison))
    yield "cmp_zero_cube_heap", ps(row, "TextureCube<float> cube = ResourceDescriptorHeap[r.y];",
                                   "return cube.SampleCmpLevelZero(cmp,float3(0,1,0),0.25);",
                                   header=arena + "\n" + comparison)
    yield "cmp_zero_heap_sampler", ps(row, "SamplerComparisonState state = SamplerDescriptorHeap[r.z];",
                                      "return depth[r.y].SampleCmpLevelZero(state,float2(0,0),0.5);",
                                      header=arena + "\n" + depth)

    # Gather takes two i32 offsets and a channel. GatherCmp adds a reference.
    # Its operand types coincide with SampleCmpLevelZero, but the third i32
    # after the coordinates is a channel instead of another offset.
    gather_states = "\n".join((arena, sampler, comparison.replace("s0", "s0, space4")))
    gather = gather_states + "\n" + images
    yield "gather_direct", ps(row, "return images[r.y].Gather(s,float2(0,0));", header=header)
    yield "gather_redirect", ps(next_row, "return images[NonUniformResourceIndex(r.x)].GatherCmpGreen("
                                 "cmp,float2(-0.25,0.5),0.25,int2(-20,63));",
                                 header="\n".join((arena, images.replace("t7", "t7, space3"),
                                                   comparison.replace("s0", "s2, space4"))))
    yield "gather_dynamic", ps(row, "float x = asfloat(r.x), w = asfloat(r.w);",
                                "SamplerComparisonState state = tests[NonUniformResourceIndex(r.z)];",
                                "return images[r.y].GatherCmpBlue(state,float2(x,0.5),w,int2(r.x,r.w)) +",
                                "       images[r.y].GatherCmpAlpha(state,float2(w,x+1),w,int2(r.x+1,-9));",
                                header="\n".join((arena, images, cmp_array)))
    yield "gather_converted", ps(row, "int2 offset = int2(int(asfloat(r.x)),uint(asfloat(r.w)));",
                                  "return images[r.y].GatherGreen(s,float2(0,1),offset);", header=header)
    yield "gather_pair", ps(row, "return images[r.y].GatherBlue(s,float2(0,0),int2(-1,2)) +",
                             "       fixedImage.GatherRed(s,float2(0,0)) +",
                             "       images[r.y].GatherCmpGreen(cmp,float2(0,0),0) +",
                             "       images[r.y].SampleCmpLevelZero(cmp,float2(0,0),0) +",
                             "       images[r.y].GatherAlpha(s,float2(1,0)) +",
                             "       images[r.y].GatherCmp(cmp,float2(1,0),32);",
                             header=gather + "\nTexture2D<float4> fixedImage : register(t16);")
    yield "gather_heap", ps(row, image, "uint x,y;", "image.GetDimensions(x,y);",
                             f"return asfloat(x) + {fetch} + image.GatherCmpAlpha(tests[2],float2(0,0),-0.5);",
                             header=arena + "\n" + cmp_array)
    yield "gather_shapes", ps(row, "return slices[r.y].GatherGreen(s,float3(0,1,2),int2(3,4)) +",
                               "       slices[r.y].GatherCmpBlue(cmp,float3(1,0,2),1,int2(5,-6)) +",
                               "       cubes[r.y].GatherAlpha(s,float3(0,1,0)) +",
                               "       cubes[r.y].GatherCmp(cmp,float3(1,0,0),-1);",
                               header=gather_states + "\nTexture2DArray<float4> slices[4] : register(t1);\n"
                               "TextureCube<float4> cubes[4] : register(t5);")
    yield "gather_integer", ps(row, "return asfloat(a[r.y].GatherAlpha(s,float2(1,0))) +",
                                "       asfloat(a[r.y].GatherCmpBlue(cmp,float2(0,1),0.5)) +",
                                "       asfloat(b[r.y].GatherGreen(s,float2(1,0))) +",
                                "       asfloat(b[r.y].GatherCmp(cmp,float2(0,1),-0.25));",
                                header=gather_states + "\nTexture2D<int> a[4] : register(t1);\n"
                                "Texture2D<uint2> b[4] : register(t5);")
    # A single four-offset HLSL call becomes four separate DXIL calls.
    yield "gather_multi", ps(row, "return images[r.y].GatherRed(s,float2(0.5,0.25),"
                              "int2(-1,2),int2(-2147483648,2147483647),int2(-5,6),int2(7,r.y));", header=header)
    yield "gather_cube_array", ps(row, "return images[r.y].GatherBlue(s,float4(1,0,0,2)) +",
                                   "       images[r.y].GatherCmp(cmp,float4(0,1,0,2),1);",
                                   header=gather.replace("Texture2D", "TextureCubeArray"))
    yield "gather_heap_sampler", ps(row, "SamplerState s = SamplerDescriptorHeap[r.z];",
                                     "SamplerComparisonState cmp = SamplerDescriptorHeap[r.w];",
                                     "return images[r.y].Gather(s,float2(0,0)) +",
                                     "       images[r.y].GatherCmp(cmp,float2(0,0),0.5);",
                                     header=arena + "\n" + images)

    # Status is lane 4 of the resource result, even when no color lane survives.
    sample_status = "float4 v = images[r.y].Sample(s,float2(0,0),int2(0,0),0,a);"
    yield "status_direct", ps(row, "uint a;", sample_status, "return v + CheckAccessFullyMapped(a);", header=header)
    yield "status_select", ps(row, "uint a;", sample_status, "return CheckAccessFullyMapped(a) ? v : 0;", header=header)
    yield "status_zext", ps(row, "uint a;",
                            "images[r.y].Load(int3(0,0,0),int2(0,0),a);",
                            "return asfloat(uint(CheckAccessFullyMapped(a)));", header=arena + "\n" + images)
    yield "status_arena", ps("uint a;", "uint4 r = BindlessBuffer.Load((materialHandle >> 4) + 1,a);",
                             f"return {load} + CheckAccessFullyMapped(a);", header=arena + "\n" + images)
    yield "status_redirect", ps(next_row, "uint a,b;",
                                "float4 v = images[NonUniformResourceIndex(r.x)].GatherCmpGreen("
                                "cmp,float2(0,1),0.25,int2(-1,2),a);",
                                "uint w = bins[r.y].Load(0,b);",
                                "return v + asfloat(w) + CheckAccessFullyMapped(b) + CheckAccessFullyMapped(a);",
                                header=pair_header + "\n" + comparison)
    yield "status_samples", ps(row, "uint a,b,c;",
                               "float4 v = images[r.y].SampleLevel(s,float2(0,0),2,int2(0,0),a);",
                               "v += images[r.y].SampleBias(s,float2(1,0),-1,int2(0,1),0,b);",
                               f"v += images[r.y].SampleGrad(s,float2(0,1),{gradients},int2(0,0),1,c);",
                               "return v + CheckAccessFullyMapped(c) + CheckAccessFullyMapped(a) + "
                               "CheckAccessFullyMapped(b);", header=header)
    yield "status_comparison", ps(row, "uint a,b;",
                                  "float v = depth[r.y].SampleCmp(cmp,float2(0,0),0.5,int2(0,0),0,a);",
                                  "v += depth[r.y].SampleCmpLevelZero(cmp,float2(1,0),0.5,int2(0,0),b);",
                                  "return v + CheckAccessFullyMapped(a) + CheckAccessFullyMapped(b);",
                                  header=cmp_header)
    yield "status_multi", ps(row, "uint a;",
                             "float4 v = images[r.y].GatherRed(s,float2(0,1),"
                             "int2(-1,2),int2(3,4),int2(-5,6),int2(7,8),a);",
                             "return v + CheckAccessFullyMapped(a);", header=header)
    yield "status_heap", ps(row, image, data, "uint x,y,a,b;", "image.GetDimensions(x,y);",
                            "float4 v = image.Load(int3(0,0,0),int2(0,0),a);",
                            "uint w = data.Load(4,b);",
                            "return v + asfloat(w) + asfloat(x) + CheckAccessFullyMapped(a) + "
                            "CheckAccessFullyMapped(b);")
    yield "status_integer", ps(row, "uint a,b;",
                               "uint4 v = images[r.y].Load(int3(0,0,0),int2(0,0),a);",
                               "uint4 w = images[r.y].GatherCmpBlue(cmp,float2(0,1),0.5,int2(1,2),b);",
                               "return asfloat(v) + asfloat(w) + CheckAccessFullyMapped(b) + "
                               "CheckAccessFullyMapped(a);", header=gather.replace("float4", "uint4"))
    yield "status_mixed", ps(row, "uint a,b,c;",
                             "float4 v = images[r.y].Load(int3(0,0,0),int2(0,0),a);",
                             "v += fixedImage.Load(int3(1,0,0),int2(0,0),b);",
                             "v += images[r.y].Load(int3(2,0,0));",
                             "v += images[r.y].Load(int3(3,0,0),int2(0,0),c);",
                             "return v + CheckAccessFullyMapped(a) + CheckAccessFullyMapped(b) + "
                             "CheckAccessFullyMapped(c);",
                             header=arena + "\n" + images + "\nTexture2D<float4> fixedImage : register(t16);")

    # CalculateLOD takes spatial coordinates only, even for array textures.
    # Both HLSL forms use the same opcode with a different final i1.
    yield "lod_direct", ps(row, "return images[r.y].CalculateLevelOfDetail(s,float2(0,0));", header=header)
    yield "lod_redirect", ps(next_row, "return images[NonUniformResourceIndex(r.x)]."
                             "CalculateLevelOfDetailUnclamped(s,float2(-0.25,0.5));",
                             header=header.replace("t7", "t7, space3").replace("s0", "s2, space4"))
    yield "lod_shapes", ps(row, "return ramp[r.y].CalculateLevelOfDetail(s,0.25) +",
                           "       lines[r.y].CalculateLevelOfDetailUnclamped(s,0.5) +",
                           "       slices[r.y].CalculateLevelOfDetail(s,float2(0,1)) +",
                           "       volumes[r.y].CalculateLevelOfDetailUnclamped(s,float3(1,2,3)) +",
                           "       cubes[r.y].CalculateLevelOfDetail(s,float3(0,1,-1));", header=shapes)
    yield "lod_integer", ps(row, "return a[r.y].CalculateLevelOfDetail(s,float2(1,0)) +",
                            "       b[r.y].CalculateLevelOfDetailUnclamped(s,float2(0,1));",
                            header=arena + "\n" + sampler + "\nTexture2D<int> a[4] : register(t1);\n"
                            "Texture2D<uint2> b[4] : register(t5);")
    yield "lod_dynamic", ps(row, "float x = asfloat(r.x), w = asfloat(r.w);",
                            "SamplerState state = samplers[NonUniformResourceIndex(r.z)];",
                            "return images[r.y].CalculateLevelOfDetail(state,float2(x,w)) +",
                            "       images[r.y].CalculateLevelOfDetailUnclamped(state,float2(w,x+1));",
                            header="\n".join((arena, images, samplers)))
    yield "lod_mixed", ps(row, "uint a;",
                          "float u = images[r.y].CalculateLevelOfDetail(s,float2(0,1));",
                          "float v = fixedImage.CalculateLevelOfDetail(s,float2(2,3));",
                          "float4 c = images[r.y].SampleLevel(s,float2(0,1),u,int2(0,0),a);",
                          "float w = images[r.y].CalculateLevelOfDetailUnclamped(other,float2(0,1));",
                          "return c + v + w + CheckAccessFullyMapped(a);",
                          header=header + "\nTexture2D<float4> fixedImage : register(t16);\n"
                          "SamplerState other : register(s0, space4);")
    yield "lod_heap", ps(row, image, data.replace("r.z", "r.y"), "uint x,y;", "image.GetDimensions(x,y);",
                         "return asfloat(x) + asfloat(data.Load(0)) + "
                         "image.CalculateLevelOfDetail(samplers[2],float2(0,1));",
                         header=arena + "\n" + samplers)
    yield "lod_cube_array", ps(row, "return images[r.y].CalculateLevelOfDetail(s,float3(1,0,0));",
                               header=header.replace("Texture2D", "TextureCubeArray"))
    yield "lod_heap_sampler", ps(row, "SamplerState state = SamplerDescriptorHeap[r.z];",
                                 "return images[r.y].CalculateLevelOfDetail(state,float2(0,1));",
                                 header=arena + "\n" + images)

    # Heap positions are independent of sampler registers, including s0.
    yield "heap_samp_mixed", ps(row, "SamplerState a = SamplerDescriptorHeap[0];",
                                "SamplerComparisonState b = SamplerDescriptorHeap[0xffffffffu];",
                                "return images[r.y].Sample(s,float2(0,1)) +",
                                "       images[r.y].Sample(a,float2(1,0)) +",
                                "       images[r.y].GatherCmpGreen(b,float2(0,1),0.25);", header=header)
    yield "heap_samp_dual", ps(row, image, "uint status;",
                               "SamplerState state = SamplerDescriptorHeap[NonUniformResourceIndex(r.z)];",
                               "float lod = image.CalculateLevelOfDetailUnclamped(state,float2(1,0));",
                               "float4 v = image.SampleLevel(state,float2(1,0),lod,int2(-1,2),status);",
                               "return v + CheckAccessFullyMapped(status) + images[r.y].Sample(state,float2(0,1));",
                               header=arena + "\n" + images)
    yield "heap_samp_redirect", ps(next_row,
                                   "SamplerComparisonState state = SamplerDescriptorHeap[NonUniformResourceIndex(r.x)];",
                                   "return images[r.x].SampleCmpLevelZero(state,float2(1,0),0.5);",
                                   header=arena + "\n" + images)
    yield "heap_samp_changed", ps(row, "SamplerState a = SamplerDescriptorHeap[r.z+1];",
                                  "SamplerState b = SamplerDescriptorHeap[x];",
                                  "return images[r.y].Sample(a,float2(0,1)) + images[r.y].Sample(b,float2(1,0));",
                                  header=arena + "\n" + images, inputs=f"{handle}, {other}")

    # DXC can merge creations for a shared word despite different HLSL markings.
    varying_image = image.replace("r.y", "NonUniformResourceIndex(r.y)")
    yield "resource_pair", ps(row, varying_image, data, result)
    yield "resource_shared", ps(row, varying_image, data.replace("r.z", "r.y"), result)
    yield "resource_redirect", ps(next_row, image.replace("r.y", "r.x"),
                                  data.replace("r.z", "NonUniformResourceIndex(r.y)"), result)
    yield "resource_dual", ps(row, varying_image, "uint status;",
                              "SamplerState state = SamplerDescriptorHeap[r.z];",
                              "float lod = image.CalculateLevelOfDetail(state,float2(0,1));",
                              "float4 v = image.SampleLevel(state,float2(0,1),lod,int2(0,0),status);",
                              "return v + CheckAccessFullyMapped(status);")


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
