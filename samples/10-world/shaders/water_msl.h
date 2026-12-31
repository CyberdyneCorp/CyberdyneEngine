#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

#include <array>

namespace cy::sample::world {

#ifndef CY_SAMPLE_WORLD_JOIN_MSL
#    define CY_SAMPLE_WORLD_JOIN_MSL
template <usize... Sizes>
constexpr auto join_msl(const char (&... parts)[Sizes]) {
    std::array<char, (Sizes + ...) - sizeof...(Sizes) + 1> output{};
    usize at = 0;
    const auto append = [&]<usize Size>(const char (&part)[Size]) {
        for (usize i = 0; i + 1 < Size; ++i) {
            output[at++] = part[i];
        }
    };
    (append(parts), ...);
    return output;
}
#endif

/// water_vertex.metal, 1580 bytes.
inline constexpr char kWaterVertexMsl[] =
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 3268 "core.meta.slang"
struct waterVertex_Result_0
{
    float4 clip_0 [[position]];
    float3 world_0 [[user(TEXCOORD)]];
    float3 normal_0 [[user(TEXCOORD_1)]];
    float3 color_0 [[user(TEXCOORD_2)]];
};


#line 3268
struct vertexInput_0
{
    float3 position_0 [[attribute(0)]];
    float3 normal_1 [[attribute(1)]];
    float3 color_1 [[attribute(2)]];
};


#line 7 "water_params.slang"
struct WorldPush_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 row3_0;
    float4 light_0;
    float4 eye_0;
    float4 sun_0;
    float4 ambient_0;
};


#line 140 "water.slang"
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_2;
    float3 color_2;
};


#line 140
[[vertex]] waterVertex_Result_0 waterVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 151
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_2 = _S1.normal_1;
    (&output_0)->color_2 = _S1.color_1;

#line 157
    thread waterVertex_Result_0 _S3;

#line 157
    (&_S3)->clip_0 = output_0.clip_1;

#line 157
    (&_S3)->world_0 = output_0.world_1;

#line 157
    (&_S3)->normal_0 = output_0.normal_2;

#line 157
    (&_S3)->color_0 = output_0.color_2;

#line 157
    return _S3;
}

)cy_msl";

/// water_fragment.metal, 103364 bytes.
inline const auto kWaterFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 621 "water_shading.slang"
struct WaterFoam_0
{
    float base_0;
    float total_0;
    float filmColumn_0;
};


#line 25 "water_params.slang"
struct WaterParams_0
{
    float4 inverse0_0;
    float4 inverse1_0;
    float4 inverse2_0;
    float4 inverse3_0;
    float4 viewport_0;
    float4 extinction_0;
    float4 inScatter_0;
    float4 surface_0;
    float4 caustic_0;
    float4 opticalDetail_0;
    float4 probeHorizon_0;
    float4 probeZenith_0;
    float4 probeGround_0;
    array<float4, int(16)> trains_0;
    array<float4, int(4)> phases_0;
    array<float4, int(48)> ripples_0;
    float4 dive_0;
    float4 mesh_0;
    float4 sea_0;
};


#line 311 "water.slang"
struct WaterSurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> reflection_0;
    WaterParams_0 device* params_0;
};


#line 7 "water_params.slang"
struct WorldPush_0
{
    float4 row0_0;
    float4 row1_0;
    float4 row2_0;
    float4 row3_0;
    float4 light_0;
    float4 eye_0;
    float4 sun_0;
    float4 ambient_0;
};


#line 49 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 49
struct KernelContext_0
{
    WaterSurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
};


#line 714 "water_shading.slang"
float3 foamRadiance_0(const WaterFoam_0 thread* foam_0, float3 direct_0, float lambert_0, KernelContext_0 thread* kernelContext_0)
{

#line 724
    return float3(0.89999997615814209)  * (kernelContext_0->push_0->ambient_0.xyz + direct_0 * float3(lambert_0) );
}


#line 714
float3 foamRadiance_1(const WaterFoam_0 thread* foam_1, float3 direct_1, float lambert_1, KernelContext_0 thread* kernelContext_1)
{
    float3 radiance_0 = float3(0.89999997615814209)  * (kernelContext_1->push_0->ambient_0.xyz + direct_1 * float3(lambert_1) );

#line 724
    return mix(radiance_0, mix(radiance_0, float3(dot(radiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((foam_1->total_0 - foam_1->base_0) / max(foam_1->total_0, 0.00009999999747379))) );
}


#line 140 "water.slang"
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_0;
    float3 normal_0;
    float3 color_0;
};


#line 157 "water_shading.slang"
struct SurfaceDetail_0
{
    float3 normal_1;
    float folding_0;
    float unresolvedSlope_0;
};


#line 142 "../../../src/rendering/shaders/cy/field.slang"
struct CyFieldSample_0
{
    float4 value_0;
    bool resolved_0;
};

bool cyFieldIsImage_0(uint device* image_words_0)
{

#line 148
    bool _S1;

    if(image_words_0[int(0)] == 1129924164U)
    {

#line 150
        _S1 = image_words_0[int(1)] == 1U;

#line 150
    }
    else
    {

#line 150
        _S1 = false;

#line 150
    }

#line 150
    return _S1;
}


#line 118
struct CyFieldHeader_0
{
    uint components_0;
    uint encoding_0;
    uint interpolation_0;
    uint rule_0;
    uint verticalCells_0;
    float cellMetres_0;
    float verticalMetres_0;
    float verticalOrigin_0;
    float rangeMin_0;
    float rangeMax_0;
    array<float, int(4)> defaults_0;
    uint entries_0;
    int originTileX_0;
    int originTileZ_0;
};


#line 153
CyFieldHeader_0 cyFieldReadHeader_0(uint device* image_words_1)
{

    uint packed_0 = image_words_1[int(2)];

#line 155
    thread CyFieldHeader_0 header_0;

    (&header_0)->components_0 = packed_0 & 255U;
    (&header_0)->encoding_0 = (packed_0 >> 8U) & 255U;
    (&header_0)->interpolation_0 = (packed_0 >> 16U) & 255U;
    (&header_0)->rule_0 = (packed_0 >> 24U) & 255U;
    (&header_0)->verticalCells_0 = image_words_1[int(3)];
    (&header_0)->cellMetres_0 = (as_type<float>((image_words_1[int(4)])));
    (&header_0)->verticalMetres_0 = (as_type<float>((image_words_1[int(5)])));
    (&header_0)->verticalOrigin_0 = (as_type<float>((image_words_1[int(6)])));
    (&header_0)->rangeMin_0 = (as_type<float>((image_words_1[int(7)])));
    (&header_0)->rangeMax_0 = (as_type<float>((image_words_1[int(8)])));

#line 166
    uint index_0 = 0U;
    for(;;)
    {

#line 167
        if(index_0 < 4U)
        {
        }
        else
        {

#line 167
            break;
        }
        (&header_0)->defaults_0[index_0] = (as_type<float>((image_words_1[9U + index_0])));

#line 167
        index_0 = index_0 + 1U;

#line 167
    }



    (&header_0)->entries_0 = image_words_1[int(13)];
    (&header_0)->originTileX_0 = (as_type<int>((image_words_1[int(14)])));
    (&header_0)->originTileZ_0 = (as_type<int>((image_words_1[int(15)])));
    return header_0;
}


#line 404
struct CyFieldTile_0
{
    uint layer_0;
    int x_0;
    int z_0;
    uint payload_0;
};


#line 318
int cyFieldIfloor_0(float value_1)
{
    return int(floor(value_1));
}


#line 312
int cyFieldFloorDiv_0(int value_2, int divisor_0)
{
    int quotient_0 = value_2 / divisor_0;
    int _S2 = value_2 % divisor_0;

#line 315
    bool _S3;

#line 315
    if(_S2 != int(0))
    {

#line 315
        _S3 = (value_2 < int(0)) != (divisor_0 < int(0));

#line 315
    }
    else
    {

#line 315
        _S3 = false;

#line 315
    }

#line 315
    int _S4;

#line 315
    if(_S3)
    {

#line 315
        _S4 = quotient_0 - int(1);

#line 315
    }
    else
    {

#line 315
        _S4 = quotient_0;

#line 315
    }

#line 315
    return _S4;
}


#line 280
bool cyFieldFindEntry_0(uint device* image_words_2, const CyFieldHeader_0 thread* header_1, uint layer_1, int tileX_0, int tileZ_0, uint thread* payloadWords_0)
{

    *payloadWords_0 = 0U;

)cy_msl",
    R"cy_msl(#line 283
    uint low_0 = 0U;

#line 283
    uint high_0 = header_1->entries_0;


    for(;;)
    {

#line 286
        if(low_0 < high_0)
        {
        }
        else
        {

#line 286
            break;
        }
        uint middle_0 = low_0 + (high_0 - low_0) / 2U;
        uint base_1 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_1];
        int entryX_0 = (as_type<int>((image_words_2[base_1 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_1 + 2U])));

#line 292
        bool _S5;
        if(entryLayer_0 < layer_1)
        {

#line 293
            _S5 = true;

#line 293
        }
        else
        {

#line 293
            if(entryLayer_0 == layer_1)
            {

#line 293
                _S5 = entryZ_0 < tileZ_0;

#line 293
            }
            else
            {

#line 293
                _S5 = false;

#line 293
            }

#line 293
        }

#line 293
        bool before_0;

#line 293
        bool _S6;

#line 293
        if(_S5)
        {

#line 293
            before_0 = true;

#line 293
        }
        else
        {

#line 294
            if(entryLayer_0 == layer_1)
            {

#line 294
                before_0 = entryZ_0 == tileZ_0;

#line 294
            }
            else
            {

#line 294
                before_0 = false;

#line 294
            }

#line 294
            if(before_0)
            {

#line 294
                _S6 = entryX_0 < tileX_0;

#line 294
            }
            else
            {

#line 294
                _S6 = false;

#line 294
            }

#line 294
            before_0 = _S6;

#line 293
        }

        if(before_0)
        {

#line 295
            low_0 = middle_0 + 1U;


            continue;
        }
        if(entryLayer_0 == layer_1)
        {

#line 300
            _S6 = entryZ_0 == tileZ_0;

#line 300
        }
        else
        {

#line 300
            _S6 = false;

#line 300
        }

#line 300
        bool _S7;

#line 300
        if(_S6)
        {

#line 300
            _S7 = entryX_0 == tileX_0;

#line 300
        }
        else
        {

#line 300
            _S7 = false;

#line 300
        }

#line 300
        if(_S7)
        {
            *payloadWords_0 = image_words_2[base_1 + 3U];
            return true;
        }

#line 303
        high_0 = middle_0;

#line 286
    }

#line 307
    return false;
}


#line 348
struct CyFieldLattice_0
{
    int i0_0;
    int k0_0;
    int j0_0;
    float fx_0;
    float fz_0;
    float fy_0;
    bool linear_0;
};

CyFieldLattice_0 cyFieldLattice_0(const CyFieldHeader_0 thread* header_2, float x_1, float y_0, float z_1)
{
    thread CyFieldLattice_0 lattice_0;
    (&lattice_0)->i0_0 = int(0);
    (&lattice_0)->k0_0 = int(0);
    (&lattice_0)->j0_0 = int(0);
    (&lattice_0)->fx_0 = 0.0;
    (&lattice_0)->fz_0 = 0.0;
    (&lattice_0)->fy_0 = 0.0;
    bool _S8 = (header_2->interpolation_0) == 1U;

#line 368
    (&lattice_0)->linear_0 = _S8;
    if(_S8)
    {

#line 376
        float u_0 = x_1 / header_2->cellMetres_0 - 0.5;
        float w_0 = z_1 / header_2->cellMetres_0 - 0.5;
        int _S9 = cyFieldIfloor_0(u_0);

#line 378
        (&lattice_0)->i0_0 = _S9;
        int _S10 = cyFieldIfloor_0(w_0);

#line 379
        (&lattice_0)->k0_0 = _S10;
        (&lattice_0)->fx_0 = u_0 - float(_S9);
        (&lattice_0)->fz_0 = w_0 - float(_S10);

#line 369
    }
    else
    {

#line 385
        (&lattice_0)->i0_0 = cyFieldIfloor_0(x_1 / header_2->cellMetres_0);
        (&lattice_0)->k0_0 = cyFieldIfloor_0(z_1 / header_2->cellMetres_0);

#line 369
    }

#line 389
    float vertical_0 = (y_0 - header_2->verticalOrigin_0) / header_2->verticalMetres_0;

#line 389
    bool _S11;
    if((&lattice_0)->linear_0)
    {

#line 390
        _S11 = (header_2->verticalCells_0) > 1U;

#line 390
    }
    else
    {

#line 390
        _S11 = false;

#line 390
    }

#line 390
    if(_S11)
    {
        float v_0 = vertical_0 - 0.5;
        int _S12 = cyFieldIfloor_0(v_0);

#line 393
        (&lattice_0)->j0_0 = _S12;
        (&lattice_0)->fy_0 = v_0 - float(_S12);

#line 390
    }
    else
    {

#line 398
        (&lattice_0)->j0_0 = cyFieldIfloor_0(vertical_0);

#line 390
    }

#line 400
    return lattice_0;
}


#line 323
int cyFieldClampI32_0(int value_3, int low_1, int high_1)
{
    if(value_3 < low_1)
    {
        return low_1;
    }
    if(high_1 < value_3)
    {
        return high_1;
    }
    return value_3;
}

)cy_msl",
    R"cy_msl(
#line 177
uint cyFieldEncodingStride_0(uint encoding_1)
{
    if(encoding_1 == 0U)
    {
        return 4U;
    }

#line 181
    bool _S13;

    if(encoding_1 == 2U)
    {

#line 183
        _S13 = true;

#line 183
    }
    else
    {

#line 183
        _S13 = encoding_1 == 4U;

#line 183
    }

#line 183
    if(_S13)
    {
        return 2U;
    }
    if(encoding_1 == 1U)
    {

#line 187
        _S13 = true;

#line 187
    }
    else
    {

#line 187
        _S13 = encoding_1 == 3U;

#line 187
    }

#line 187
    if(_S13)
    {
        return 1U;
    }
    return 4U;
}


#line 218
uint cyFieldLoadU32_0(uint device* image_words_3, uint byteOffset_0)
{
    uint shift_0 = (byteOffset_0 & 3U) * 8U;
    if(shift_0 == 0U)
    {
        return image_words_3[byteOffset_0 >> 2U];
    }
    uint _S14 = byteOffset_0 >> 2U;
    return (image_words_3[_S14] >> shift_0) | (image_words_3[_S14 + 1U] << (32U - shift_0));
}


#line 203
uint cyFieldLoadByte_0(uint device* image_words_4, uint byteOffset_1)
{
    return (image_words_4[byteOffset_1 >> 2U] >> ((byteOffset_1 & 3U) * 8U)) & 255U;
}

uint cyFieldLoadU16_0(uint device* image_words_5, uint byteOffset_2)
{
    uint shift_1 = (byteOffset_2 & 3U) * 8U;
    if(shift_1 <= 16U)
    {
        return (image_words_5[byteOffset_2 >> 2U] >> shift_1) & 65535U;
    }
    return (cyFieldLoadByte_0(image_words_5, byteOffset_2)) | ((cyFieldLoadByte_0(image_words_5, byteOffset_2 + 1U)) << 8U);
}


#line 231
float4 cyFieldDecodePoint_0(uint device* image_words_6, const CyFieldHeader_0 thread* header_3, uint byteOffset_3)
{
    thread float4 out_0 = float4(0.0, 0.0, 0.0, 0.0);

#line 233
    uint _S15 = header_3->encoding_0;
    uint _S16 = cyFieldEncodingStride_0(header_3->encoding_0);

#line 234
    float _S17 = header_3->rangeMin_0;
    float _S18 = header_3->rangeMax_0 - header_3->rangeMin_0;

#line 235
    uint index_1 = 0U;
    for(;;)
    {

#line 236
        if(index_1 < (header_3->components_0))
        {
        }
        else
        {

#line 236
            break;
        }
        uint offset_0 = byteOffset_3 + index_1 * _S16;

#line 238
        float value_4;

#line 249
        if(_S15 == 0U)
        {

#line 249
            value_4 = (as_type<float>((cyFieldLoadU32_0(image_words_6, offset_0))));

#line 249
        }
        else
        {

            if(_S15 == 1U)
            {

#line 253
                value_4 = _S17 + float(cyFieldLoadByte_0(image_words_6, offset_0)) / 255.0 * _S18;

#line 253
            }
            else
            {

                if(_S15 == 2U)
                {

#line 257
                    value_4 = _S17 + float(cyFieldLoadU16_0(image_words_6, offset_0)) / 65535.0 * _S18;

#line 257
                }
                else
                {

#line 265
                    if(_S15 == 3U)
                    {

#line 265
                        value_4 = float(cyFieldLoadByte_0(image_words_6, offset_0));

#line 265
                    }
                    else
                    {

#line 265
                        value_4 = float(cyFieldLoadU16_0(image_words_6, offset_0));

#line 265
                    }

#line 257
                }

#line 253
            }

#line 249
        }

#line 273
        out_0[index_1] = value_4;

#line 236
        index_1 = index_1 + 1U;

#line 236
    }

#line 275
    return out_0;
}


#line 415
float4 cyFieldReadPoint_0(uint device* image_words_7, const CyFieldHeader_0 thread* header_4, const CyFieldTile_0 thread* centre_0, int gi_0, int gk_0, int gj_0)
{


    int j_0 = cyFieldClampI32_0(gj_0, int(0), int(header_4->verticalCells_0) - int(1));
    int tileX_1 = cyFieldFloorDiv_0(gi_0, int(16));
    int tileZ_1 = cyFieldFloorDiv_0(gk_0, int(16));

#line 421
    uint _S19 = centre_0->payload_0;

#line 421
    int _S20 = centre_0->x_0;

#line 421
    bool _S21;

    if(tileX_1 != (centre_0->x_0))
    {

#line 423
        _S21 = true;

#line 423
    }
    else
    {

#line 423
        _S21 = tileZ_1 != (centre_0->z_0);

#line 423
    }

#line 423
    int tileX_2;

#line 423
    int tileZ_2;

#line 423
    uint payload_1;

#line 423
    if(_S21)
    {
        thread uint found_0 = 0U;

#line 425
        bool _S22 = cyFieldFindEntry_0(image_words_7, header_4, centre_0->layer_0, tileX_1, tileZ_1, &found_0);
        if(_S22)
        {

#line 426
            tileX_2 = tileX_1;

#line 426
            tileZ_2 = tileZ_1;

#line 426
            payload_1 = found_0;

#line 426
        }
        else
        {

#line 426
            tileX_2 = _S20;

#line 426
            tileZ_2 = centre_0->z_0;

#line 426
            payload_1 = _S19;

#line 426
        }

#line 423
    }
    else
    {

#line 423
        tileX_2 = tileX_1;

#line 423
        tileZ_2 = tileZ_1;

#line 423
        payload_1 = _S19;

#line 423
    }

#line 423
    float4 _S23 = cyFieldDecodePoint_0(image_words_7, header_4, payload_1 * 4U + (uint(j_0) * 16U * 16U + uint(cyFieldClampI32_0(gk_0 - tileZ_2 * int(16), int(0), int(15))) * 16U + uint(cyFieldClampI32_0(gi_0 - tileX_2 * int(16), int(0), int(15)))) * (cyFieldEncodingStride_0(header_4->encoding_0) * header_4->components_0));

#line 442
    return _S23;
}

)cy_msl",
    R"cy_msl(
#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S24;

    if(dy_0 == 0U)
    {

#line 344
        _S24 = 1.0 - fy_1;

#line 344
    }
    else
    {

#line 344
        _S24 = fy_1;

#line 344
    }

#line 344
    return _S24;
}


#line 446
bool cyFieldSampleLayer_0(uint device* image_words_8, const CyFieldHeader_0 thread* header_5, uint layer_2, float x_2, float y_1, float z_2, float4 thread* result_0)
{

    float4 _S25 = float4(0.0, 0.0, 0.0, 0.0);

#line 449
    *result_0 = _S25;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_0 = layer_2;
    int _S26 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_2 / header_5->cellMetres_0), int(16));

#line 453
    (&centre_1)->x_0 = _S26;
    int _S27 = cyFieldFloorDiv_0(cyFieldIfloor_0(z_2 / header_5->cellMetres_0), int(16));

#line 454
    (&centre_1)->z_0 = _S27;
    (&centre_1)->payload_0 = 0U;
    thread uint payload_2 = 0U;

#line 456
    bool _S28 = cyFieldFindEntry_0(image_words_8, header_5, layer_2, _S26, _S27, &payload_2);
    if(!_S28)
    {
        return false;
    }
    (&centre_1)->payload_0 = payload_2;

#line 461
    CyFieldLattice_0 _S29 = cyFieldLattice_0(header_5, x_2, y_1, z_2);


    if(!_S29.linear_0)
    {

#line 464
        thread CyFieldTile_0 _S30 = centre_1;

#line 464
        float4 _S31 = cyFieldReadPoint_0(image_words_8, header_5, &_S30, _S29.i0_0, _S29.k0_0, _S29.j0_0);

        *result_0 = _S31;
        return true;
    }

    thread float4 accumulated_0 = _S25;

#line 470
    uint _S32;
    if((header_5->verticalCells_0) > 1U)
    {

#line 471
        _S32 = 2U;

#line 471
    }
    else
    {

#line 471
        _S32 = 1U;

#line 471
    }

#line 471
    uint dy_1 = 0U;


    for(;;)
    {

#line 474
        if(dy_1 < _S32)
        {
        }
        else
        {

#line 474
            break;
        }
        float _S33 = cyFieldVerticalWeight_0(_S32, dy_1, _S29.fy_0);

#line 476
        uint dz_0 = 0U;
        for(;;)
        {

#line 477
            if(dz_0 < 2U)
            {
            }
            else
            {

#line 477
                break;
            }

#line 477
            float _S34;

            if(dz_0 == 0U)
            {

#line 479
                _S34 = 1.0 - _S29.fz_0;

#line 479
            }
            else
            {

#line 479
                _S34 = _S29.fz_0;

#line 479
            }

#line 479
            uint dx_0 = 0U;
            for(;;)
            {

#line 480
                if(dx_0 < 2U)
                {
                }
                else
                {

#line 480
                    break;
                }

#line 480
                float wx_0;

                if(dx_0 == 0U)
                {

#line 482
                    wx_0 = 1.0 - _S29.fx_0;

#line 482
                }
                else
                {

#line 482
                    wx_0 = _S29.fx_0;

#line 482
                }

                int _S35 = _S29.i0_0 + int(dx_0);

#line 484
                int _S36 = _S29.k0_0 + int(dz_0);
                int _S37 = _S29.j0_0 + int(dy_1);

#line 485
                thread CyFieldTile_0 _S38 = centre_1;

#line 485
                float4 _S39 = cyFieldReadPoint_0(image_words_8, header_5, &_S38, _S35, _S36, _S37);
                float _S40 = wx_0 * _S34 * _S33;

#line 486
                uint index_2 = 0U;
                for(;;)
                {

#line 487
                    if(index_2 < (header_5->components_0))
                    {
                    }
                    else
                    {

#line 487
                        break;
                    }
                    accumulated_0[index_2] = accumulated_0[index_2] + _S39[index_2] * _S40;

#line 487
                    index_2 = index_2 + 1U;

#line 487
                }

#line 480
                dx_0 = dx_0 + 1U;

#line 480
            }

#line 477
            dz_0 = dz_0 + 1U;

#line 477
        }

#line 474
        dy_1 = dy_1 + 1U;

#line 474
    }

#line 494
    *result_0 = accumulated_0;
    return true;
}


float4 cyFieldCombine_0(uint rule_1, float4 base_2, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_2;

#line 501
    uint index_3 = 0U;
    for(;;)
    {

#line 502
        if(index_3 < components_1)
        {
        }
        else
        {

#line 502
            break;
        }

#line 502
        uint _S41 = index_3;

#line 502
        uint _S42 = index_3;



        if(rule_1 == 0U)
        {
            out_1[index_3] = delta_0[_S42];

#line 506
        }
        else
        {

            if(rule_1 == 1U)
            {
                out_1[index_3] = base_2[_S41] + delta_0[_S42];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_3] = base_2[_S41] * delta_0[_S42];

)cy_msl",
    R"cy_msl(#line 514
                }
                else
                {

#line 514
                    float _S43;



                    if(rule_1 == 3U)
                    {
                        if((base_2[_S41]) > (delta_0[_S42]))
                        {

#line 520
                            _S43 = base_2[_S41];

#line 520
                        }
                        else
                        {

#line 520
                            _S43 = delta_0[_S42];

#line 520
                        }

#line 520
                        out_1[index_3] = _S43;

#line 518
                    }
                    else
                    {

                        if(rule_1 == 4U)
                        {
                            if((base_2[_S41]) < (delta_0[_S42]))
                            {

#line 524
                                _S43 = base_2[_S41];

#line 524
                            }
                            else
                            {

#line 524
                                _S43 = delta_0[_S42];

#line 524
                            }

#line 524
                            out_1[index_3] = _S43;

#line 522
                        }

#line 518
                    }

#line 514
                }

#line 510
            }

#line 506
        }

#line 502
        index_3 = index_3 + 1U;

#line 502
    }

#line 527
    return out_1;
}


#line 534
CyFieldSample_0 cyFieldSample_0(uint device* image_words_9, float x_3, float y_2, float z_3)
{
    thread CyFieldSample_0 answer_0;
    float4 _S44 = float4(0.0, 0.0, 0.0, 0.0);

#line 537
    (&answer_0)->value_0 = _S44;
    (&answer_0)->resolved_0 = false;
    if(!cyFieldIsImage_0(image_words_9))
    {
        return answer_0;
    }

#line 541
    CyFieldHeader_0 _S45 = cyFieldReadHeader_0(image_words_9);

#line 541
    uint index_4 = 0U;


    for(;;)
    {

#line 544
        if(index_4 < 4U)
        {
        }
        else
        {

#line 544
            break;
        }
        (&answer_0)->value_0[index_4] = _S45.defaults_0[index_4];

#line 544
        index_4 = index_4 + 1U;

#line 544
    }

#line 549
    thread float4 base_3 = _S44;
    thread float4 delta_1 = _S44;

#line 550
    thread CyFieldHeader_0 _S46 = _S45;

#line 550
    bool _S47 = cyFieldSampleLayer_0(image_words_9, &_S46, 0U, x_3, y_2, z_3, &base_3);

#line 550
    thread CyFieldHeader_0 _S48 = _S45;

#line 550
    bool _S49 = cyFieldSampleLayer_0(image_words_9, &_S48, 1U, x_3, y_2, z_3, &delta_1);


    bool _S50 = !_S47;

#line 553
    bool _S51;

#line 553
    if(_S50)
    {

#line 553
        _S51 = !_S49;

#line 553
    }
    else
    {

#line 553
        _S51 = false;

#line 553
    }

#line 553
    if(_S51)
    {
        return answer_0;
    }
    (&answer_0)->resolved_0 = true;
    if(_S50)
    {

#line 558
        index_4 = 0U;

        for(;;)
        {

#line 560
            if(index_4 < 4U)
            {
            }
            else
            {

#line 560
                break;
            }
            base_3[index_4] = _S45.defaults_0[index_4];

#line 560
            index_4 = index_4 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S49)
    {
        (&answer_0)->value_0 = base_3;
        return answer_0;
    }
    (&answer_0)->value_0 = cyFieldCombine_0(_S45.rule_0, base_3, delta_1, _S45.components_0);
    return answer_0;
}


#line 35 "../../../src/rendering/shaders/cy/cloud_shadow.slang"
float cyCloudShadowAtImage_0(uint device* image_words_10, float x_4, float y_3, float z_4)
{

#line 35
    CyFieldSample_0 _S52 = cyFieldSample_0(image_words_10, x_4, y_3, z_4);

#line 41
    return saturate(_S52.value_0.x);
}


#line 38 "water_shading.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_2)
{
    float4 placement_1 = kernelContext_2->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 43
    float _S53 = cyCloudShadowAtImage_0(kernelContext_2->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S53;
}


#line 325
struct WaterBed_0
{
    int2 pixel_0;
    bool hasBed_0;
    float3 straightBed_0;
    float column_0;
    float footprint_0;
    float wall_0;
    float shallow_0;
    float2 bend_0;
    int2 bentPixel_0;
    float bentDepth_0;
    float3 bed_0;
    float path_0;
};


#line 10027 "hlsl.meta.slang"
float3 worldAt_0(WaterParams_0 device* _S54, int _S55, float2 _S56, float _S57)
{

#line 10027
    WaterParams_0 device* _S58 = _S54+_S55;

#line 75 "water_shading.slang"
    float4 _S59 = float4(_S56.x * 2.0 / _S58->viewport_0.x - 1.0, 1.0 - _S56.y * 2.0 / _S58->viewport_0.y, _S57, 1.0);



    return float3(dot(_S58->inverse0_0, _S59), dot(_S58->inverse1_0, _S59), dot(_S58->inverse2_0, _S59)) / float3(dot(_S58->inverse3_0, _S59)) ;
}


#line 9043 "hlsl.meta.slang"
int2 clampPixel_0(WaterParams_0 device* _S60, int _S61, int2 _S62)
{

#line 84 "water_shading.slang"
    return clamp(_S62, int2(int(0), int(0)), int2((_S60+_S61)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 84
WaterBed_0 findWaterBed_0(const VertexOutput_0 thread* _S63, WaterParams_0 device* _S64, int _S65, float3 _S66, float3 _S67, KernelContext_0 thread* kernelContext_3)
{

#line 84
    WaterParams_0 device* _S68 = _S64+_S65;

#line 350
    thread WaterBed_0 result_1;

#line 350
    float4 _S69 = _S63->clip_0;
    int2 _S70 = int2(_S63->clip_0.xy);

)cy_msl",
    R"cy_msl(#line 351
    (&result_1)->pixel_0 = _S70;
    int3 _S71 = int3(_S70, int(0));

#line 352
    float _S72 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S71)).xy), uint(((_S71)).z)).x);
    bool _S73 = _S72 > 0.0;

#line 353
    (&result_1)->hasBed_0 = _S73;

#line 353
    float2 _S74 = float2(0.5) ;

#line 353
    float3 _S75 = worldAt_0(_S64, _S65, float2(_S70) + _S74, _S72);

    (&result_1)->straightBed_0 = _S75;

#line 355
    float _S76;
    if(_S73)
    {

#line 356
        _S76 = max(_S63->world_0.y - _S75.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S76 = 10000.0;

#line 356
    }

#line 356
    (&result_1)->column_0 = _S76;

    float3 _S77 = dfdx(_S75);
    float3 _S78 = dfdy(_S75);
    (&result_1)->footprint_0 = max(length(_S77.xz), length(_S78.xz));
    float3 _S79 = cross(_S77, _S78);
    float _S80 = abs(_S79.y) / max(length(_S79), 9.99999997475242708e-07);
    if((&result_1)->hasBed_0)
    {

#line 363
        _S76 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S80);

#line 363
    }
    else
    {

#line 363
        _S76 = 0.0;

#line 363
    }

#line 363
    (&result_1)->wall_0 = _S76;
    (&result_1)->shallow_0 = 0.0;



    float2 _S81 = _S66.xz * float2(_S68->viewport_0.z)  * float2(saturate((&result_1)->column_0 * 0.5)) ;

    (&result_1)->bend_0 = _S81;

#line 370
    int2 _S82 = clampPixel_0(_S64, _S65, (&result_1)->pixel_0 + int2(round(_S81)));
    (&result_1)->bentPixel_0 = _S82;
    int3 _S83 = int3(_S82, int(0));

#line 372
    float _S84 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S83)).xy), uint(((_S83)).z)).x);

#line 372
    (&result_1)->bentDepth_0 = _S84;

#line 372
    bool _S85;

    if(_S84 > (_S69.z))
    {

#line 374
        _S85 = true;

#line 374
    }
    else
    {

#line 374
        if((&result_1)->hasBed_0)
        {

#line 374
            _S85 = ((&result_1)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S85 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S85)
    {
        (&result_1)->bentPixel_0 = (&result_1)->pixel_0;
        (&result_1)->bentDepth_0 = _S72;

#line 374
    }

#line 374
    float3 _S86 = worldAt_0(_S64, _S65, float2((&result_1)->bentPixel_0) + _S74, (&result_1)->bentDepth_0);

#line 379
    (&result_1)->bed_0 = _S86;
    if(((&result_1)->bentDepth_0) > 0.0)
    {

#line 380
        _S76 = length((&result_1)->bed_0 - _S63->world_0);

#line 380
    }
    else
    {

#line 380
        _S76 = 10000.0;

#line 380
    }

#line 380
    (&result_1)->path_0 = _S76;
    return result_1;
}


#line 28
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_4)
{
    if((kernelContext_4->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_4->push_0->ambient_0.w) ;
    }
    float3 _S87 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S87 / (float3(1.0)  - _S87);
}


#line 9173 "hlsl.meta.slang"
float causticFocus_0(WaterParams_0 device* _S88, int _S89, float2 _S90, float _S91, float _S92)
{

#line 9173
    WaterParams_0 device* _S93 = _S88+_S89;

#line 9173
    float4 _S94 = _S93->caustic_0;

#line 134 "water_shading.slang"
    uint _S95 = min(uint(_S93->caustic_0.x), 16U);

#line 134
    uint index_5 = 0U;

#line 134
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 135
        if(index_5 < _S95)
        {
        }
        else
        {

#line 135
            break;
        }


        float _S96 = _S93->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S96 * _S92 * 0.63661974668502808) * _S93->trains_0[index_5].w * _S96 * _S96 * cos(dot(_S93->trains_0[index_5].xy, _S90) * _S96 + _S93->phases_0[index_5 / 4U][index_5 % 4U]);

#line 135
        index_5 = index_5 + 1U;

#line 135
        laplacian_0 = laplacian_1;

#line 135
    }

#line 144
    return min(1.0 / max(abs(1.0 + _S91 * _S93->surface_0.w * laplacian_0), 0.00009999999747379), _S94.y);
}


#line 144
float causticGain_0(WaterParams_0 device* _S97, int _S98, const WaterBed_0 thread* _S99, float3 _S100, KernelContext_0 thread* kernelContext_5)
{

#line 144
    WaterParams_0 device* _S101 = _S97+_S98;

#line 144
    float4 _S102 = _S101->surface_0;

#line 388
    float _S103 = max(_S101->surface_0.x - _S99->bed_0.y, 0.0);
    float3 _S104 = _S100 * float3(saturate(- kernelContext_5->push_0->light_0.y)) ;
    float3 _S105 = float3(1.0) ;

#line 390
    float _S106 = dot(_S104, _S105) / max(dot(_S104 + kernelContext_5->push_0->ambient_0.xyz, _S105), 9.99999997475242708e-07);
    float _S107 = exp(- _S101->extinction_0.y * _S103);

#line 391
    float _S108 = causticFocus_0(_S97, _S98, _S99->bed_0.xz, _S103, _S99->footprint_0);

#line 403
    return 1.0 + _S102.z * _S106 * _S107 * (_S108 - 1.0);
}


#line 403
float3 refractedRadiance_0(const VertexOutput_0 thread* _S109, WaterParams_0 device* _S110, int _S111, float4 device* _S112, const WaterBed_0 thread* _S113, float3 _S114, float3 _S115, KernelContext_0 thread* kernelContext_6)
{

#line 403
    WaterParams_0 device* _S116 = _S110+_S111;

#line 443
    float3 _S117 = exp(- _S116->extinction_0.xyz * float3(_S113->path_0) );
    int3 _S118 = int3(_S113->bentPixel_0, int(0));

#line 444
    float3 _S119 = untonemap_0(((kernelContext_6->water_0->refraction_0).read(vec<uint,2>(((_S118)).xy), uint(((_S118)).z))).xyz, kernelContext_6);

#line 444
    float3 bedRadiance_0;
    if((_S113->bentDepth_0) > 0.0)
    {

#line 457
        if((_S116->surface_0.z) > 0.0)
        {

#line 457
            float _S120 = causticGain_0(_S110, _S111, _S113, _S114, kernelContext_6);

#line 457
            bedRadiance_0 = _S119 * float3(_S120) ;

#line 457
        }
        else
        {

#line 457
            bedRadiance_0 = _S119;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_0 = _S119;

#line 445
    }

#line 462
    return bedRadiance_0 * _S117 + (float3(1.0)  - _S117) * _S116->inScatter_0.xyz * _S115;
}

)cy_msl",
    R"cy_msl(
#line 13928 "hlsl.meta.slang"
float waterFresnel_0(WaterParams_0 device* _S121, int _S122, float3 _S123, float3 _S124)
{

#line 512 "water_shading.slang"
    float _S125 = (_S121+_S122)->inScatter_0.w;

#line 519
    return _S125 + (1.0 - _S125) * pow(1.0 - saturate(dot(_S123, _S124)), 5.0);
}


#line 519
float sunHighlight_0(WaterParams_0 device* _S126, int _S127, float3 _S128, float3 _S129, float3 _S130, float _S131, KernelContext_0 thread* kernelContext_7)
{

#line 531
    return pow(saturate(dot(_S128, normalize(- kernelContext_7->push_0->light_0.xyz + _S130))), 120.0);
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_5)
{
    uint3 _S132 = value_5 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S132;
    v_1.x = v_1.x + _S132.y * _S132.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S133 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S133;
    v_1.x = v_1.x + _S133.y * _S133.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S134 = floor(position_0);
    float3 _S135 = position_0 - _S134;
    float3 _S136 = _S135 * _S135 * (float3(3.0)  - float3(2.0)  * _S135);
    uint3 _S137 = uint3(int3(_S134) + int3(int(1024)) );

#line 41
    uint corner_0 = 0U;

#line 41
    float result_2 = 0.0;


    for(;;)
    {

#line 44
        if(corner_0 < 8U)
        {
        }
        else
        {

#line 44
            break;
        }
        uint3 _S138 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S139 = mix(float3(1.0)  - _S136, _S136, float3(_S138));
        float result_3 = result_2 + float((hashPcg3d_0(_S137 + _S138).x) >> 8U) * 5.9604644775390625e-08 * _S139.x * _S139.y * _S139.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 149 "water_shading.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 153
WaterFoam_0 waterFoam_0(const VertexOutput_0 thread* _S140, WaterParams_0 device* _S141, int _S142, const WaterBed_0 thread* _S143, float _S144)
{

#line 153
    WaterParams_0 device* _S145 = _S141+_S142;

#line 652
    thread WaterFoam_0 result_4;

#line 652
    float _S146 = _S143->column_0;
    (&result_4)->filmColumn_0 = _S143->column_0;
    float open_0 = saturate((_S140->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 659
    float _S147 = _S145->extinction_0.w;

#line 659
    bool _S148;

#line 659
    if(_S147 > 0.0)
    {

#line 659
        _S148 = _S143->hasBed_0;

#line 659
    }
    else
    {

#line 659
        _S148 = false;

#line 659
    }

#line 659
    float shore_0;

#line 659
    if(_S148)
    {

#line 659
        shore_0 = saturate(1.0 - _S146 / _S147) * foamBreakup_0(_S140->world_0.xz, _S145->surface_0.y);

#line 659
    }
    else
    {

#line 659
        shore_0 = 0.0;

#line 659
    }

#line 664
    float _S149 = max(shore_0, open_0);

#line 664
    (&result_4)->base_0 = _S149;
    (&result_4)->total_0 = _S149;
    return result_4;
}


#line 16
float3 tonemap_0(float3 radiance_1, KernelContext_0 thread* kernelContext_8)
{
    if((kernelContext_8->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_1 * float3(kernelContext_8->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_1 / (float3(1.0)  + radiance_1)), float3(0.45454543828964233) );
}


#line 169 "water.slang"
float4 shadeWater_0(const VertexOutput_0 thread* input_0, float4 device* table_words_0, KernelContext_0 thread* kernelContext_9)
{

#line 169
    WaterParams_0 device* _S150 = kernelContext_9->water_0->params_0;

#line 169
    WaterParams_0 device* _S151 = kernelContext_9->water_0->params_0+int(0);

#line 174
    float3 normal_2 = normalize(input_0->normal_0);

#line 174
    float3 _S152 = input_0->world_0;
    float3 _S153 = normalize(kernelContext_9->push_0->eye_0.xyz - input_0->world_0);
    float _S154 = dot(normal_2, _S153);

#line 176
    float3 normal_3;
    if(_S154 < 0.0)
    {



        if((kernelContext_9->push_0->eye_0.y) < (_S152.y))
        {

#line 182
            normal_3 = - normal_2;

#line 182
        }
        else
        {

#line 182
            normal_3 = normalize(normal_2 - float3((_S154 - 0.00100000004749745))  * _S153);

#line 182
        }

#line 177
    }
    else
    {

#line 177
        normal_3 = normal_2;

#line 177
    }

#line 186
    thread SurfaceDetail_0 detail_0;
    (&detail_0)->normal_1 = normal_3;
    (&detail_0)->folding_0 = 0.0;
    (&detail_0)->unresolvedSlope_0 = 0.0;

#line 194
    float3 _S155 = (&detail_0)->normal_1;
    float3 _S156 = kernelContext_9->push_0->sun_0.xyz;

#line 195
    float _S157 = sunThroughClouds_0(_S152, kernelContext_9);

#line 195
    float3 _S158 = _S156 * float3(_S157) ;
    float _S159 = saturate(dot(normal_3, - kernelContext_9->push_0->light_0.xyz));


    float3 _S160 = kernelContext_9->push_0->ambient_0.xyz + _S158 * float3(saturate(- kernelContext_9->push_0->light_0.y)) ;

#line 199
    WaterBed_0 _S161 = findWaterBed_0(input_0, _S150, int(0), normal_3, (&detail_0)->normal_1, kernelContext_9);

#line 199
    thread WaterBed_0 _S162 = _S161;

#line 199
    float3 _S163 = refractedRadiance_0(input_0, _S150, int(0), table_words_0, &_S162, _S158, _S160, kernelContext_9);

#line 199
    int2 _S164 = clampPixel_0(_S150, int(0), _S161.pixel_0 + int2(round(normal_3.xz * float2(_S151->viewport_0.w) )));

#line 220
    int3 _S165 = int3(_S164, int(0));

#line 220
    float3 _S166 = untonemap_0(((kernelContext_9->water_0->reflection_0).read(vec<uint,2>(((_S165)).xy), uint(((_S165)).z))).xyz, kernelContext_9);

#line 220
    float _S167 = waterFresnel_0(_S150, int(0), _S155, _S153);

#line 220
    float _S168 = sunHighlight_0(_S150, int(0), normal_3, _S155, _S153, (&detail_0)->unresolvedSlope_0, kernelContext_9);



    float3 _S169 = _S158 * float3(_S168)  * float3(kernelContext_9->push_0->sun_0.w) ;

#line 224
    thread WaterBed_0 _S170 = _S161;

#line 224
    WaterFoam_0 _S171 = waterFoam_0(input_0, _S150, int(0), &_S170, (&detail_0)->folding_0);

#line 224
    thread WaterFoam_0 _S172 = _S171;

#line 224
    float3 _S173 = foamRadiance_0(&_S172, _S158, _S159, kernelContext_9);

#line 224
    float3 _S174 = tonemap_0(mix(mix(_S163, _S166, float3(_S167) ) + _S169, _S173, float3(_S171.total_0) ), kernelContext_9);

#line 243
    return float4(_S174, 1.0);
}

)cy_msl",
    R"cy_msl(
#line 14729 "hlsl.meta.slang"
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S175, int _S176, float3 _S177, float2 _S178, KernelContext_0 thread* kernelContext_10)
{

#line 14729
    WaterParams_0 device* _S179 = _S175+_S176;

#line 183 "water_shading.slang"
    float2 _S180 = dfdx(_S178);
    float2 _S181 = dfdy(_S178);
    float _S182 = length(_S178 - kernelContext_10->push_0->eye_0.xz);

#line 185
    float4 _S183 = _S179->mesh_0;
    float _S184 = max(_S179->mesh_0.x, _S179->mesh_0.y * _S182);
    float _S185 = _S179->mesh_0.z;

#line 187
    float _S186;

#line 187
    if(_S185 > 0.0)
    {

#line 187
        _S186 = 1.0 - smoothstep(0.5 * _S185, _S185, _S182);

#line 187
    }
    else
    {

#line 187
        _S186 = 1.0;

#line 187
    }

    float2 _S187 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_5;
    (&result_5)->folding_0 = 0.0;
    (&result_5)->unresolvedSlope_0 = 0.0;

#line 196
    float4 _S188 = _S179->sea_0;


    uint _S189 = max(uint(_S179->sea_0.z), 1U);
    float _S190 = sqrt(float(_S189));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S178;

#line 200
    float2 slope_0 = _S187;
    for(;;)
    {

#line 201
        if(n_0 < 48U)
        {
        }
        else
        {

#line 201
            break;
        }

        thread float4 train_0 = _S179->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S190;
        float _S191 = length(train_0.xy);
        float _S192 = max(_S191, 0.00009999999747379);

#line 207
        float _S193 = 6.28318548202514648 / _S192;
        float _S194 = _S186 * smoothstep(3.0, 5.0, _S193 / _S184);

        float _S195 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S180)), abs(dot(train_0.xy, _S181))));



        float _S196 = _S183.w;

#line 214
        float _S197 = train_0.w * mix(_S196, 1.0, _S194);
        (&result_5)->unresolvedSlope_0 = (&result_5)->unresolvedSlope_0 + (1.0 - _S195) * 0.5 * _S197 * _S197 * _S191 * _S191;

#line 215
        bool _S198;


        if(_S194 >= 1.0)
        {

#line 218
            _S198 = true;

#line 218
        }
        else
        {

#line 218
            _S198 = _S195 <= 0.0;

#line 218
        }

#line 218
        if(_S198)
        {

#line 219
            n_0 = n_0 + _S189;

#line 201
            continue;
        }

#line 220
        float _S199 = train_0.w * (1.0 - _S194) * _S196;
        float _S200 = dot(train_0.xy, carried_0) + train_0.z;
        float _S201 = _S199 * _S195;
        float _S202 = sin(_S200);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S201 * _S202)) ;
        float _S203 = _S188.y;

#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S203 * _S199 * _S202 / _S192)) ;

        if(_S193 > 0.30000001192092896)
        {
            (&result_5)->folding_0 = (&result_5)->folding_0 + _S203 * _S201 * _S191 * cos(_S200) * smoothstep(0.30000001192092896, 1.0, _S193);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S189;

#line 201
    }

#line 234
    if((_S177.y) < 0.0)
    {

#line 234
        _S186 = -1.0;

#line 234
    }
    else
    {

#line 234
        _S186 = 1.0;

#line 234
    }
    float3 _S204 = _S177 * float3(_S186) ;

    float2 _S205 = - _S204.xz / float2(max(_S204.y, 0.05000000074505806))  + slope_0;
    (&result_5)->normal_1 = normalize(float3(- _S205.x, 1.0, - _S205.y)) * float3(_S186) ;
    return result_5;
}


#line 239
WaterBed_0 findWaterBed_1(const VertexOutput_0 thread* _S206, WaterParams_0 device* _S207, int _S208, float3 _S209, float3 _S210, KernelContext_0 thread* kernelContext_11)
{

#line 239
    WaterParams_0 device* _S211 = _S207+_S208;

#line 350
    thread WaterBed_0 result_6;

#line 350
    float4 _S212 = _S206->clip_0;
    int2 _S213 = int2(_S206->clip_0.xy);

#line 351
    (&result_6)->pixel_0 = _S213;
    int3 _S214 = int3(_S213, int(0));

#line 352
    float _S215 = ((kernelContext_11->water_0->refractionDepth_0).read(vec<uint,2>(((_S214)).xy), uint(((_S214)).z)).x);
    bool _S216 = _S215 > 0.0;

#line 353
    (&result_6)->hasBed_0 = _S216;

#line 353
    float2 _S217 = float2(0.5) ;

#line 353
    float3 _S218 = worldAt_0(_S207, _S208, float2(_S213) + _S217, _S215);

    (&result_6)->straightBed_0 = _S218;

#line 355
    float _S219;
    if(_S216)
    {

#line 356
        _S219 = max(_S206->world_0.y - _S218.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S219 = 10000.0;

#line 356
    }

#line 356
    (&result_6)->column_0 = _S219;

    float3 _S220 = dfdx(_S218);
    float3 _S221 = dfdy(_S218);
    (&result_6)->footprint_0 = max(length(_S220.xz), length(_S221.xz));
    float3 _S222 = cross(_S220, _S221);
    float _S223 = abs(_S222.y) / max(length(_S222), 9.99999997475242708e-07);
    if((&result_6)->hasBed_0)
    {

#line 363
        _S219 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S223);

#line 363
    }
    else
    {

#line 363
        _S219 = 0.0;

#line 363
    }

#line 363
    (&result_6)->wall_0 = _S219;

    if((&result_6)->hasBed_0)
    {

#line 365
        _S219 = _S211->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_6)->column_0));

#line 365
    }
    else
    {

#line 365
        _S219 = 0.0;

#line 365
    }

#line 364
    (&result_6)->shallow_0 = _S219;



    float2 _S224 = _S209.xz;

#line 368
    float _S225 = _S211->viewport_0.z;

#line 368
    float2 _S226 = _S224 * float2(_S225)  * float2(saturate((&result_6)->column_0 * 0.5)) ;
    float2 _S227 = (_S210.xz - _S224) * float2((_S219 * 0.25999999046325684 * _S225)) ;
    float2 _S228 = _S226 + _S227;

#line 370
    (&result_6)->bend_0 = _S228;

#line 370
    int2 _S229 = clampPixel_0(_S207, _S208, (&result_6)->pixel_0 + int2(round(_S228)));
    (&result_6)->bentPixel_0 = _S229;
    int3 _S230 = int3(_S229, int(0));

)cy_msl",
    R"cy_msl(#line 372
    float _S231 = ((kernelContext_11->water_0->refractionDepth_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z)).x);

#line 372
    (&result_6)->bentDepth_0 = _S231;

#line 372
    bool _S232;

    if(_S231 > (_S212.z))
    {

#line 374
        _S232 = true;

#line 374
    }
    else
    {

#line 374
        if((&result_6)->hasBed_0)
        {

#line 374
            _S232 = ((&result_6)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S232 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S232)
    {
        (&result_6)->bentPixel_0 = (&result_6)->pixel_0;
        (&result_6)->bentDepth_0 = _S215;

#line 374
    }

#line 374
    float3 _S233 = worldAt_0(_S207, _S208, float2((&result_6)->bentPixel_0) + _S217, (&result_6)->bentDepth_0);

#line 379
    (&result_6)->bed_0 = _S233;
    if(((&result_6)->bentDepth_0) > 0.0)
    {

#line 380
        _S219 = length((&result_6)->bed_0 - _S206->world_0);

#line 380
    }
    else
    {

#line 380
        _S219 = 10000.0;

#line 380
    }

#line 380
    (&result_6)->path_0 = _S219;
    return result_6;
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S234, int _S235, float2 _S236, float _S237, float _S238, float _S239, float3 _S240, KernelContext_0 thread* kernelContext_12)
{

#line 9081
    WaterParams_0 device* _S241 = _S234+_S235;

#line 93 "water_shading.slang"
    float2 _S242 = clamp(_S236, float2(0.0) , _S241->viewport_0.xy - float2(1.0) );
    int2 _S243 = int2(floor(_S242));
    float2 _S244 = fract(_S242);
    float _S245 = clamp(0.34999999403953552 + _S239, 0.34999999403953552, 1.29999995231628418);
    float3 _S246 = float3(0.0) ;

#line 97
    int y_4 = int(0);

#line 97
    float3 sum_0 = _S246;

#line 97
    float total_1 = 0.0;

    for(;;)
    {

#line 99
        if(y_4 < int(2))
        {
        }
        else
        {

#line 99
            break;
        }

#line 99
        int x_5 = int(0);

#line 99
        float3 sum_1 = sum_0;

#line 99
        float total_2 = total_1;

        for(;;)
        {

#line 101
            if(x_5 < int(2))
            {
            }
            else
            {

#line 101
                break;
            }

#line 101
            int2 _S247 = clampPixel_0(_S234, _S235, _S243 + int2(x_5, y_4));


            int3 _S248 = int3(_S247, int(0));

#line 104
            float _S249 = ((kernelContext_12->water_0->refractionDepth_0).read(vec<uint,2>(((_S248)).xy), uint(((_S248)).z)).x);

#line 104
            bool _S250;
            if(_S249 <= 0.0)
            {

#line 105
                _S250 = true;

#line 105
            }
            else
            {

#line 105
                _S250 = _S249 > _S237;

#line 105
            }

#line 105
            if(_S250)
            {

#line 106
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 101
            float3 _S251 = worldAt_0(_S234, _S235, float2(_S247) + float2(0.5) , _S249);

#line 107
            float _S252 = _S251.y;
            if(_S252 > (_S241->surface_0.x + 0.05999999865889549))
            {

#line 109
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 110
            float _S253 = 1.0 - smoothstep(0.10000000149011612, _S245, abs(_S252 - _S238));

#line 110
            float _S254;
            if(x_5 == int(0))
            {

#line 111
                _S254 = 1.0 - _S244.x;

#line 111
            }
            else
            {

#line 111
                _S254 = _S244.x;

#line 111
            }

#line 111
            float _S255;

#line 111
            if(y_4 == int(0))
            {

#line 111
                _S255 = 1.0 - _S244.y;

#line 111
            }
            else
            {

#line 111
                _S255 = _S244.y;

#line 111
            }

#line 111
            float _S256 = _S254 * _S255 * _S253;

#line 111
            float3 _S257 = untonemap_0(((kernelContext_12->water_0->refraction_0).read(vec<uint,2>(((_S248)).xy), uint(((_S248)).z))).xyz, kernelContext_12);

            float total_3 = total_2 + _S256;

#line 113
            sum_1 = sum_1 + float3(_S256)  * _S257;

#line 113
            total_2 = total_3;

#line 101
            x_5 = x_5 + int(1);

#line 101
        }

#line 99
        y_4 = y_4 + int(1);

#line 99
        sum_0 = sum_1;

#line 99
        total_1 = total_2;

#line 99
    }

#line 116
    if(total_1 > 0.00999999977648258)
    {

#line 116
        sum_0 = sum_0 / float3(total_1) ;

#line 116
    }
    else
    {

#line 116
        sum_0 = _S240;

#line 116
    }

#line 116
    return sum_0;
}


#line 116
float causticGain_1(WaterParams_0 device* _S258, int _S259, const WaterBed_0 thread* _S260, float3 _S261, KernelContext_0 thread* kernelContext_13)
{

#line 116
    WaterParams_0 device* _S262 = _S258+_S259;

#line 116
    float4 _S263 = _S262->surface_0;

#line 116
    float3 _S264 = _S260->bed_0;

)cy_msl",
    R"cy_msl(#line 388
    float _S265 = max(_S262->surface_0.x - _S260->bed_0.y, 0.0);
    float3 _S266 = _S261 * float3(saturate(- kernelContext_13->push_0->light_0.y)) ;
    float3 _S267 = float3(1.0) ;

#line 390
    float _S268 = dot(_S266, _S267) / max(dot(_S266 + kernelContext_13->push_0->ambient_0.xyz, _S267), 9.99999997475242708e-07);
    float _S269 = exp(- _S262->extinction_0.y * _S265);

#line 391
    float _S270 = _S260->shallow_0;


    bool _S271 = (_S260->shallow_0) > 0.0;

#line 394
    float focus_0;

    if(_S271)
    {

#line 396
        focus_0 = mix(_S260->footprint_0, max(_S260->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S265), _S270);

#line 396
    }
    else
    {

#line 396
        focus_0 = _S260->footprint_0;

#line 396
    }

#line 396
    float _S272 = causticFocus_0(_S258, _S259, _S264.xz, _S265, focus_0);


    if(_S271)
    {

#line 399
        focus_0 = 1.0 + (_S272 - 1.0) * (1.0 - 0.46000000834465027 * _S270);

#line 399
    }
    else
    {

#line 399
        focus_0 = _S272;

#line 399
    }



    return 1.0 + _S263.z * _S268 * _S269 * (focus_0 - 1.0);
}


#line 403
float3 refractedRadiance_1(const VertexOutput_0 thread* _S273, WaterParams_0 device* _S274, int _S275, float4 device* _S276, const WaterBed_0 thread* _S277, float3 _S278, float3 _S279, KernelContext_0 thread* kernelContext_14)
{

#line 403
    WaterParams_0 device* _S280 = _S274+_S275;

#line 403
    float _S281 = _S277->shallow_0;

#line 437
    bool _S282 = (_S277->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_1;



    if(_S282)
    {

#line 441
        bedRadiance_1 = _S280->extinction_0.xyz * (float3(1.0)  - float3(_S281)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_1 = _S280->extinction_0.xyz;

#line 441
    }

    float3 _S283 = exp(- bedRadiance_1 * float3(_S277->path_0) );
    int3 _S284 = int3(_S277->bentPixel_0, int(0));

#line 444
    float3 _S285 = untonemap_0(((kernelContext_14->water_0->refraction_0).read(vec<uint,2>(((_S284)).xy), uint(((_S284)).z))).xyz, kernelContext_14);
    if((_S277->bentDepth_0) > 0.0)
    {
        if(_S282)
        {

#line 447
            float3 _S286 = shallowBedFilter_0(_S274, _S275, float2(_S277->pixel_0) + _S277->bend_0, _S273->clip_0.z, _S277->bed_0.y, _S277->footprint_0, _S285, kernelContext_14);

#line 447
            bedRadiance_1 = mix(_S285, _S286, float3(_S281) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_1 = _S285;

#line 447
        }

#line 457
        if((_S280->surface_0.z) > 0.0)
        {

#line 457
            float _S287 = causticGain_1(_S274, _S275, _S277, _S278, kernelContext_14);

#line 457
            bedRadiance_1 = bedRadiance_1 * float3(_S287) ;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_1 = _S285;

#line 445
    }

#line 462
    return bedRadiance_1 * _S283 + (float3(1.0)  - _S283) * _S280->inScatter_0.xyz * _S279;
}


#line 462
float3 crestTransmission_0(const VertexOutput_0 thread* _S288, WaterParams_0 device* _S289, int _S290, float3 _S291, float3 _S292, float3 _S293, KernelContext_0 thread* kernelContext_15)
{

#line 462
    WaterParams_0 device* _S294 = _S289+_S290;

#line 416
    float3 _S295 = - kernelContext_15->push_0->light_0.xyz;

#line 428
    return mix(float3(0.05000000074505806, 0.62000000476837158, 0.46000000834465027), _S294->inScatter_0.xyz / float3(max(max(_S294->inScatter_0.x, _S294->inScatter_0.y), max(_S294->inScatter_0.z, 0.00009999999747379))) , float3(0.34999999403953552) ) * _S293 * float3(((2.40000009536743164 * pow(saturate(dot(_S292, kernelContext_15->push_0->light_0.xyz)), 4.0) * pow(saturate(0.5 - 0.5 * dot(_S295, _S291)), 3.0) + 0.05999999865889549 * pow(saturate(dot(_S292, _S291)), 2.0)) * saturate((_S288->world_0.y - _S294->surface_0.x) / max(0.5 * _S294->sea_0.x, 0.20000000298023224)) * (1.0 + 0.60000002384185791 * _S294->opticalDetail_0.x) * smoothstep(0.0, 0.11999999731779099, _S295.y) * _S294->caustic_0.z)) ;
}


#line 246
float2 boundedReflectionOffset_0(float2 pixel_1, float2 extent_0, float2 offset_1)
{

    float2 _S296 = min(float2(1.0) , float2(0.5)  * select(extent_0 - float2(1.0)  - pixel_1, pixel_1, offset_1 < (float2(0.0) )) / max(abs(offset_1), float2(0.00000999999974738) ));
    return offset_1 * (_S296 * (float2(2.0)  - _S296));
}


#line 285
float3 filteredWaterReflection_0(WaterParams_0 device* _S297, int _S298, float2 _S299, float _S300, float _S301, KernelContext_0 thread* kernelContext_16)
{

#line 285
    WaterParams_0 device* _S302 = _S297+_S298;

#line 285
    float4 _S303 = _S302->viewport_0;

#line 285
    float2 _S304 = float2(1.0) ;

#line 261
    float2 _S305 = clamp(_S299, float2(0.0) , _S302->viewport_0.xy - _S304);
    int2 _S306 = int2(floor(_S305 + float2(0.5) ));
    float _S307 = _S302->caustic_0.z;

#line 263
    float2 _S308 = _S304 / (_S304 + float2((_S307 * _S300))  * float2(0.5, 0.41999998688697815));
    float2 _S309 = _S305 - float2(_S306);
    float3 _S310 = float3(0.0) ;

#line 265
    int y_5 = int(-1);

#line 265
    float3 radiance_2 = _S310;

#line 265
    float total_4 = 0.0;

    for(;;)
    {

#line 267
        if(y_5 <= int(1))
        {
        }
        else
        {

#line 267
            break;
        }

#line 267
        int x_6 = int(-1);

        for(;;)
        {

#line 269
            if(x_6 <= int(1))
            {
            }
            else
            {

#line 269
                break;
            }
            int2 _S311 = int2(x_6, y_5);
            float2 _S312 = saturate(_S304 - abs(float2(_S311) - _S309) * _S308);
            float _S313 = _S312.x * _S312.y;

#line 273
            int2 _S314 = clampPixel_0(_S297, _S298, _S306 + _S311);

            int3 _S315 = int3(_S314, int(0));

#line 275
            float3 _S316 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S315)).xy), uint(((_S315)).z))).xyz, kernelContext_16);

#line 275
            float3 radiance_3 = radiance_2 + float3(_S313)  * _S316;
            float total_5 = total_4 + _S313;

#line 269
            x_6 = x_6 + int(1);

#line 269
            radiance_2 = radiance_3;

#line 269
            total_4 = total_5;

#line 269
        }

#line 267
        y_5 = y_5 + int(1);

#line 267
    }

#line 279
    float3 _S317 = radiance_2 / float3(max(total_4, 0.00009999999747379)) ;

#line 284
    float2 _S318 = float2(((3.0 + 39.0 * _S301) * (0.34999999403953552 + 0.64999997615814209 * _S300) * (_S303.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S319 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 285
    uint i_0 = 0U;

#line 285
    float3 farRadiance_0 = _S310;


    for(;;)
    {

#line 288
        if(i_0 < 4U)
        {
        }
        else
        {

#line 288
            break;
        }
        float2 _S320 = _S319[i_0] * _S318;

)cy_msl",
    R"cy_msl(#line 290
        int2 _S321 = clampPixel_0(_S297, _S298, int2(round(_S305 + _S320)));

#line 290
        int2 _S322 = clampPixel_0(_S297, _S298, int2(round(_S305 - _S320)));


        int3 _S323 = int3(_S321, int(0));

#line 293
        float3 _S324 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S323)).xy), uint(((_S323)).z))).xyz, kernelContext_16);

#line 293
        float3 farRadiance_1 = farRadiance_0 + _S324;
        int3 _S325 = int3(_S322, int(0));

#line 294
        float3 _S326 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S325)).xy), uint(((_S325)).z))).xyz, kernelContext_16);

#line 294
        float3 farRadiance_2 = farRadiance_1 + _S326;

#line 288
        i_0 = i_0 + 1U;

#line 288
        farRadiance_0 = farRadiance_2;

#line 288
    }

#line 297
    return mix(_S317, farRadiance_0 * float3(0.125) , float3((_S307 * smoothstep(0.05000000074505806, 0.43000000715255737, _S301) * (0.51999998092651367 + 0.43000000715255737 * _S300))) );
}


#line 14251 "hlsl.meta.slang"
float3 oceanSkyProbe_0(WaterParams_0 device* _S327, int _S328, float3 _S329, float _S330)
{

#line 14251
    WaterParams_0 device* _S331 = _S327+_S328;

#line 305 "water_shading.slang"
    float _S332 = mix(clamp(_S329.y, -1.0, 1.0), 0.27000001072883606, _S330 * _S330);


    return mix(mix(_S331->probeHorizon_0.xyz, _S331->probeZenith_0.xyz, float3(sqrt(max(0.0, _S332))) ), _S331->probeGround_0.xyz, float3(saturate(- _S332)) );
}


#line 308
float3 detailedReflection_0(const VertexOutput_0 thread* _S333, WaterParams_0 device* _S334, int _S335, int2 _S336, float3 _S337, float3 _S338, float3 _S339, float _S340, KernelContext_0 thread* kernelContext_17)
{

#line 308
    WaterParams_0 device* _S341 = _S334+_S335;

#line 308
    float4 _S342 = _S341->caustic_0;

#line 471
    float _S343 = _S341->caustic_0.w;

#line 471
    float _S344 = min(sqrt(_S343 * _S343 + _S340), 1.0);
    float _S345 = 1.0 - saturate(dot(_S337, _S339));


    float2 _S346 = _S337.xz;

#line 475
    float2 _S347 = _S338.xz - _S346;

    float2 _S348 = _S347 * float2((6.0 * _S343 * _S345)) ;



    float2 _S349 = normalize(kernelContext_17->push_0->row0_0.xz);
    float2 _S350 = _S346 + (_S347 * float2(0.46000000834465027)  + _S348 * float2(rsqrt(1.0 + 49.0 * dot(_S348, _S348))) );

#line 482
    float4 _S351 = _S341->viewport_0;

    float2 _S352 = float2(dot(_S350, _S349), dot(_S350, float2(- _S349.y, _S349.x))) * float2(_S341->viewport_0.w) ;

    float2 _S353 = float2(_S336);

#line 486
    float2 _S354 = _S341->viewport_0.xy;

#line 486
    float3 _S355 = filteredWaterReflection_0(_S334, _S335, _S353 + boundedReflectionOffset_0(_S353, _S354, _S352), _S345, _S344, kernelContext_17);

    if((_S341->probeHorizon_0.w) <= 0.5)
    {
        return _S355;
    }



    float2 _S356 = _S353 + _S352;
    float2 _S357 = min(_S356, _S354 - float2(1.0)  - _S356);

#line 502
    float _S358 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S357.x, _S357.y) / _S351.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_17->push_0->eye_0.xyz - _S333->world_0)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S344)));

#line 502
    float3 _S359 = oceanSkyProbe_0(_S334, _S335, reflect(- _S339, _S338), _S344);

    return mix(_S355, _S359, float3((_S358 * _S342.z)) );
}


#line 504
float waterFresnel_1(WaterParams_0 device* _S360, int _S361, float3 _S362, float3 _S363)
{

#line 504
    WaterParams_0 device* _S364 = _S360+_S361;

#line 512
    float _S365 = _S364->inScatter_0.w;
    float _S366 = 1.0 - saturate(dot(_S362, _S363));

#line 519
    return _S365 + (1.0 - _S365) * (pow(_S366, 5.0) / (1.0 + 2.59999990463256836 * _S364->caustic_0.z * _S364->caustic_0.w * _S366 * _S366));
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S367 = roughness_0 * roughness_0;

    float _S368 = _S367 / max(_S367, 1.0 - (1.0 - _S367) * normalDotHalf_0 * normalDotHalf_0);
    return _S368 * _S368;
}


#line 318
float sunHighlight_1(WaterParams_0 device* _S369, int _S370, float3 _S371, float3 _S372, float3 _S373, float _S374, KernelContext_0 thread* kernelContext_18)
{

#line 527
    float3 _S375 = normalize(- kernelContext_18->push_0->light_0.xyz + _S373);

#line 533
    float _S376 = saturate(dot(_S372, _S375));


    float _S377 = 0.5 * _S374;

#line 536
    float _S378 = sqrt(0.00810000021010637 + _S377);
    float _S379 = sqrt(0.04839999973773956 + _S377);

#line 543
    return mix(pow(saturate(dot(_S371, _S375)), 120.0), (0.93999999761581421 * (boundedWaterHighlight_0(_S376, _S378) * (0.00810000021010637 / (_S378 * _S378))) + 0.05999999865889549 * (boundedWaterHighlight_0(_S376, _S379) * (0.04839999973773956 / (_S379 * _S379)))) * smoothstep(0.0, 0.05999999865889549, - kernelContext_18->push_0->light_0.y), (_S369+_S370)->caustic_0.z);
}


#line 579
float bubbleHoles_0(float2 p_0, float openness_0)
{
    float2 _S380 = floor(p_0);

#line 581
    float hole_0 = 0.0;

#line 581
    int y_6 = int(-1);

    for(;;)
    {

#line 583
        if(y_6 <= int(1))
        {
        }
        else
        {

#line 583
            break;
        }

#line 583
        int x_7 = int(-1);

        for(;;)
        {

#line 585
            if(x_7 <= int(1))
            {
            }
            else
            {

#line 585
                break;
            }
            float2 _S381 = _S380 + float2(float(x_7), float(y_6));

            float3 _S382 = float3((hashPcg3d_0(uint3(int3(int2(_S381) + int2(int(4096)) , int(7))))) >> (uint3(8U) )) * float3(5.9604644775390625e-08) ;

            float _S383 = openness_0 * (0.34999999403953552 + 0.44999998807907104 * _S382.z);
            float _S384 = max(hole_0, 1.0 - smoothstep(0.55000001192092896 * _S383, _S383, length(p_0 - (_S381 + float2(0.15000000596046448)  + float2(0.69999998807907104)  * _S382.xy))));

#line 585
            int x_8 = x_7 + int(1);

#line 585
            hole_0 = _S384;

#line 585
            x_7 = x_8;

#line 585
        }

#line 583
        y_6 = y_6 + int(1);

#line 583
    }

#line 595
    return hole_0;
}


#line 602
float foamLace_0(float2 xz_1, float seconds_1, float pixelMetres_0)
{
    float3 _S385 = float3(xz_1 * float2(0.89999997615814209) , seconds_1 * 0.05000000074505806);
    float2 _S386 = float2(valueNoise_0(_S385), valueNoise_0(_S385 + float3(31.0) )) - float2(0.5) ;
    float _S387 = smoothstep(0.15000000596046448, 0.85000002384185791, valueNoise_0(float3(xz_1 * float2(0.44999998807907104)  + float2(57.0) , seconds_1 * 0.03999999910593033)));

    array<float, int(2)> _S388 = { 0.2199999988079071, 0.75 };

#line 608
    uint i_1 = 0U;

#line 608
    float lace_0 = 1.0;
    for(;;)
    {

#line 609
        if(i_1 < 2U)
        {
        }
        else
        {

#line 609
            break;
        }
        float2 _S389 = float2(0.10999999940395355, -0.07000000029802322) * float2(seconds_1) ;

#line 611
        float _S390;

#line 611
        if(i_1 == 0U)
        {

#line 611
            _S390 = 1.0;

#line 611
        }
        else
        {

#line 611
            _S390 = 0.60000002384185791;

#line 611
        }



        float lace_1 = lace_0 * mix(0.60000002384185791, 1.0 - bubbleHoles_0((xz_1 + _S386 * float2((0.80000001192092896 * _S388[i_1])) ) / float2(_S388[i_1])  + _S389 * float2(_S390)  + float2((float(i_1) * 17.29999923706054688)) , mix(0.55000001192092896, 1.14999997615814209, _S387)), 1.0 - smoothstep(0.18000000715255737, 0.40000000596046448, pixelMetres_0 / _S388[i_1]));

#line 609
        i_1 = i_1 + 1U;

#line 609
        lace_0 = lace_1;

#line 609
    }

#line 617
    return lace_0;
}


)cy_msl",
    R"cy_msl(#line 111 "swash_coverage.slang"
float lacedFoam_0(float foam_2, float lace_2)
{



    return saturate(foam_2 * (0.30000001192092896 + 0.94999998807907104 * lace_2));
}


#line 116
float trailFoam_0(const VertexOutput_0 thread* _S391, WaterParams_0 device* _S392, int _S393, const WaterBed_0 thread* _S394, float _S395, float _S396)
{

#line 116
    WaterParams_0 device* _S397 = _S392+_S393;

#line 633 "water_shading.slang"
    float _S398 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S391->color_0.y));
    if(_S398 <= 0.0)
    {
        return 0.0;
    }



    float _S399 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S391->world_0.xz * float2(1.89999997615814209) , _S397->surface_0.y * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S396));
    float _S400 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S395 - 0.5) * 2.0);

#line 642
    float _S401;
    if(_S394->hasBed_0)
    {

#line 643
        _S401 = smoothstep(0.34999999403953552, 2.29999995231628418, _S394->column_0);

#line 643
    }
    else
    {

#line 643
        _S401 = 1.0;

#line 643
    }
    return _S397->caustic_0.z * _S398 * (0.07000000029802322 + 0.87999999523162842 * _S399 * _S400) * _S401;
}


#line 70 "swash_coverage.slang"
float shoreTapX_0(int i_2)
{

#line 71
    if(i_2 == int(0))
    {

#line 72
        return 1.0;
    }
    if(i_2 == int(3))
    {

#line 75
        return -1.0;
    }

#line 75
    bool _S402;

    if(i_2 == int(1))
    {

#line 77
        _S402 = true;

#line 77
    }
    else
    {

#line 77
        _S402 = i_2 == int(5);

#line 77
    }

#line 77
    float _S403;

#line 77
    if(_S402)
    {

#line 77
        _S403 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S403 = -0.5;

#line 77
    }

#line 77
    return _S403;
}




float shoreTapZ_0(int i_3)
{

#line 83
    bool _S404;
    if(i_3 == int(0))
    {

#line 84
        _S404 = true;

#line 84
    }
    else
    {

#line 84
        _S404 = i_3 == int(3);

#line 84
    }

#line 84
    if(_S404)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S405;

    if(i_3 < int(3))
    {

#line 87
        _S405 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S405 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S405;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S406;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S406 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S406 = false;

#line 100
    }

#line 100
    if(_S406)
    {

#line 100
        _S406 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S406 = false;

#line 100
    }

#line 100
    return _S406;
}


#line 100
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S407, WaterParams_0 device* _S408, int _S409, const WaterBed_0 thread* _S410, float _S411, KernelContext_0 thread* kernelContext_19)
{

#line 553 "water_shading.slang"
    float _S412 = clamp(1.39999997615814209 / max(_S411, 0.00100000004749745), 1.0, 24.0);

#line 553
    float3 _S413 = _S410->straightBed_0;
    float _S414 = _S410->straightBed_0.y;

#line 554
    int i_4 = int(0);

#line 554
    float heightSum_0 = _S414;

#line 554
    float weight_0 = 1.0;

    for(;;)
    {

#line 556
        if(i_4 < int(6))
        {
        }
        else
        {

#line 556
            break;
        }

#line 556
        int2 _S415 = clampPixel_0(_S408, _S409, _S410->pixel_0 + int2(round(float2(shoreTapX_0(i_4), shoreTapZ_0(i_4)) * float2(_S412) )));



        int3 _S416 = int3(_S415, int(0));

#line 560
        float _S417 = ((kernelContext_19->water_0->refractionDepth_0).read(vec<uint,2>(((_S416)).xy), uint(((_S416)).z)).x);
        if(_S417 <= 0.0)
        {

#line 562
            i_4 = i_4 + int(1);

#line 556
            continue;
        }

#line 556
        float3 _S418 = worldAt_0(_S408, _S409, float2(_S415) + float2(0.5) , _S417);

#line 564
        float _S419 = _S418.y;

#line 564
        if(!shoreTapUsable_0(_S419, _S414, length(_S418.xz - _S413.xz)))
        {

#line 565
            i_4 = i_4 + int(1);

#line 556
            continue;
        }

#line 567
        float weight_1 = weight_0 + 1.0;

#line 567
        heightSum_0 = heightSum_0 + _S419;

#line 567
        weight_0 = weight_1;

#line 556
        i_4 = i_4 + int(1);

)cy_msl",
    R"cy_msl(#line 556
    }

#line 572
    float _S420 = max(_S407->world_0.y - heightSum_0 / weight_0, 0.0);

    return mix(_S420, max(_S420, length(_S413.xz - _S407->world_0.xz)), _S410->wall_0);
}


#line 26 "swash_coverage.slang"
float shoreFilm_0(float column_1, float grain_0)
{

#line 26
    float tip_0;
    if(column_1 < 0.20000000298023224)
    {

#line 27
        tip_0 = 1.0 - 5.0 * column_1;

#line 27
    }
    else
    {

#line 27
        tip_0 = 0.0;

#line 27
    }
    return column_1 * (1.0 - 0.85000002384185791 * tip_0 * tip_0 * (1.0 - grain_0));
}


#line 40
float shoreRamp_0(float lo_0, float hi_0, float x_9)
{

#line 41
    return smoothstep(lo_0, hi_0, x_9);
}

float shoreFoam_0(float depth_0, float crest_0, float grain_1, float coastalTag_0)
{

    float front_0 = 0.03500000014901161 + 0.11999999731779099 * grain_1;
    float wet_0 = shoreRamp_0(0.0, 0.02500000037252903, depth_0);
    float edge_0 = 1.0 - shoreRamp_0(front_0, front_0 + 0.18000000715255737 + 0.20000000298023224 * crest_0, depth_0);
    float lace_3 = shoreRamp_0(0.2800000011920929, 0.75999999046325684, grain_1 + 0.15000000596046448 * crest_0 - 0.40000000596046448 * depth_0);
    float _S421 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

#line 51
    float source_0;
    if(coastalTag_0 >= 0.99989998340606689)
    {

#line 53
        if(coastalTag_0 > 1.0)
        {

#line 53
            source_0 = coastalTag_0 - 1.0;

#line 53
        }
        else
        {

#line 53
            source_0 = 0.0;

#line 53
        }

#line 53
        source_0 = source_0 + (1.0 - source_0) * 0.77999997138977051 * crest_0;

#line 52
    }
    else
    {

#line 52
        source_0 = _S421;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_3);
}


#line 56
WaterFoam_0 waterFoam_1(const VertexOutput_0 thread* _S422, WaterParams_0 device* _S423, int _S424, const WaterBed_0 thread* _S425, float _S426, KernelContext_0 thread* kernelContext_20)
{

#line 56
    WaterParams_0 device* _S427 = _S423+_S424;

#line 652 "water_shading.slang"
    thread WaterFoam_0 result_7;

#line 652
    float _S428 = _S425->column_0;
    (&result_7)->filmColumn_0 = _S425->column_0;
    float open_1 = saturate((_S422->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 672
    float open_2 = saturate(open_1 + max(_S426 - 0.11999999731779099, 0.0) * smoothstep(0.01999999955296516, 0.20000000298023224, open_1 + _S426));

#line 672
    float3 _S429 = _S422->world_0;
    float2 _S430 = _S422->world_0.xz;

#line 673
    float2 _S431 = _S430 + _S427->opticalDetail_0.yz;

#line 673
    float4 _S432 = _S427->surface_0;
    float _S433 = _S427->surface_0.y;

#line 674
    float _S434 = foamBreakup_0(_S431 * float2(1.70000004768371582)  + float2(2.0) , _S433);
    float _S435 = max(length(dfdx(_S430)), length(dfdy(_S430)));


    float _S436 = _S422->color_0.z;

#line 678
    float _S437 = saturate(_S436 - 1.0);

#line 678
    bool _S438;

    if(open_2 > 0.05999999865889549)
    {

#line 680
        _S438 = true;

#line 680
    }
    else
    {

#line 680
        _S438 = _S437 > 0.0;

#line 680
    }

#line 680
    if(_S438)
    {

#line 680
        _S438 = true;

#line 680
    }
    else
    {

#line 680
        if(_S425->hasBed_0)
        {

#line 680
            _S438 = _S428 < (2.0 * _S427->extinction_0.w);

#line 680
        }
        else
        {

#line 680
            _S438 = false;

#line 680
        }

#line 680
    }

#line 680
    bool _S439;

    if(_S438)
    {

#line 682
        _S439 = (_S427->sea_0.z) < 4.0;

#line 682
    }
    else
    {

#line 682
        _S439 = false;

#line 682
    }

#line 682
    float shore_1;
    if(_S439)
    {

#line 683
        shore_1 = foamLace_0(_S431, _S433, _S435);

#line 683
    }
    else
    {

#line 684
        if(_S438)
        {

#line 684
            shore_1 = 0.5;

#line 684
        }
        else
        {

#line 684
            shore_1 = 0.0;

#line 684
        }

#line 683
    }

    float _S440 = lacedFoam_0(smoothstep(0.05999999865889549, 0.43999999761581421, open_2) * (0.55000001192092896 + 0.44999998807907104 * _S434), shore_1);

#line 685
    float _S441 = trailFoam_0(_S422, _S423, _S424, _S425, _S434, _S435);

    float _S442 = _S427->caustic_0.z;

    float _S443 = max(mix(open_2, _S440, _S442), mix(_S437, lacedFoam_0(_S437 * (0.69999998807907104 + 0.30000001192092896 * _S434), shore_1), _S442));

#line 689
    bool _S444 = _S425->hasBed_0;

    if(_S425->hasBed_0)
    {

#line 691
        _S438 = _S428 < (2.0 * _S427->extinction_0.w);

#line 691
    }
    else
    {

#line 691
        _S438 = false;

#line 691
    }

#line 691
    float _S445;
    if(_S438)
    {

#line 692
        float _S446 = smoothedShoreColumn_0(_S422, _S423, _S424, _S425, _S435, kernelContext_20);

#line 692
        _S445 = _S446;

#line 692
    }
    else
    {

#line 692
        _S445 = _S428;

#line 692
    }

    (&result_7)->filmColumn_0 = _S445;
    if(_S444)
    {

#line 695
        _S438 = _S445 < (_S427->extinction_0.w);

#line 695
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 695
        _S438 = false;

#line 695
    }

#line 695
    if(_S438)
    {
        float _S447 = _S445 / _S427->extinction_0.w;
        float _S448 = smoothstep(0.00999999977648258, 0.2199999988079071, _S429.y - _S432.x);



        float _S449 = mix(0.5, (_S434 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S435));
        (&result_7)->filmColumn_0 = shoreFilm_0(_S445, _S449);

#line 703
        shore_1 = mix((1.0 - _S447) * _S434, lacedFoam_0(shoreFoam_0(_S447, _S448, _S449, _S436), shore_1), _S442);

#line 695
    }
    else
    {

#line 695
        shore_1 = 0.0;

#line 695
    }

#line 707
    float _S450 = max(shore_1, _S443);

#line 707
    (&result_7)->base_0 = _S450;
    (&result_7)->total_0 = max(_S450, _S441);
    return result_7;
}


#line 11 "swash_coverage.slang"
float swashCoverage_0(float column_2, float foam_3)
{


    float t_0 = saturate(column_2 * 5.0);

    float film_0 = t_0 * t_0 * (3.0 - 2.0 * t_0);
    float _S451 = (1.0 - film_0) * foam_3;

#line 18
    float _S452;

#line 18
    if(t_0 < 0.10000000149011612)
    {

#line 18
        _S452 = t_0 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S452 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S451 * _S452;
}


#line 169 "water.slang"
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_21)
{

#line 169
    WaterParams_0 device* _S453 = kernelContext_21->water_0->params_0;

#line 174
    float3 normal_4 = normalize(input_1->normal_0);

#line 174
    float3 _S454 = input_1->world_0;
    float3 _S455 = normalize(kernelContext_21->push_0->eye_0.xyz - input_1->world_0);
    float _S456 = dot(normal_4, _S455);

#line 176
    float3 normal_5;
    if(_S456 < 0.0)
    {



        if((kernelContext_21->push_0->eye_0.y) < (_S454.y))
        {

#line 182
            normal_5 = - normal_4;

#line 182
        }
        else
        {

#line 182
            normal_5 = normalize(normal_4 - float3((_S456 - 0.00100000004749745))  * _S455);

#line 182
        }

#line 177
    }
    else
    {

#line 177
        normal_5 = normal_4;

#line 177
    }

#line 186
    thread SurfaceDetail_0 detail_1;
    (&detail_1)->normal_1 = normal_5;
    (&detail_1)->folding_0 = 0.0;
    (&detail_1)->unresolvedSlope_0 = 0.0;

#line 189
    SurfaceDetail_0 _S457 = detailSurface_0(_S453, int(0), normal_5, _S454.xz, kernelContext_21);


    detail_1 = _S457;

    float3 _S458 = (&detail_1)->normal_1;
    float3 _S459 = kernelContext_21->push_0->sun_0.xyz;

#line 195
    float _S460 = sunThroughClouds_0(_S454, kernelContext_21);

#line 195
    float3 _S461 = _S459 * float3(_S460) ;
    float _S462 = saturate(dot(normal_5, - kernelContext_21->push_0->light_0.xyz));


    float3 _S463 = kernelContext_21->push_0->ambient_0.xyz + _S461 * float3(saturate(- kernelContext_21->push_0->light_0.y)) ;

#line 199
    WaterBed_0 _S464 = findWaterBed_1(input_1, _S453, int(0), normal_5, (&detail_1)->normal_1, kernelContext_21);

#line 199
    thread WaterBed_0 _S465 = _S464;

#line 199
    float3 _S466 = refractedRadiance_1(input_1, _S453, int(0), table_words_1, &_S465, _S461, _S463, kernelContext_21);

#line 199
    float3 _S467 = crestTransmission_0(input_1, _S453, int(0), _S458, _S455, _S461, kernelContext_21);

#line 206
    float3 refracted_0 = _S466 + _S467;

#line 206
    float3 _S468 = detailedReflection_0(input_1, _S453, int(0), _S464.pixel_0, normal_5, _S458, _S455, (&detail_1)->unresolvedSlope_0, kernelContext_21);

#line 206
    float _S469 = waterFresnel_1(_S453, int(0), _S458, _S455);

#line 206
    float _S470 = sunHighlight_1(_S453, int(0), normal_5, _S458, _S455, (&detail_1)->unresolvedSlope_0, kernelContext_21);

#line 224
    float3 _S471 = _S461 * float3(_S470)  * float3(kernelContext_21->push_0->sun_0.w) ;

#line 224
    thread WaterBed_0 _S472 = _S464;

#line 224
    WaterFoam_0 _S473 = waterFoam_1(input_1, _S453, int(0), &_S472, (&detail_1)->folding_0, kernelContext_21);

#line 224
    bool _S474;

#line 231
    if(_S464.hasBed_0)
    {

#line 231
        _S474 = (_S455.y) > 0.0;

#line 231
    }
    else
    {

#line 231
        _S474 = false;

#line 231
    }

#line 231
    float coverage_0;

#line 231
    if(_S474)
    {

#line 231
        coverage_0 = swashCoverage_0(_S473.filmColumn_0, saturate(_S473.total_0));

#line 231
    }
    else
    {

#line 231
        coverage_0 = 1.0;

#line 231
    }

#line 231
    thread WaterFoam_0 _S475 = _S473;

#line 231
    float3 _S476 = foamRadiance_1(&_S475, _S461, _S462, kernelContext_21);

#line 231
    float3 _S477 = tonemap_0(mix(mix(refracted_0, _S468, float3(_S469) ) + _S471, _S476, float3(_S473.total_0) ), kernelContext_21);

#line 243
    return float4(_S477, coverage_0);
}


#line 42 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct CyAerialPerspective_0
{
    float3 transmittance_0;
    float3 inScattering_0;
};


#line 63
float cyAerialSliceDepth_0(float4 shape_0, float4 planes_0, float slice_0)
{
    float _S478 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S478) / _S478, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_10, uint y_7, uint which_0)
{

    uint width_0 = uint(shape_1.x);


    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_7 * width_0 + x_10) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S479 = shape_2.x;
    float _S480 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S479 - 1.0, _S480 - 1.0));
    float _S481 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S481);
    float _S482 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S482);
    uint _S483 = min(x0_0 + 1U, uint(_S479) - 1U);
    uint _S484 = min(y0_0 + 1U, uint(_S480) - 1U);



    float3 _S485 = float3((_S481 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S483, y0_0, which_1), _S485), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S484, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S483, _S484, which_1), _S485), float3((_S482 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_2)
{
    thread CyAerialPerspective_0 result_8;
    float3 _S486 = float3(1.0) ;

#line 102
    (&result_8)->transmittance_0 = _S486;
    float3 _S487 = float3(0.0) ;

)cy_msl",
    R"cy_msl(#line 103
    (&result_8)->inScattering_0 = _S487;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_1 = dot(offset_2, forward_0.xyz);

#line 110
    bool _S488;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S488 = true;

#line 111
    }
    else
    {

#line 111
        _S488 = depth_1 <= 0.0;

#line 111
    }

#line 111
    if(_S488)
    {
        return result_8;
    }



    float2 texel_1 = float2((dot(offset_2, right_0.xyz) / (depth_1 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_2, up_0.xyz) / (depth_1 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S489 = shape_3.z;

#line 122
    uint last_0 = uint(_S489) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S490 = saturate(depth_1 / max(first_0, 9.99999997475242708e-07));

#line 127
    float fraction_0;

#line 127
    uint farSlice_0;

#line 127
    float3 nearT_0;

#line 127
    float3 nearS_0;
    if(depth_1 > first_0)
    {
        float _S491 = planes_1.x;


        uint _S492 = min(uint(max(pow(saturate((depth_1 - _S491) / max(planes_1.y - _S491, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S489 - 1.0, 0.0)), last_0);

#line 133
        float3 _S493 = cyAerialPlane_0(table_words_4, shape_3, _S492, texel_1, 0U);

#line 133
        float3 _S494 = cyAerialPlane_0(table_words_4, shape_3, _S492, texel_1, 1U);


        uint _S495 = _S492 + 1U;

#line 136
        uint _S496 = min(_S495, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S492));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S495));
        if(_S492 == last_0)
        {

#line 139
            fraction_0 = 1.0;

#line 139
        }
        else
        {

#line 139
            fraction_0 = saturate((depth_1 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));

#line 139
        }

#line 139
        farSlice_0 = _S496;

#line 139
        nearT_0 = _S493;

#line 139
        nearS_0 = _S494;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S486;

#line 128
        fraction_0 = _S490;

#line 128
        nearS_0 = _S487;

#line 128
    }

#line 128
    float3 _S497 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S498 = float3(fraction_0) ;

#line 143
    (&result_8)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S498);
    (&result_8)->inScattering_0 = mix(nearS_0, _S497, _S498);
    return result_8;
}


#line 52 "water_shading.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_1, KernelContext_0 thread* kernelContext_22)
{

#line 52
    CyAerialPerspective_0 _S499 = cyAerialPerspectiveAt_0(table_words_5, bed_1 - kernelContext_22->push_0->eye_0.xyz);


    return max(stored_0 - _S499.inScattering_0, float3(0.0) ) / max(_S499.transmittance_0, float3(0.00009999999747379) );
}


#line 55
float3 refractedRadiance_2(const VertexOutput_0 thread* _S500, WaterParams_0 device* _S501, int _S502, float4 device* _S503, const WaterBed_0 thread* _S504, float3 _S505, float3 _S506, KernelContext_0 thread* kernelContext_23)
{

#line 55
    WaterParams_0 device* _S507 = _S501+_S502;

#line 443
    float3 _S508 = exp(- _S507->extinction_0.xyz * float3(_S504->path_0) );
    int3 _S509 = int3(_S504->bentPixel_0, int(0));

#line 444
    float3 _S510 = untonemap_0(((kernelContext_23->water_0->refraction_0).read(vec<uint,2>(((_S509)).xy), uint(((_S509)).z))).xyz, kernelContext_23);

#line 444
    float3 bedRadiance_2;
    if((_S504->bentDepth_0) > 0.0)
    {

#line 445
        float3 _S511 = bedBeforeAir_0(_S503, _S510, _S504->bed_0, kernelContext_23);

#line 457
        if((_S507->surface_0.z) > 0.0)
        {

#line 457
            float _S512 = causticGain_0(_S501, _S502, _S504, _S505, kernelContext_23);

#line 457
            bedRadiance_2 = _S511 * float3(_S512) ;

#line 457
        }
        else
        {

#line 457
            bedRadiance_2 = _S511;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_2 = _S510;

#line 445
    }

#line 462
    return bedRadiance_2 * _S508 + (float3(1.0)  - _S508) * _S507->inScatter_0.xyz * _S506;
}


#line 60
float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_1, float3 reflected_0, float fresnel_0, float3 glitter_0, float3 foamRadiance_2, float foam_4, KernelContext_0 thread* kernelContext_24)
{
    CyAerialPerspective_0 _S513 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_24->push_0->eye_0.xyz);

#line 62
    float3 _S514 = float3((1.0 - fresnel_0)) ;

#line 69
    return mix(float3(fresnel_0)  * reflected_0 + (_S514 * refracted_1 + glitter_0) * _S513.transmittance_0 + _S514 * _S513.inScattering_0, foamRadiance_2 * _S513.transmittance_0 + _S513.inScattering_0, float3(foam_4) );
}


#line 169 "water.slang"
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_25)
{

#line 169
    WaterParams_0 device* _S515 = kernelContext_25->water_0->params_0;

#line 169
    WaterParams_0 device* _S516 = kernelContext_25->water_0->params_0+int(0);

#line 174
    float3 normal_6 = normalize(input_2->normal_0);

#line 174
    float3 _S517 = input_2->world_0;
    float3 _S518 = normalize(kernelContext_25->push_0->eye_0.xyz - input_2->world_0);
    float _S519 = dot(normal_6, _S518);

#line 176
    float3 normal_7;
    if(_S519 < 0.0)
    {



        if((kernelContext_25->push_0->eye_0.y) < (_S517.y))
        {

#line 182
            normal_7 = - normal_6;

#line 182
        }
        else
        {

#line 182
            normal_7 = normalize(normal_6 - float3((_S519 - 0.00100000004749745))  * _S518);

#line 182
        }

#line 177
    }
    else
    {

#line 177
        normal_7 = normal_6;

#line 177
    }

#line 186
    thread SurfaceDetail_0 detail_2;
    (&detail_2)->normal_1 = normal_7;
    (&detail_2)->folding_0 = 0.0;
    (&detail_2)->unresolvedSlope_0 = 0.0;

#line 194
    float3 _S520 = (&detail_2)->normal_1;
    float3 _S521 = kernelContext_25->push_0->sun_0.xyz;

#line 195
    float _S522 = sunThroughClouds_0(_S517, kernelContext_25);

#line 195
    float3 _S523 = _S521 * float3(_S522) ;
    float _S524 = saturate(dot(normal_7, - kernelContext_25->push_0->light_0.xyz));


    float3 _S525 = kernelContext_25->push_0->ambient_0.xyz + _S523 * float3(saturate(- kernelContext_25->push_0->light_0.y)) ;

#line 199
    WaterBed_0 _S526 = findWaterBed_0(input_2, _S515, int(0), normal_7, (&detail_2)->normal_1, kernelContext_25);

)cy_msl",
    R"cy_msl(#line 199
    thread WaterBed_0 _S527 = _S526;

#line 199
    float3 _S528 = refractedRadiance_2(input_2, _S515, int(0), table_words_7, &_S527, _S523, _S525, kernelContext_25);

#line 199
    int2 _S529 = clampPixel_0(_S515, int(0), _S526.pixel_0 + int2(round(normal_7.xz * float2(_S516->viewport_0.w) )));

#line 220
    int3 _S530 = int3(_S529, int(0));

#line 220
    float3 _S531 = untonemap_0(((kernelContext_25->water_0->reflection_0).read(vec<uint,2>(((_S530)).xy), uint(((_S530)).z))).xyz, kernelContext_25);

#line 220
    float _S532 = waterFresnel_0(_S515, int(0), _S520, _S518);

#line 220
    float _S533 = sunHighlight_0(_S515, int(0), normal_7, _S520, _S518, (&detail_2)->unresolvedSlope_0, kernelContext_25);



    float3 _S534 = _S523 * float3(_S533)  * float3(kernelContext_25->push_0->sun_0.w) ;

#line 224
    thread WaterBed_0 _S535 = _S526;

#line 224
    WaterFoam_0 _S536 = waterFoam_0(input_2, _S515, int(0), &_S535, (&detail_2)->folding_0);

#line 224
    thread WaterFoam_0 _S537 = _S536;

#line 224
    float3 _S538 = foamRadiance_0(&_S537, _S523, _S524, kernelContext_25);

#line 224
    float3 _S539 = seenThroughAir_0(table_words_7, _S517, _S528, _S531, _S532, _S534, _S538, _S536.total_0, kernelContext_25);

#line 224
    float3 _S540 = tonemap_0(_S539, kernelContext_25);

#line 238
    return float4(_S540, 1.0);
}


#line 238
float3 refractedRadiance_3(const VertexOutput_0 thread* _S541, WaterParams_0 device* _S542, int _S543, float4 device* _S544, const WaterBed_0 thread* _S545, float3 _S546, float3 _S547, KernelContext_0 thread* kernelContext_26)
{

#line 238
    WaterParams_0 device* _S548 = _S542+_S543;

#line 238
    float _S549 = _S545->shallow_0;

#line 437 "water_shading.slang"
    bool _S550 = (_S545->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_3;



    if(_S550)
    {

#line 441
        bedRadiance_3 = _S548->extinction_0.xyz * (float3(1.0)  - float3(_S549)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_3 = _S548->extinction_0.xyz;

#line 441
    }

    float3 _S551 = exp(- bedRadiance_3 * float3(_S545->path_0) );
    int3 _S552 = int3(_S545->bentPixel_0, int(0));

#line 444
    float3 _S553 = untonemap_0(((kernelContext_26->water_0->refraction_0).read(vec<uint,2>(((_S552)).xy), uint(((_S552)).z))).xyz, kernelContext_26);
    if((_S545->bentDepth_0) > 0.0)
    {
        if(_S550)
        {

#line 447
            float3 _S554 = shallowBedFilter_0(_S542, _S543, float2(_S545->pixel_0) + _S545->bend_0, _S541->clip_0.z, _S545->bed_0.y, _S545->footprint_0, _S553, kernelContext_26);

#line 447
            bedRadiance_3 = mix(_S553, _S554, float3(_S549) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_3 = _S553;

#line 447
        }

#line 447
        float3 _S555 = bedBeforeAir_0(_S544, bedRadiance_3, _S545->bed_0, kernelContext_26);

#line 457
        if((_S548->surface_0.z) > 0.0)
        {

#line 457
            float _S556 = causticGain_1(_S542, _S543, _S545, _S546, kernelContext_26);

#line 457
            bedRadiance_3 = _S555 * float3(_S556) ;

#line 457
        }
        else
        {

#line 457
            bedRadiance_3 = _S555;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_3 = _S553;

#line 445
    }

#line 462
    return bedRadiance_3 * _S551 + (float3(1.0)  - _S551) * _S548->inScatter_0.xyz * _S547;
}


#line 169 "water.slang"
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_27)
{

#line 169
    WaterParams_0 device* _S557 = kernelContext_27->water_0->params_0;

#line 174
    float3 normal_8 = normalize(input_3->normal_0);

#line 174
    float3 _S558 = input_3->world_0;
    float3 _S559 = normalize(kernelContext_27->push_0->eye_0.xyz - input_3->world_0);
    float _S560 = dot(normal_8, _S559);

#line 176
    float3 normal_9;
    if(_S560 < 0.0)
    {



        if((kernelContext_27->push_0->eye_0.y) < (_S558.y))
        {

#line 182
            normal_9 = - normal_8;

#line 182
        }
        else
        {

#line 182
            normal_9 = normalize(normal_8 - float3((_S560 - 0.00100000004749745))  * _S559);

#line 182
        }

#line 177
    }
    else
    {

#line 177
        normal_9 = normal_8;

#line 177
    }

#line 186
    thread SurfaceDetail_0 detail_3;
    (&detail_3)->normal_1 = normal_9;
    (&detail_3)->folding_0 = 0.0;
    (&detail_3)->unresolvedSlope_0 = 0.0;

#line 189
    SurfaceDetail_0 _S561 = detailSurface_0(_S557, int(0), normal_9, _S558.xz, kernelContext_27);


    detail_3 = _S561;

    float3 _S562 = (&detail_3)->normal_1;
    float3 _S563 = kernelContext_27->push_0->sun_0.xyz;

#line 195
    float _S564 = sunThroughClouds_0(_S558, kernelContext_27);

#line 195
    float3 _S565 = _S563 * float3(_S564) ;
    float _S566 = saturate(dot(normal_9, - kernelContext_27->push_0->light_0.xyz));


    float3 _S567 = kernelContext_27->push_0->ambient_0.xyz + _S565 * float3(saturate(- kernelContext_27->push_0->light_0.y)) ;

#line 199
    WaterBed_0 _S568 = findWaterBed_1(input_3, _S557, int(0), normal_9, (&detail_3)->normal_1, kernelContext_27);

#line 199
    thread WaterBed_0 _S569 = _S568;

#line 199
    float3 _S570 = refractedRadiance_3(input_3, _S557, int(0), table_words_8, &_S569, _S565, _S567, kernelContext_27);

#line 199
    float3 _S571 = crestTransmission_0(input_3, _S557, int(0), _S562, _S559, _S565, kernelContext_27);

#line 206
    float3 refracted_2 = _S570 + _S571;

#line 206
    float3 _S572 = detailedReflection_0(input_3, _S557, int(0), _S568.pixel_0, normal_9, _S562, _S559, (&detail_3)->unresolvedSlope_0, kernelContext_27);

#line 206
    float _S573 = waterFresnel_1(_S557, int(0), _S562, _S559);

#line 206
    float _S574 = sunHighlight_1(_S557, int(0), normal_9, _S562, _S559, (&detail_3)->unresolvedSlope_0, kernelContext_27);

#line 224
    float3 _S575 = _S565 * float3(_S574)  * float3(kernelContext_27->push_0->sun_0.w) ;

#line 224
    thread WaterBed_0 _S576 = _S568;

#line 224
    WaterFoam_0 _S577 = waterFoam_1(input_3, _S557, int(0), &_S576, (&detail_3)->folding_0, kernelContext_27);

#line 224
    bool _S578;

#line 231
    if(_S568.hasBed_0)
    {

#line 231
        _S578 = (_S559.y) > 0.0;

#line 231
    }
    else
    {

#line 231
        _S578 = false;

#line 231
    }

#line 231
    float coverage_1;

#line 231
    if(_S578)
    {

#line 231
        coverage_1 = swashCoverage_0(_S577.filmColumn_0, saturate(_S577.total_0));

#line 231
    }
    else
    {

#line 231
        coverage_1 = 1.0;

#line 231
    }

#line 231
    thread WaterFoam_0 _S579 = _S577;

)cy_msl",
    R"cy_msl(#line 231
    float3 _S580 = foamRadiance_1(&_S579, _S565, _S566, kernelContext_27);

#line 231
    float3 _S581 = seenThroughAir_0(table_words_8, _S558, refracted_2, _S572, _S573, _S575, _S580, _S577.total_0, kernelContext_27);

#line 231
    float3 _S582 = tonemap_0(_S581, kernelContext_27);

#line 238
    return float4(_S582, coverage_1);
}


#line 28 "../../../src/rendering/shaders/cy/underwater.slang"
float3 cyThroughWater_0(float3 source_1, float3 extinction_1, float3 background_0, float metres_0)
{
    float3 _S583 = exp(- max(extinction_1, float3(0.0) ) * float3(max(metres_0, 0.0)) );
    return background_0 * _S583 + (float3(1.0)  - _S583) * source_1;
}


#line 58 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
bool cyAerialPerspectiveEnabled_0(float4 device* table_words_9)
{
    return (table_words_9[int(0)].w) > 0.5;
}


#line 60
struct pixelOutput_0
{
    float4 output_0 [[color(0)]];
};


#line 60
struct pixelInput_0
{
    float3 world_3 [[user(TEXCOORD)]];
    float3 normal_10 [[user(TEXCOORD_1)]];
    float3 color_1 [[user(TEXCOORD_2)]];
};


#line 60
int2 submergedLookup_0(WaterParams_0 device* _S584, int _S585, float3 _S586, int2 _S587, KernelContext_0 thread* kernelContext_28)
{

#line 60
    WaterParams_0 device* _S588 = _S584+_S585;

#line 248 "water.slang"
    float4 _S589 = float4(_S586, 1.0);
    float _S590 = dot(kernelContext_28->push_0->row3_0, _S589);
    if(_S590 <= 0.00100000004749745)
    {

#line 251
        return _S587;
    }
    float2 _S591 = float2(dot(kernelContext_28->push_0->row0_0, _S589), dot(kernelContext_28->push_0->row1_0, _S589)) / float2(_S590)  * float2(0.5, -0.5) + float2(0.5) ;

#line 253
    bool _S592;
    if(any(_S591 < (float2(0.0) )))
    {

#line 254
        _S592 = true;

#line 254
    }
    else
    {

#line 254
        _S592 = any(_S591 >= (float2(1.0) ));

#line 254
    }

#line 254
    if(_S592)
    {

#line 255
        return _S587;
    }

#line 255
    int2 _S593 = clampPixel_0(_S584, _S585, int2(_S591 * _S588->viewport_0.xy));
    return _S593;
}


#line 256
float4 shadeSubmergedSurface_0(const VertexOutput_0 thread* _S594, WaterParams_0 device* _S595, int _S596, KernelContext_0 thread* kernelContext_29)
{

#line 256
    WaterParams_0 device* _S597 = _S595+_S596;

#line 256
    float3 _S598 = _S594->world_0;

#line 262
    float3 _S599 = normalize(_S594->world_0 - kernelContext_29->push_0->eye_0.xyz);
    float3 normal_11 = normalize(_S594->normal_0);

#line 263
    float3 normal_12;
    if((dot(normal_11, _S599)) > 0.0)
    {

#line 264
        normal_12 = - normal_11;

#line 264
    }
    else
    {

#line 264
        normal_12 = normal_11;

#line 264
    }

    float _S600 = saturate(- dot(normal_12, _S599));

#line 266
    float4 _S601 = _S597->dive_0;
    float _S602 = _S597->dive_0.w;
    float _S603 = 1.0 - _S602 * _S602 * (1.0 - _S600 * _S600);
    int2 _S604 = int2(_S594->clip_0.xy);
    float _S605 = length(_S598 - kernelContext_29->push_0->eye_0.xyz);
    float _S606 = max(12.0, _S605 * 2.0);
    float3 _S607 = kernelContext_29->push_0->sun_0.xyz;

#line 272
    float _S608 = sunThroughClouds_0(_S598, kernelContext_29);
    float3 _S609 = _S597->inScatter_0.xyz * (kernelContext_29->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (_S607 * float3(_S608)  * float3(saturate(- kernelContext_29->push_0->light_0.y)) )) * float3(_S601.z) ;

#line 273
    float3 _S610 = float3(_S606) ;

#line 273
    int2 _S611 = submergedLookup_0(_S595, _S596, _S598 + reflect(_S599, normal_12) * _S610, _S604, kernelContext_29);



    int3 _S612 = int3(_S611, int(0));

#line 277
    float _S613 = ((kernelContext_29->water_0->refractionDepth_0).read(vec<uint,2>(((_S612)).xy), uint(((_S612)).z)).x);

#line 277
    float3 reflected_1;

    if(_S613 > 0.0)
    {

#line 279
        float3 _S614 = worldAt_0(_S595, _S596, float2(_S611) + float2(0.5) , _S613);


        if((_S614.y) < (_S598.y))
        {

#line 282
            float3 _S615 = untonemap_0(((kernelContext_29->water_0->refraction_0).read(vec<uint,2>(((_S612)).xy), uint(((_S612)).z))).xyz, kernelContext_29);

#line 282
            reflected_1 = cyThroughWater_0(_S609, _S597->extinction_0.xyz, _S615, length(_S614 - _S598));

#line 282
        }
        else
        {

#line 282
            reflected_1 = _S609;

#line 282
        }

#line 279
    }
    else
    {

#line 279
        reflected_1 = _S609;

#line 279
    }

#line 279
    float3 background_1;

#line 290
    if(_S603 > 0.0)
    {
        float _S616 = sqrt(_S603);
        float _S617 = _S602 * _S600;

#line 293
        float _S618 = _S617 - _S616;

#line 293
        int2 _S619 = submergedLookup_0(_S595, _S596, _S598 + (float3(_S602)  * _S599 + float3(_S618)  * normal_12) * _S610, _S604, kernelContext_29);

        int3 _S620 = int3(_S619, int(0));

#line 295
        float3 _S621 = untonemap_0(((kernelContext_29->water_0->reflection_0).read(vec<uint,2>(((_S620)).xy), uint(((_S620)).z))).xyz, kernelContext_29);
        float _S622 = _S618 / max(_S617 + _S616, 0.00000999999974738);
        float _S623 = _S602 * _S616;

#line 297
        float _S624 = (_S600 - _S623) / max(_S600 + _S623, 0.00000999999974738);

#line 297
        background_1 = mix(_S621, reflected_1, float3(saturate(0.5 * (_S622 * _S622 + _S624 * _S624))) );

#line 290
    }
    else
    {

#line 290
        background_1 = reflected_1;

#line 290
    }

#line 290
    float3 _S625 = tonemap_0(mix(background_1, cyThroughWater_0(_S609, _S597->extinction_0.xyz, background_1, _S605), float3(smoothstep(0.0, 1.0, _S601.x)) ), kernelContext_29);

#line 305
    return float4(_S625, 1.0);
}


[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S626 [[stage_in]], float4 clip_1 [[position]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 309
    thread KernelContext_0 kernelContext_30;

#line 309
    (&kernelContext_30)->water_0 = water_1;

#line 309
    (&kernelContext_30)->push_0 = push_1;

#line 309
    (&kernelContext_30)->cloudShadow_0 = cloudShadow_1;

#line 309
    WaterParams_0 device* _S627 = water_1->params_0;

#line 309
    bool _S628;


    if(((water_1->params_0+int(0))->dive_0.y) > 0.0)
    {

#line 312
        _S628 = (_S626.world_3.y) >= ((&kernelContext_30)->push_0->eye_0.y);

#line 312
    }
    else
    {

#line 312
        _S628 = false;

#line 312
    }

#line 312
    if(_S628)
    {

#line 312
        thread VertexOutput_0 _S629;

#line 312
        (&_S629)->clip_0 = clip_1;

#line 312
        (&_S629)->world_0 = _S626.world_3;

#line 312
        (&_S629)->normal_0 = _S626.normal_10;

#line 312
        (&_S629)->color_0 = _S626.color_1;

)cy_msl",
    R"cy_msl(#line 312
        float4 _S630 = shadeSubmergedSurface_0(&_S629, _S627, int(0), &kernelContext_30);

#line 312
        pixelOutput_0 _S631 = { _S630 };
        return _S631;
    }

#line 313
    float4 device* table_words_10 = (&kernelContext_30)->cloudShadow_0->aerial_0;



    bool _S632 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 317
    float4 _S633;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S632)
        {

#line 320
            thread VertexOutput_0 _S634;

#line 320
            (&_S634)->clip_0 = clip_1;

#line 320
            (&_S634)->world_0 = _S626.world_3;

#line 320
            (&_S634)->normal_0 = _S626.normal_10;

#line 320
            (&_S634)->color_0 = _S626.color_1;

#line 320
            float4 _S635 = shadeWater_3(&_S634, table_words_10, &kernelContext_30);

#line 320
            _S633 = _S635;

#line 320
        }
        else
        {

#line 320
            thread VertexOutput_0 _S636;

#line 320
            (&_S636)->clip_0 = clip_1;

#line 320
            (&_S636)->world_0 = _S626.world_3;

#line 320
            (&_S636)->normal_0 = _S626.normal_10;

#line 320
            (&_S636)->color_0 = _S626.color_1;

#line 320
            float4 _S637 = shadeWater_2(&_S636, table_words_10, &kernelContext_30);

#line 320
            _S633 = _S637;

#line 320
        }

#line 320
        pixelOutput_0 _S638 = { _S633 };

#line 320
        return _S638;
    }
    if(_S632)
    {

#line 322
        thread VertexOutput_0 _S639;

#line 322
        (&_S639)->clip_0 = clip_1;

#line 322
        (&_S639)->world_0 = _S626.world_3;

#line 322
        (&_S639)->normal_0 = _S626.normal_10;

#line 322
        (&_S639)->color_0 = _S626.color_1;

#line 322
        float4 _S640 = shadeWater_1(&_S639, table_words_10, &kernelContext_30);

#line 322
        _S633 = _S640;

#line 322
    }
    else
    {

#line 322
        thread VertexOutput_0 _S641;

#line 322
        (&_S641)->clip_0 = clip_1;

#line 322
        (&_S641)->world_0 = _S626.world_3;

#line 322
        (&_S641)->normal_0 = _S626.normal_10;

#line 322
        (&_S641)->color_0 = _S626.color_1;

#line 322
        float4 _S642 = shadeWater_0(&_S641, table_words_10, &kernelContext_30);

#line 322
        _S633 = _S642;

#line 322
    }

#line 322
    pixelOutput_0 _S643 = { _S633 };

#line 322
    return _S643;
}

)cy_msl");

}  // namespace cy::sample::world
