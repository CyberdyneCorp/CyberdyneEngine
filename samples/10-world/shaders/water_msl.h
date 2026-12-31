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

/// water_fragment.metal, 102289 bytes.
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


#line 307 "water.slang"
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

#line 175
    float3 normal_3;
    if((dot(normal_2, _S153)) < 0.0)
    {

#line 176
        normal_3 = - normal_2;

#line 176
    }
    else
    {

#line 176
        normal_3 = normal_2;

#line 176
    }

#line 182
    thread SurfaceDetail_0 detail_0;
    (&detail_0)->normal_1 = normal_3;
    (&detail_0)->folding_0 = 0.0;
    (&detail_0)->unresolvedSlope_0 = 0.0;

#line 190
    float3 _S154 = (&detail_0)->normal_1;
    float3 _S155 = kernelContext_9->push_0->sun_0.xyz;

#line 191
    float _S156 = sunThroughClouds_0(_S152, kernelContext_9);

#line 191
    float3 _S157 = _S155 * float3(_S156) ;
    float _S158 = saturate(dot(normal_3, - kernelContext_9->push_0->light_0.xyz));


    float3 _S159 = kernelContext_9->push_0->ambient_0.xyz + _S157 * float3(saturate(- kernelContext_9->push_0->light_0.y)) ;

#line 195
    WaterBed_0 _S160 = findWaterBed_0(input_0, _S150, int(0), normal_3, (&detail_0)->normal_1, kernelContext_9);

#line 195
    thread WaterBed_0 _S161 = _S160;

#line 195
    float3 _S162 = refractedRadiance_0(input_0, _S150, int(0), table_words_0, &_S161, _S157, _S159, kernelContext_9);

#line 195
    int2 _S163 = clampPixel_0(_S150, int(0), _S160.pixel_0 + int2(round(normal_3.xz * float2(_S151->viewport_0.w) )));

#line 216
    int3 _S164 = int3(_S163, int(0));

#line 216
    float3 _S165 = untonemap_0(((kernelContext_9->water_0->reflection_0).read(vec<uint,2>(((_S164)).xy), uint(((_S164)).z))).xyz, kernelContext_9);

#line 216
    float _S166 = waterFresnel_0(_S150, int(0), _S154, _S153);

#line 216
    float _S167 = sunHighlight_0(_S150, int(0), normal_3, _S154, _S153, (&detail_0)->unresolvedSlope_0, kernelContext_9);



    float3 _S168 = _S157 * float3(_S167)  * float3(kernelContext_9->push_0->sun_0.w) ;

#line 220
    thread WaterBed_0 _S169 = _S160;

#line 220
    WaterFoam_0 _S170 = waterFoam_0(input_0, _S150, int(0), &_S169, (&detail_0)->folding_0);

#line 220
    thread WaterFoam_0 _S171 = _S170;

#line 220
    float3 _S172 = foamRadiance_0(&_S171, _S157, _S158, kernelContext_9);

#line 220
    float3 _S173 = tonemap_0(mix(mix(_S162, _S165, float3(_S166) ) + _S168, _S172, float3(_S170.total_0) ), kernelContext_9);

#line 239
    return float4(_S173, 1.0);
}


#line 14729 "hlsl.meta.slang"
SurfaceDetail_0 detailSurface_0(WaterParams_0 device* _S174, int _S175, float3 _S176, float2 _S177, KernelContext_0 thread* kernelContext_10)
{

#line 14729
    WaterParams_0 device* _S178 = _S174+_S175;

#line 183 "water_shading.slang"
    float2 _S179 = dfdx(_S177);
    float2 _S180 = dfdy(_S177);
    float _S181 = length(_S177 - kernelContext_10->push_0->eye_0.xz);

#line 185
    float4 _S182 = _S178->mesh_0;
    float _S183 = max(_S178->mesh_0.x, _S178->mesh_0.y * _S181);
    float _S184 = _S178->mesh_0.z;

)cy_msl",
    R"cy_msl(#line 187
    float _S185;

#line 187
    if(_S184 > 0.0)
    {

#line 187
        _S185 = 1.0 - smoothstep(0.5 * _S184, _S184, _S181);

#line 187
    }
    else
    {

#line 187
        _S185 = 1.0;

#line 187
    }

    float2 _S186 = float2(0.0) ;

#line 194
    thread SurfaceDetail_0 result_5;
    (&result_5)->folding_0 = 0.0;
    (&result_5)->unresolvedSlope_0 = 0.0;

#line 196
    float4 _S187 = _S178->sea_0;


    uint _S188 = max(uint(_S178->sea_0.z), 1U);
    float _S189 = sqrt(float(_S188));

#line 200
    uint n_0 = 0U;

#line 200
    float2 carried_0 = _S177;

#line 200
    float2 slope_0 = _S186;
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

        thread float4 train_0 = _S178->ripples_0[47U - n_0];
        train_0.w = train_0.w * _S189;
        float _S190 = length(train_0.xy);
        float _S191 = max(_S190, 0.00009999999747379);

#line 207
        float _S192 = 6.28318548202514648 / _S191;
        float _S193 = _S185 * smoothstep(3.0, 5.0, _S192 / _S183);

        float _S194 = 1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(train_0.xy, _S179)), abs(dot(train_0.xy, _S180))));



        float _S195 = _S182.w;

#line 214
        float _S196 = train_0.w * mix(_S195, 1.0, _S193);
        (&result_5)->unresolvedSlope_0 = (&result_5)->unresolvedSlope_0 + (1.0 - _S194) * 0.5 * _S196 * _S196 * _S190 * _S190;

#line 215
        bool _S197;


        if(_S193 >= 1.0)
        {

#line 218
            _S197 = true;

#line 218
        }
        else
        {

#line 218
            _S197 = _S194 <= 0.0;

#line 218
        }

#line 218
        if(_S197)
        {

#line 219
            n_0 = n_0 + _S188;

#line 201
            continue;
        }

#line 220
        float _S198 = train_0.w * (1.0 - _S193) * _S195;
        float _S199 = dot(train_0.xy, carried_0) + train_0.z;
        float _S200 = _S198 * _S194;
        float _S201 = sin(_S199);
        float2 slope_1 = slope_0 - train_0.xy * float2((_S200 * _S201)) ;
        float _S202 = _S187.y;

#line 225
        float2 carried_1 = carried_0 - train_0.xy * float2((3.0 * _S202 * _S198 * _S201 / _S191)) ;

        if(_S192 > 0.30000001192092896)
        {
            (&result_5)->folding_0 = (&result_5)->folding_0 + _S202 * _S200 * _S190 * cos(_S199) * smoothstep(0.30000001192092896, 1.0, _S192);

#line 227
        }

#line 227
        carried_0 = carried_1;

#line 227
        slope_0 = slope_1;

#line 201
        n_0 = n_0 + _S188;

#line 201
    }

#line 234
    if((_S176.y) < 0.0)
    {

#line 234
        _S185 = -1.0;

#line 234
    }
    else
    {

#line 234
        _S185 = 1.0;

#line 234
    }
    float3 _S203 = _S176 * float3(_S185) ;

    float2 _S204 = - _S203.xz / float2(max(_S203.y, 0.05000000074505806))  + slope_0;
    (&result_5)->normal_1 = normalize(float3(- _S204.x, 1.0, - _S204.y)) * float3(_S185) ;
    return result_5;
}


#line 239
WaterBed_0 findWaterBed_1(const VertexOutput_0 thread* _S205, WaterParams_0 device* _S206, int _S207, float3 _S208, float3 _S209, KernelContext_0 thread* kernelContext_11)
{

#line 239
    WaterParams_0 device* _S210 = _S206+_S207;

#line 350
    thread WaterBed_0 result_6;

#line 350
    float4 _S211 = _S205->clip_0;
    int2 _S212 = int2(_S205->clip_0.xy);

#line 351
    (&result_6)->pixel_0 = _S212;
    int3 _S213 = int3(_S212, int(0));

#line 352
    float _S214 = ((kernelContext_11->water_0->refractionDepth_0).read(vec<uint,2>(((_S213)).xy), uint(((_S213)).z)).x);
    bool _S215 = _S214 > 0.0;

#line 353
    (&result_6)->hasBed_0 = _S215;

#line 353
    float2 _S216 = float2(0.5) ;

#line 353
    float3 _S217 = worldAt_0(_S206, _S207, float2(_S212) + _S216, _S214);

    (&result_6)->straightBed_0 = _S217;

#line 355
    float _S218;
    if(_S215)
    {

#line 356
        _S218 = max(_S205->world_0.y - _S217.y, 0.0);

#line 356
    }
    else
    {

#line 356
        _S218 = 10000.0;

#line 356
    }

#line 356
    (&result_6)->column_0 = _S218;

    float3 _S219 = dfdx(_S217);
    float3 _S220 = dfdy(_S217);
    (&result_6)->footprint_0 = max(length(_S219.xz), length(_S220.xz));
    float3 _S221 = cross(_S219, _S220);
    float _S222 = abs(_S221.y) / max(length(_S221), 9.99999997475242708e-07);
    if((&result_6)->hasBed_0)
    {

#line 363
        _S218 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S222);

#line 363
    }
    else
    {

#line 363
        _S218 = 0.0;

#line 363
    }

#line 363
    (&result_6)->wall_0 = _S218;

    if((&result_6)->hasBed_0)
    {

#line 365
        _S218 = _S210->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_6)->column_0));

#line 365
    }
    else
    {

#line 365
        _S218 = 0.0;

#line 365
    }

#line 364
    (&result_6)->shallow_0 = _S218;



    float2 _S223 = _S208.xz;

#line 368
    float _S224 = _S210->viewport_0.z;

#line 368
    float2 _S225 = _S223 * float2(_S224)  * float2(saturate((&result_6)->column_0 * 0.5)) ;
    float2 _S226 = (_S209.xz - _S223) * float2((_S218 * 0.25999999046325684 * _S224)) ;
    float2 _S227 = _S225 + _S226;

#line 370
    (&result_6)->bend_0 = _S227;

#line 370
    int2 _S228 = clampPixel_0(_S206, _S207, (&result_6)->pixel_0 + int2(round(_S227)));
    (&result_6)->bentPixel_0 = _S228;
    int3 _S229 = int3(_S228, int(0));

#line 372
    float _S230 = ((kernelContext_11->water_0->refractionDepth_0).read(vec<uint,2>(((_S229)).xy), uint(((_S229)).z)).x);

#line 372
    (&result_6)->bentDepth_0 = _S230;

#line 372
    bool _S231;

    if(_S230 > (_S211.z))
    {

#line 374
        _S231 = true;

#line 374
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 374
        if((&result_6)->hasBed_0)
        {

#line 374
            _S231 = ((&result_6)->bentDepth_0) <= 0.0;

#line 374
        }
        else
        {

#line 374
            _S231 = false;

#line 374
        }

#line 374
    }

#line 374
    if(_S231)
    {
        (&result_6)->bentPixel_0 = (&result_6)->pixel_0;
        (&result_6)->bentDepth_0 = _S214;

#line 374
    }

#line 374
    float3 _S232 = worldAt_0(_S206, _S207, float2((&result_6)->bentPixel_0) + _S216, (&result_6)->bentDepth_0);

#line 379
    (&result_6)->bed_0 = _S232;
    if(((&result_6)->bentDepth_0) > 0.0)
    {

#line 380
        _S218 = length((&result_6)->bed_0 - _S205->world_0);

#line 380
    }
    else
    {

#line 380
        _S218 = 10000.0;

#line 380
    }

#line 380
    (&result_6)->path_0 = _S218;
    return result_6;
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S233, int _S234, float2 _S235, float _S236, float _S237, float _S238, float3 _S239, KernelContext_0 thread* kernelContext_12)
{

#line 9081
    WaterParams_0 device* _S240 = _S233+_S234;

#line 93 "water_shading.slang"
    float2 _S241 = clamp(_S235, float2(0.0) , _S240->viewport_0.xy - float2(1.0) );
    int2 _S242 = int2(floor(_S241));
    float2 _S243 = fract(_S241);
    float _S244 = clamp(0.34999999403953552 + _S238, 0.34999999403953552, 1.29999995231628418);
    float3 _S245 = float3(0.0) ;

#line 97
    int y_4 = int(0);

#line 97
    float3 sum_0 = _S245;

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
            int2 _S246 = clampPixel_0(_S233, _S234, _S242 + int2(x_5, y_4));


            int3 _S247 = int3(_S246, int(0));

#line 104
            float _S248 = ((kernelContext_12->water_0->refractionDepth_0).read(vec<uint,2>(((_S247)).xy), uint(((_S247)).z)).x);

#line 104
            bool _S249;
            if(_S248 <= 0.0)
            {

#line 105
                _S249 = true;

#line 105
            }
            else
            {

#line 105
                _S249 = _S248 > _S236;

#line 105
            }

#line 105
            if(_S249)
            {

#line 106
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 101
            float3 _S250 = worldAt_0(_S233, _S234, float2(_S246) + float2(0.5) , _S248);

#line 107
            float _S251 = _S250.y;
            if(_S251 > (_S240->surface_0.x + 0.05999999865889549))
            {

#line 109
                x_5 = x_5 + int(1);

#line 101
                continue;
            }

#line 110
            float _S252 = 1.0 - smoothstep(0.10000000149011612, _S244, abs(_S251 - _S237));

#line 110
            float _S253;
            if(x_5 == int(0))
            {

#line 111
                _S253 = 1.0 - _S243.x;

#line 111
            }
            else
            {

#line 111
                _S253 = _S243.x;

#line 111
            }

#line 111
            float _S254;

#line 111
            if(y_4 == int(0))
            {

#line 111
                _S254 = 1.0 - _S243.y;

#line 111
            }
            else
            {

#line 111
                _S254 = _S243.y;

#line 111
            }

#line 111
            float _S255 = _S253 * _S254 * _S252;

#line 111
            float3 _S256 = untonemap_0(((kernelContext_12->water_0->refraction_0).read(vec<uint,2>(((_S247)).xy), uint(((_S247)).z))).xyz, kernelContext_12);

            float total_3 = total_2 + _S255;

#line 113
            sum_1 = sum_1 + float3(_S255)  * _S256;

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
        sum_0 = _S239;

#line 116
    }

#line 116
    return sum_0;
}


#line 116
float causticGain_1(WaterParams_0 device* _S257, int _S258, const WaterBed_0 thread* _S259, float3 _S260, KernelContext_0 thread* kernelContext_13)
{

#line 116
    WaterParams_0 device* _S261 = _S257+_S258;

#line 116
    float4 _S262 = _S261->surface_0;

#line 116
    float3 _S263 = _S259->bed_0;

#line 388
    float _S264 = max(_S261->surface_0.x - _S259->bed_0.y, 0.0);
    float3 _S265 = _S260 * float3(saturate(- kernelContext_13->push_0->light_0.y)) ;
    float3 _S266 = float3(1.0) ;

#line 390
    float _S267 = dot(_S265, _S266) / max(dot(_S265 + kernelContext_13->push_0->ambient_0.xyz, _S266), 9.99999997475242708e-07);
    float _S268 = exp(- _S261->extinction_0.y * _S264);

#line 391
    float _S269 = _S259->shallow_0;


    bool _S270 = (_S259->shallow_0) > 0.0;

#line 394
    float focus_0;

)cy_msl",
    R"cy_msl(    if(_S270)
    {

#line 396
        focus_0 = mix(_S259->footprint_0, max(_S259->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S264), _S269);

#line 396
    }
    else
    {

#line 396
        focus_0 = _S259->footprint_0;

#line 396
    }

#line 396
    float _S271 = causticFocus_0(_S257, _S258, _S263.xz, _S264, focus_0);


    if(_S270)
    {

#line 399
        focus_0 = 1.0 + (_S271 - 1.0) * (1.0 - 0.46000000834465027 * _S269);

#line 399
    }
    else
    {

#line 399
        focus_0 = _S271;

#line 399
    }



    return 1.0 + _S262.z * _S267 * _S268 * (focus_0 - 1.0);
}


#line 403
float3 refractedRadiance_1(const VertexOutput_0 thread* _S272, WaterParams_0 device* _S273, int _S274, float4 device* _S275, const WaterBed_0 thread* _S276, float3 _S277, float3 _S278, KernelContext_0 thread* kernelContext_14)
{

#line 403
    WaterParams_0 device* _S279 = _S273+_S274;

#line 403
    float _S280 = _S276->shallow_0;

#line 437
    bool _S281 = (_S276->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_1;



    if(_S281)
    {

#line 441
        bedRadiance_1 = _S279->extinction_0.xyz * (float3(1.0)  - float3(_S280)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_1 = _S279->extinction_0.xyz;

#line 441
    }

    float3 _S282 = exp(- bedRadiance_1 * float3(_S276->path_0) );
    int3 _S283 = int3(_S276->bentPixel_0, int(0));

#line 444
    float3 _S284 = untonemap_0(((kernelContext_14->water_0->refraction_0).read(vec<uint,2>(((_S283)).xy), uint(((_S283)).z))).xyz, kernelContext_14);
    if((_S276->bentDepth_0) > 0.0)
    {
        if(_S281)
        {

#line 447
            float3 _S285 = shallowBedFilter_0(_S273, _S274, float2(_S276->pixel_0) + _S276->bend_0, _S272->clip_0.z, _S276->bed_0.y, _S276->footprint_0, _S284, kernelContext_14);

#line 447
            bedRadiance_1 = mix(_S284, _S285, float3(_S280) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_1 = _S284;

#line 447
        }

#line 457
        if((_S279->surface_0.z) > 0.0)
        {

#line 457
            float _S286 = causticGain_1(_S273, _S274, _S276, _S277, kernelContext_14);

#line 457
            bedRadiance_1 = bedRadiance_1 * float3(_S286) ;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_1 = _S284;

#line 445
    }

#line 462
    return bedRadiance_1 * _S282 + (float3(1.0)  - _S282) * _S279->inScatter_0.xyz * _S278;
}


#line 462
float3 crestTransmission_0(const VertexOutput_0 thread* _S287, WaterParams_0 device* _S288, int _S289, float3 _S290, float3 _S291, float3 _S292, KernelContext_0 thread* kernelContext_15)
{

#line 462
    WaterParams_0 device* _S293 = _S288+_S289;

#line 416
    float3 _S294 = - kernelContext_15->push_0->light_0.xyz;

#line 428
    return mix(float3(0.05000000074505806, 0.62000000476837158, 0.46000000834465027), _S293->inScatter_0.xyz / float3(max(max(_S293->inScatter_0.x, _S293->inScatter_0.y), max(_S293->inScatter_0.z, 0.00009999999747379))) , float3(0.34999999403953552) ) * _S292 * float3(((2.40000009536743164 * pow(saturate(dot(_S291, kernelContext_15->push_0->light_0.xyz)), 4.0) * pow(saturate(0.5 - 0.5 * dot(_S294, _S290)), 3.0) + 0.05999999865889549 * pow(saturate(dot(_S291, _S290)), 2.0)) * saturate((_S287->world_0.y - _S293->surface_0.x) / max(0.5 * _S293->sea_0.x, 0.20000000298023224)) * (1.0 + 0.60000002384185791 * _S293->opticalDetail_0.x) * smoothstep(0.0, 0.11999999731779099, _S294.y) * _S293->caustic_0.z)) ;
}


#line 246
float2 boundedReflectionOffset_0(float2 pixel_1, float2 extent_0, float2 offset_1)
{

    float2 _S295 = min(float2(1.0) , float2(0.5)  * select(extent_0 - float2(1.0)  - pixel_1, pixel_1, offset_1 < (float2(0.0) )) / max(abs(offset_1), float2(0.00000999999974738) ));
    return offset_1 * (_S295 * (float2(2.0)  - _S295));
}


#line 285
float3 filteredWaterReflection_0(WaterParams_0 device* _S296, int _S297, float2 _S298, float _S299, float _S300, KernelContext_0 thread* kernelContext_16)
{

#line 285
    WaterParams_0 device* _S301 = _S296+_S297;

#line 285
    float4 _S302 = _S301->viewport_0;

#line 285
    float2 _S303 = float2(1.0) ;

#line 261
    float2 _S304 = clamp(_S298, float2(0.0) , _S301->viewport_0.xy - _S303);
    int2 _S305 = int2(floor(_S304 + float2(0.5) ));
    float _S306 = _S301->caustic_0.z;

#line 263
    float2 _S307 = _S303 / (_S303 + float2((_S306 * _S299))  * float2(0.5, 0.41999998688697815));
    float2 _S308 = _S304 - float2(_S305);
    float3 _S309 = float3(0.0) ;

#line 265
    int y_5 = int(-1);

#line 265
    float3 radiance_2 = _S309;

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
            int2 _S310 = int2(x_6, y_5);
            float2 _S311 = saturate(_S303 - abs(float2(_S310) - _S308) * _S307);
            float _S312 = _S311.x * _S311.y;

#line 273
            int2 _S313 = clampPixel_0(_S296, _S297, _S305 + _S310);

            int3 _S314 = int3(_S313, int(0));

#line 275
            float3 _S315 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S314)).xy), uint(((_S314)).z))).xyz, kernelContext_16);

#line 275
            float3 radiance_3 = radiance_2 + float3(_S312)  * _S315;
            float total_5 = total_4 + _S312;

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
    float3 _S316 = radiance_2 / float3(max(total_4, 0.00009999999747379)) ;

#line 284
    float2 _S317 = float2(((3.0 + 39.0 * _S300) * (0.34999999403953552 + 0.64999997615814209 * _S299) * (_S302.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S318 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 285
    uint i_0 = 0U;

#line 285
    float3 farRadiance_0 = _S309;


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
        float2 _S319 = _S318[i_0] * _S317;

#line 290
        int2 _S320 = clampPixel_0(_S296, _S297, int2(round(_S304 + _S319)));

#line 290
        int2 _S321 = clampPixel_0(_S296, _S297, int2(round(_S304 - _S319)));


        int3 _S322 = int3(_S320, int(0));

#line 293
        float3 _S323 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S322)).xy), uint(((_S322)).z))).xyz, kernelContext_16);

#line 293
        float3 farRadiance_1 = farRadiance_0 + _S323;
        int3 _S324 = int3(_S321, int(0));

#line 294
        float3 _S325 = untonemap_0(((kernelContext_16->water_0->reflection_0).read(vec<uint,2>(((_S324)).xy), uint(((_S324)).z))).xyz, kernelContext_16);

)cy_msl",
    R"cy_msl(#line 294
        float3 farRadiance_2 = farRadiance_1 + _S325;

#line 288
        i_0 = i_0 + 1U;

#line 288
        farRadiance_0 = farRadiance_2;

#line 288
    }

#line 297
    return mix(_S316, farRadiance_0 * float3(0.125) , float3((_S306 * smoothstep(0.05000000074505806, 0.43000000715255737, _S300) * (0.51999998092651367 + 0.43000000715255737 * _S299))) );
}


#line 14251 "hlsl.meta.slang"
float3 oceanSkyProbe_0(WaterParams_0 device* _S326, int _S327, float3 _S328, float _S329)
{

#line 14251
    WaterParams_0 device* _S330 = _S326+_S327;

#line 305 "water_shading.slang"
    float _S331 = mix(clamp(_S328.y, -1.0, 1.0), 0.27000001072883606, _S329 * _S329);


    return mix(mix(_S330->probeHorizon_0.xyz, _S330->probeZenith_0.xyz, float3(sqrt(max(0.0, _S331))) ), _S330->probeGround_0.xyz, float3(saturate(- _S331)) );
}


#line 308
float3 detailedReflection_0(const VertexOutput_0 thread* _S332, WaterParams_0 device* _S333, int _S334, int2 _S335, float3 _S336, float3 _S337, float3 _S338, float _S339, KernelContext_0 thread* kernelContext_17)
{

#line 308
    WaterParams_0 device* _S340 = _S333+_S334;

#line 308
    float4 _S341 = _S340->caustic_0;

#line 471
    float _S342 = _S340->caustic_0.w;

#line 471
    float _S343 = min(sqrt(_S342 * _S342 + _S339), 1.0);
    float _S344 = 1.0 - saturate(dot(_S336, _S338));


    float2 _S345 = _S336.xz;

#line 475
    float2 _S346 = _S337.xz - _S345;

    float2 _S347 = _S346 * float2((6.0 * _S342 * _S344)) ;



    float2 _S348 = normalize(kernelContext_17->push_0->row0_0.xz);
    float2 _S349 = _S345 + (_S346 * float2(0.46000000834465027)  + _S347 * float2(rsqrt(1.0 + 49.0 * dot(_S347, _S347))) );

#line 482
    float4 _S350 = _S340->viewport_0;

    float2 _S351 = float2(dot(_S349, _S348), dot(_S349, float2(- _S348.y, _S348.x))) * float2(_S340->viewport_0.w) ;

    float2 _S352 = float2(_S335);

#line 486
    float2 _S353 = _S340->viewport_0.xy;

#line 486
    float3 _S354 = filteredWaterReflection_0(_S333, _S334, _S352 + boundedReflectionOffset_0(_S352, _S353, _S351), _S344, _S343, kernelContext_17);

    if((_S340->probeHorizon_0.w) <= 0.5)
    {
        return _S354;
    }



    float2 _S355 = _S352 + _S351;
    float2 _S356 = min(_S355, _S353 - float2(1.0)  - _S355);

#line 502
    float _S357 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S356.x, _S356.y) / _S350.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_17->push_0->eye_0.xyz - _S332->world_0)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S343)));

#line 502
    float3 _S358 = oceanSkyProbe_0(_S333, _S334, reflect(- _S338, _S337), _S343);

    return mix(_S354, _S358, float3((_S357 * _S341.z)) );
}


#line 504
float waterFresnel_1(WaterParams_0 device* _S359, int _S360, float3 _S361, float3 _S362)
{

#line 504
    WaterParams_0 device* _S363 = _S359+_S360;

#line 512
    float _S364 = _S363->inScatter_0.w;
    float _S365 = 1.0 - saturate(dot(_S361, _S362));

#line 519
    return _S364 + (1.0 - _S364) * (pow(_S365, 5.0) / (1.0 + 2.59999990463256836 * _S363->caustic_0.z * _S363->caustic_0.w * _S365 * _S365));
}


#line 313
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S366 = roughness_0 * roughness_0;

    float _S367 = _S366 / max(_S366, 1.0 - (1.0 - _S366) * normalDotHalf_0 * normalDotHalf_0);
    return _S367 * _S367;
}


#line 318
float sunHighlight_1(WaterParams_0 device* _S368, int _S369, float3 _S370, float3 _S371, float3 _S372, float _S373, KernelContext_0 thread* kernelContext_18)
{

#line 527
    float3 _S374 = normalize(- kernelContext_18->push_0->light_0.xyz + _S372);

#line 533
    float _S375 = saturate(dot(_S371, _S374));


    float _S376 = 0.5 * _S373;

#line 536
    float _S377 = sqrt(0.00810000021010637 + _S376);
    float _S378 = sqrt(0.04839999973773956 + _S376);

#line 543
    return mix(pow(saturate(dot(_S370, _S374)), 120.0), (0.93999999761581421 * (boundedWaterHighlight_0(_S375, _S377) * (0.00810000021010637 / (_S377 * _S377))) + 0.05999999865889549 * (boundedWaterHighlight_0(_S375, _S378) * (0.04839999973773956 / (_S378 * _S378)))) * smoothstep(0.0, 0.05999999865889549, - kernelContext_18->push_0->light_0.y), (_S368+_S369)->caustic_0.z);
}


#line 579
float bubbleHoles_0(float2 p_0, float openness_0)
{
    float2 _S379 = floor(p_0);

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
            float2 _S380 = _S379 + float2(float(x_7), float(y_6));

            float3 _S381 = float3((hashPcg3d_0(uint3(int3(int2(_S380) + int2(int(4096)) , int(7))))) >> (uint3(8U) )) * float3(5.9604644775390625e-08) ;

            float _S382 = openness_0 * (0.34999999403953552 + 0.44999998807907104 * _S381.z);
            float _S383 = max(hole_0, 1.0 - smoothstep(0.55000001192092896 * _S382, _S382, length(p_0 - (_S380 + float2(0.15000000596046448)  + float2(0.69999998807907104)  * _S381.xy))));

#line 585
            int x_8 = x_7 + int(1);

#line 585
            hole_0 = _S383;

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
    float3 _S384 = float3(xz_1 * float2(0.89999997615814209) , seconds_1 * 0.05000000074505806);
    float2 _S385 = float2(valueNoise_0(_S384), valueNoise_0(_S384 + float3(31.0) )) - float2(0.5) ;
    float _S386 = smoothstep(0.15000000596046448, 0.85000002384185791, valueNoise_0(float3(xz_1 * float2(0.44999998807907104)  + float2(57.0) , seconds_1 * 0.03999999910593033)));

    array<float, int(2)> _S387 = { 0.2199999988079071, 0.75 };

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
        float2 _S388 = float2(0.10999999940395355, -0.07000000029802322) * float2(seconds_1) ;

#line 611
        float _S389;

#line 611
        if(i_1 == 0U)
        {

#line 611
            _S389 = 1.0;

#line 611
        }
        else
        {

#line 611
            _S389 = 0.60000002384185791;

#line 611
        }



        float lace_1 = lace_0 * mix(0.60000002384185791, 1.0 - bubbleHoles_0((xz_1 + _S385 * float2((0.80000001192092896 * _S387[i_1])) ) / float2(_S387[i_1])  + _S388 * float2(_S389)  + float2((float(i_1) * 17.29999923706054688)) , mix(0.55000001192092896, 1.14999997615814209, _S386)), 1.0 - smoothstep(0.18000000715255737, 0.40000000596046448, pixelMetres_0 / _S387[i_1]));

#line 609
        i_1 = i_1 + 1U;

#line 609
        lace_0 = lace_1;

#line 609
    }

#line 617
    return lace_0;
}


#line 111 "swash_coverage.slang"
float lacedFoam_0(float foam_2, float lace_2)
{



    return saturate(foam_2 * (0.30000001192092896 + 0.94999998807907104 * lace_2));
}


#line 116
float trailFoam_0(const VertexOutput_0 thread* _S390, WaterParams_0 device* _S391, int _S392, const WaterBed_0 thread* _S393, float _S394, float _S395)
{

#line 116
    WaterParams_0 device* _S396 = _S391+_S392;

#line 633 "water_shading.slang"
    float _S397 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S390->color_0.y));
    if(_S397 <= 0.0)
    {
        return 0.0;
    }

)cy_msl",
    R"cy_msl(

    float _S398 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S390->world_0.xz * float2(1.89999997615814209) , _S396->surface_0.y * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S395));
    float _S399 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S394 - 0.5) * 2.0);

#line 642
    float _S400;
    if(_S393->hasBed_0)
    {

#line 643
        _S400 = smoothstep(0.34999999403953552, 2.29999995231628418, _S393->column_0);

#line 643
    }
    else
    {

#line 643
        _S400 = 1.0;

#line 643
    }
    return _S396->caustic_0.z * _S397 * (0.07000000029802322 + 0.87999999523162842 * _S398 * _S399) * _S400;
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
    bool _S401;

    if(i_2 == int(1))
    {

#line 77
        _S401 = true;

#line 77
    }
    else
    {

#line 77
        _S401 = i_2 == int(5);

#line 77
    }

#line 77
    float _S402;

#line 77
    if(_S401)
    {

#line 77
        _S402 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S402 = -0.5;

#line 77
    }

#line 77
    return _S402;
}




float shoreTapZ_0(int i_3)
{

#line 83
    bool _S403;
    if(i_3 == int(0))
    {

#line 84
        _S403 = true;

#line 84
    }
    else
    {

#line 84
        _S403 = i_3 == int(3);

#line 84
    }

#line 84
    if(_S403)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S404;

    if(i_3 < int(3))
    {

#line 87
        _S404 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S404 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S404;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S405;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S405 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S405 = false;

#line 100
    }

#line 100
    if(_S405)
    {

#line 100
        _S405 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S405 = false;

#line 100
    }

#line 100
    return _S405;
}


#line 100
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S406, WaterParams_0 device* _S407, int _S408, const WaterBed_0 thread* _S409, float _S410, KernelContext_0 thread* kernelContext_19)
{

#line 553 "water_shading.slang"
    float _S411 = clamp(1.39999997615814209 / max(_S410, 0.00100000004749745), 1.0, 24.0);

#line 553
    float3 _S412 = _S409->straightBed_0;
    float _S413 = _S409->straightBed_0.y;

#line 554
    int i_4 = int(0);

#line 554
    float heightSum_0 = _S413;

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
        int2 _S414 = clampPixel_0(_S407, _S408, _S409->pixel_0 + int2(round(float2(shoreTapX_0(i_4), shoreTapZ_0(i_4)) * float2(_S411) )));



        int3 _S415 = int3(_S414, int(0));

#line 560
        float _S416 = ((kernelContext_19->water_0->refractionDepth_0).read(vec<uint,2>(((_S415)).xy), uint(((_S415)).z)).x);
        if(_S416 <= 0.0)
        {

#line 562
            i_4 = i_4 + int(1);

#line 556
            continue;
        }

#line 556
        float3 _S417 = worldAt_0(_S407, _S408, float2(_S414) + float2(0.5) , _S416);

#line 564
        float _S418 = _S417.y;

#line 564
        if(!shoreTapUsable_0(_S418, _S413, length(_S417.xz - _S412.xz)))
        {

#line 565
            i_4 = i_4 + int(1);

#line 556
            continue;
        }

#line 567
        float weight_1 = weight_0 + 1.0;

#line 567
        heightSum_0 = heightSum_0 + _S418;

#line 567
        weight_0 = weight_1;

#line 556
        i_4 = i_4 + int(1);

#line 556
    }

#line 572
    float _S419 = max(_S406->world_0.y - heightSum_0 / weight_0, 0.0);

    return mix(_S419, max(_S419, length(_S412.xz - _S406->world_0.xz)), _S409->wall_0);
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

)cy_msl",
    R"cy_msl(#line 27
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
    float _S420 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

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
        source_0 = _S420;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_3);
}


#line 56
WaterFoam_0 waterFoam_1(const VertexOutput_0 thread* _S421, WaterParams_0 device* _S422, int _S423, const WaterBed_0 thread* _S424, float _S425, KernelContext_0 thread* kernelContext_20)
{

#line 56
    WaterParams_0 device* _S426 = _S422+_S423;

#line 652 "water_shading.slang"
    thread WaterFoam_0 result_7;

#line 652
    float _S427 = _S424->column_0;
    (&result_7)->filmColumn_0 = _S424->column_0;
    float open_1 = saturate((_S421->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 672
    float open_2 = saturate(open_1 + max(_S425 - 0.11999999731779099, 0.0) * smoothstep(0.01999999955296516, 0.20000000298023224, open_1 + _S425));

#line 672
    float3 _S428 = _S421->world_0;
    float2 _S429 = _S421->world_0.xz;

#line 673
    float2 _S430 = _S429 + _S426->opticalDetail_0.yz;

#line 673
    float4 _S431 = _S426->surface_0;
    float _S432 = _S426->surface_0.y;

#line 674
    float _S433 = foamBreakup_0(_S430 * float2(1.70000004768371582)  + float2(2.0) , _S432);
    float _S434 = max(length(dfdx(_S429)), length(dfdy(_S429)));


    float _S435 = _S421->color_0.z;

#line 678
    float _S436 = saturate(_S435 - 1.0);

#line 678
    bool _S437;

    if(open_2 > 0.05999999865889549)
    {

#line 680
        _S437 = true;

#line 680
    }
    else
    {

#line 680
        _S437 = _S436 > 0.0;

#line 680
    }

#line 680
    if(_S437)
    {

#line 680
        _S437 = true;

#line 680
    }
    else
    {

#line 680
        if(_S424->hasBed_0)
        {

#line 680
            _S437 = _S427 < (2.0 * _S426->extinction_0.w);

#line 680
        }
        else
        {

#line 680
            _S437 = false;

#line 680
        }

#line 680
    }

#line 680
    bool _S438;

    if(_S437)
    {

#line 682
        _S438 = (_S426->sea_0.z) < 4.0;

#line 682
    }
    else
    {

#line 682
        _S438 = false;

#line 682
    }

#line 682
    float shore_1;
    if(_S438)
    {

#line 683
        shore_1 = foamLace_0(_S430, _S432, _S434);

#line 683
    }
    else
    {

#line 684
        if(_S437)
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

    float _S439 = lacedFoam_0(smoothstep(0.05999999865889549, 0.43999999761581421, open_2) * (0.55000001192092896 + 0.44999998807907104 * _S433), shore_1);

#line 685
    float _S440 = trailFoam_0(_S421, _S422, _S423, _S424, _S433, _S434);

    float _S441 = _S426->caustic_0.z;

    float _S442 = max(mix(open_2, _S439, _S441), mix(_S436, lacedFoam_0(_S436 * (0.69999998807907104 + 0.30000001192092896 * _S433), shore_1), _S441));

#line 689
    bool _S443 = _S424->hasBed_0;

    if(_S424->hasBed_0)
    {

#line 691
        _S437 = _S427 < (2.0 * _S426->extinction_0.w);

#line 691
    }
    else
    {

#line 691
        _S437 = false;

#line 691
    }

#line 691
    float _S444;
    if(_S437)
    {

#line 692
        float _S445 = smoothedShoreColumn_0(_S421, _S422, _S423, _S424, _S434, kernelContext_20);

#line 692
        _S444 = _S445;

#line 692
    }
    else
    {

#line 692
        _S444 = _S427;

#line 692
    }

    (&result_7)->filmColumn_0 = _S444;
    if(_S443)
    {

#line 695
        _S437 = _S444 < (_S426->extinction_0.w);

#line 695
    }
    else
    {

#line 695
        _S437 = false;

#line 695
    }

#line 695
    if(_S437)
    {
        float _S446 = _S444 / _S426->extinction_0.w;
        float _S447 = smoothstep(0.00999999977648258, 0.2199999988079071, _S428.y - _S431.x);



        float _S448 = mix(0.5, (_S433 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S434));
        (&result_7)->filmColumn_0 = shoreFilm_0(_S444, _S448);

#line 703
        shore_1 = mix((1.0 - _S446) * _S433, lacedFoam_0(shoreFoam_0(_S446, _S447, _S448, _S435), shore_1), _S441);

)cy_msl",
    R"cy_msl(#line 695
    }
    else
    {

#line 695
        shore_1 = 0.0;

#line 695
    }

#line 707
    float _S449 = max(shore_1, _S442);

#line 707
    (&result_7)->base_0 = _S449;
    (&result_7)->total_0 = max(_S449, _S440);
    return result_7;
}


#line 11 "swash_coverage.slang"
float swashCoverage_0(float column_2, float foam_3)
{


    float t_0 = saturate(column_2 * 5.0);

    float film_0 = t_0 * t_0 * (3.0 - 2.0 * t_0);
    float _S450 = (1.0 - film_0) * foam_3;

#line 18
    float _S451;

#line 18
    if(t_0 < 0.10000000149011612)
    {

#line 18
        _S451 = t_0 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S451 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S450 * _S451;
}


#line 169 "water.slang"
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_21)
{

#line 169
    WaterParams_0 device* _S452 = kernelContext_21->water_0->params_0;

#line 174
    float3 normal_4 = normalize(input_1->normal_0);

#line 174
    float3 _S453 = input_1->world_0;
    float3 _S454 = normalize(kernelContext_21->push_0->eye_0.xyz - input_1->world_0);

#line 175
    float3 normal_5;
    if((dot(normal_4, _S454)) < 0.0)
    {

#line 176
        normal_5 = - normal_4;

#line 176
    }
    else
    {

#line 176
        normal_5 = normal_4;

#line 176
    }

#line 182
    thread SurfaceDetail_0 detail_1;
    (&detail_1)->normal_1 = normal_5;
    (&detail_1)->folding_0 = 0.0;
    (&detail_1)->unresolvedSlope_0 = 0.0;

#line 185
    SurfaceDetail_0 _S455 = detailSurface_0(_S452, int(0), normal_5, _S453.xz, kernelContext_21);


    detail_1 = _S455;

    float3 _S456 = (&detail_1)->normal_1;
    float3 _S457 = kernelContext_21->push_0->sun_0.xyz;

#line 191
    float _S458 = sunThroughClouds_0(_S453, kernelContext_21);

#line 191
    float3 _S459 = _S457 * float3(_S458) ;
    float _S460 = saturate(dot(normal_5, - kernelContext_21->push_0->light_0.xyz));


    float3 _S461 = kernelContext_21->push_0->ambient_0.xyz + _S459 * float3(saturate(- kernelContext_21->push_0->light_0.y)) ;

#line 195
    WaterBed_0 _S462 = findWaterBed_1(input_1, _S452, int(0), normal_5, (&detail_1)->normal_1, kernelContext_21);

#line 195
    thread WaterBed_0 _S463 = _S462;

#line 195
    float3 _S464 = refractedRadiance_1(input_1, _S452, int(0), table_words_1, &_S463, _S459, _S461, kernelContext_21);

#line 195
    float3 _S465 = crestTransmission_0(input_1, _S452, int(0), _S456, _S454, _S459, kernelContext_21);

#line 202
    float3 refracted_0 = _S464 + _S465;

#line 202
    float3 _S466 = detailedReflection_0(input_1, _S452, int(0), _S462.pixel_0, normal_5, _S456, _S454, (&detail_1)->unresolvedSlope_0, kernelContext_21);

#line 202
    float _S467 = waterFresnel_1(_S452, int(0), _S456, _S454);

#line 202
    float _S468 = sunHighlight_1(_S452, int(0), normal_5, _S456, _S454, (&detail_1)->unresolvedSlope_0, kernelContext_21);

#line 220
    float3 _S469 = _S459 * float3(_S468)  * float3(kernelContext_21->push_0->sun_0.w) ;

#line 220
    thread WaterBed_0 _S470 = _S462;

#line 220
    WaterFoam_0 _S471 = waterFoam_1(input_1, _S452, int(0), &_S470, (&detail_1)->folding_0, kernelContext_21);

#line 220
    bool _S472;

#line 227
    if(_S462.hasBed_0)
    {

#line 227
        _S472 = (_S454.y) > 0.0;

#line 227
    }
    else
    {

#line 227
        _S472 = false;

#line 227
    }

#line 227
    float coverage_0;

#line 227
    if(_S472)
    {

#line 227
        coverage_0 = swashCoverage_0(_S471.filmColumn_0, saturate(_S471.total_0));

#line 227
    }
    else
    {

#line 227
        coverage_0 = 1.0;

#line 227
    }

#line 227
    thread WaterFoam_0 _S473 = _S471;

#line 227
    float3 _S474 = foamRadiance_1(&_S473, _S459, _S460, kernelContext_21);

#line 227
    float3 _S475 = tonemap_0(mix(mix(refracted_0, _S466, float3(_S467) ) + _S469, _S474, float3(_S471.total_0) ), kernelContext_21);

#line 239
    return float4(_S475, coverage_0);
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
    float _S476 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S476) / _S476, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_10, uint y_7, uint which_0)
{

    uint width_0 = uint(shape_1.x);


    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_7 * width_0 + x_10) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S477 = shape_2.x;
    float _S478 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S477 - 1.0, _S478 - 1.0));
    float _S479 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S479);
    float _S480 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S480);
    uint _S481 = min(x0_0 + 1U, uint(_S477) - 1U);
    uint _S482 = min(y0_0 + 1U, uint(_S478) - 1U);



    float3 _S483 = float3((_S479 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S481, y0_0, which_1), _S483), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S482, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S481, _S482, which_1), _S483), float3((_S480 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_2)
{
    thread CyAerialPerspective_0 result_8;
    float3 _S484 = float3(1.0) ;

#line 102
    (&result_8)->transmittance_0 = _S484;
    float3 _S485 = float3(0.0) ;

#line 103
    (&result_8)->inScattering_0 = _S485;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_1 = dot(offset_2, forward_0.xyz);

#line 110
    bool _S486;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S486 = true;

#line 111
    }
    else
    {

#line 111
        _S486 = depth_1 <= 0.0;

#line 111
    }

#line 111
    if(_S486)
    {
        return result_8;
    }



)cy_msl",
    R"cy_msl(    float2 texel_1 = float2((dot(offset_2, right_0.xyz) / (depth_1 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_2, up_0.xyz) / (depth_1 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S487 = shape_3.z;

#line 122
    uint last_0 = uint(_S487) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S488 = saturate(depth_1 / max(first_0, 9.99999997475242708e-07));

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
        float _S489 = planes_1.x;


        uint _S490 = min(uint(max(pow(saturate((depth_1 - _S489) / max(planes_1.y - _S489, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S487 - 1.0, 0.0)), last_0);

#line 133
        float3 _S491 = cyAerialPlane_0(table_words_4, shape_3, _S490, texel_1, 0U);

#line 133
        float3 _S492 = cyAerialPlane_0(table_words_4, shape_3, _S490, texel_1, 1U);


        uint _S493 = _S490 + 1U;

#line 136
        uint _S494 = min(_S493, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S490));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S493));
        if(_S490 == last_0)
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
        farSlice_0 = _S494;

#line 139
        nearT_0 = _S491;

#line 139
        nearS_0 = _S492;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S484;

#line 128
        fraction_0 = _S488;

#line 128
        nearS_0 = _S485;

#line 128
    }

#line 128
    float3 _S495 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S496 = float3(fraction_0) ;

#line 143
    (&result_8)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S496);
    (&result_8)->inScattering_0 = mix(nearS_0, _S495, _S496);
    return result_8;
}


#line 52 "water_shading.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_1, KernelContext_0 thread* kernelContext_22)
{

#line 52
    CyAerialPerspective_0 _S497 = cyAerialPerspectiveAt_0(table_words_5, bed_1 - kernelContext_22->push_0->eye_0.xyz);


    return max(stored_0 - _S497.inScattering_0, float3(0.0) ) / max(_S497.transmittance_0, float3(0.00009999999747379) );
}


#line 55
float3 refractedRadiance_2(const VertexOutput_0 thread* _S498, WaterParams_0 device* _S499, int _S500, float4 device* _S501, const WaterBed_0 thread* _S502, float3 _S503, float3 _S504, KernelContext_0 thread* kernelContext_23)
{

#line 55
    WaterParams_0 device* _S505 = _S499+_S500;

#line 443
    float3 _S506 = exp(- _S505->extinction_0.xyz * float3(_S502->path_0) );
    int3 _S507 = int3(_S502->bentPixel_0, int(0));

#line 444
    float3 _S508 = untonemap_0(((kernelContext_23->water_0->refraction_0).read(vec<uint,2>(((_S507)).xy), uint(((_S507)).z))).xyz, kernelContext_23);

#line 444
    float3 bedRadiance_2;
    if((_S502->bentDepth_0) > 0.0)
    {

#line 445
        float3 _S509 = bedBeforeAir_0(_S501, _S508, _S502->bed_0, kernelContext_23);

#line 457
        if((_S505->surface_0.z) > 0.0)
        {

#line 457
            float _S510 = causticGain_0(_S499, _S500, _S502, _S503, kernelContext_23);

#line 457
            bedRadiance_2 = _S509 * float3(_S510) ;

#line 457
        }
        else
        {

#line 457
            bedRadiance_2 = _S509;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_2 = _S508;

#line 445
    }

#line 462
    return bedRadiance_2 * _S506 + (float3(1.0)  - _S506) * _S505->inScatter_0.xyz * _S504;
}


#line 60
float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_1, float3 reflected_0, float fresnel_0, float3 glitter_0, float3 foamRadiance_2, float foam_4, KernelContext_0 thread* kernelContext_24)
{
    CyAerialPerspective_0 _S511 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_24->push_0->eye_0.xyz);

#line 62
    float3 _S512 = float3((1.0 - fresnel_0)) ;

#line 69
    return mix(float3(fresnel_0)  * reflected_0 + (_S512 * refracted_1 + glitter_0) * _S511.transmittance_0 + _S512 * _S511.inScattering_0, foamRadiance_2 * _S511.transmittance_0 + _S511.inScattering_0, float3(foam_4) );
}


#line 169 "water.slang"
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_25)
{

#line 169
    WaterParams_0 device* _S513 = kernelContext_25->water_0->params_0;

#line 169
    WaterParams_0 device* _S514 = kernelContext_25->water_0->params_0+int(0);

#line 174
    float3 normal_6 = normalize(input_2->normal_0);

#line 174
    float3 _S515 = input_2->world_0;
    float3 _S516 = normalize(kernelContext_25->push_0->eye_0.xyz - input_2->world_0);

#line 175
    float3 normal_7;
    if((dot(normal_6, _S516)) < 0.0)
    {

#line 176
        normal_7 = - normal_6;

#line 176
    }
    else
    {

#line 176
        normal_7 = normal_6;

#line 176
    }

#line 182
    thread SurfaceDetail_0 detail_2;
    (&detail_2)->normal_1 = normal_7;
    (&detail_2)->folding_0 = 0.0;
    (&detail_2)->unresolvedSlope_0 = 0.0;

#line 190
    float3 _S517 = (&detail_2)->normal_1;
    float3 _S518 = kernelContext_25->push_0->sun_0.xyz;

#line 191
    float _S519 = sunThroughClouds_0(_S515, kernelContext_25);

#line 191
    float3 _S520 = _S518 * float3(_S519) ;
    float _S521 = saturate(dot(normal_7, - kernelContext_25->push_0->light_0.xyz));


    float3 _S522 = kernelContext_25->push_0->ambient_0.xyz + _S520 * float3(saturate(- kernelContext_25->push_0->light_0.y)) ;

#line 195
    WaterBed_0 _S523 = findWaterBed_0(input_2, _S513, int(0), normal_7, (&detail_2)->normal_1, kernelContext_25);

#line 195
    thread WaterBed_0 _S524 = _S523;

#line 195
    float3 _S525 = refractedRadiance_2(input_2, _S513, int(0), table_words_7, &_S524, _S520, _S522, kernelContext_25);

#line 195
    int2 _S526 = clampPixel_0(_S513, int(0), _S523.pixel_0 + int2(round(normal_7.xz * float2(_S514->viewport_0.w) )));

#line 216
    int3 _S527 = int3(_S526, int(0));

#line 216
    float3 _S528 = untonemap_0(((kernelContext_25->water_0->reflection_0).read(vec<uint,2>(((_S527)).xy), uint(((_S527)).z))).xyz, kernelContext_25);

#line 216
    float _S529 = waterFresnel_0(_S513, int(0), _S517, _S516);

#line 216
    float _S530 = sunHighlight_0(_S513, int(0), normal_7, _S517, _S516, (&detail_2)->unresolvedSlope_0, kernelContext_25);



    float3 _S531 = _S520 * float3(_S530)  * float3(kernelContext_25->push_0->sun_0.w) ;

#line 220
    thread WaterBed_0 _S532 = _S523;

#line 220
    WaterFoam_0 _S533 = waterFoam_0(input_2, _S513, int(0), &_S532, (&detail_2)->folding_0);

#line 220
    thread WaterFoam_0 _S534 = _S533;

#line 220
    float3 _S535 = foamRadiance_0(&_S534, _S520, _S521, kernelContext_25);

#line 220
    float3 _S536 = seenThroughAir_0(table_words_7, _S515, _S525, _S528, _S529, _S531, _S535, _S533.total_0, kernelContext_25);

#line 220
    float3 _S537 = tonemap_0(_S536, kernelContext_25);

#line 234
    return float4(_S537, 1.0);
}


#line 234
float3 refractedRadiance_3(const VertexOutput_0 thread* _S538, WaterParams_0 device* _S539, int _S540, float4 device* _S541, const WaterBed_0 thread* _S542, float3 _S543, float3 _S544, KernelContext_0 thread* kernelContext_26)
{

#line 234
    WaterParams_0 device* _S545 = _S539+_S540;

)cy_msl",
    R"cy_msl(#line 234
    float _S546 = _S542->shallow_0;

#line 437 "water_shading.slang"
    bool _S547 = (_S542->shallow_0) > 0.0;

#line 437
    float3 bedRadiance_3;



    if(_S547)
    {

#line 441
        bedRadiance_3 = _S545->extinction_0.xyz * (float3(1.0)  - float3(_S546)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 441
    }
    else
    {

#line 441
        bedRadiance_3 = _S545->extinction_0.xyz;

#line 441
    }

    float3 _S548 = exp(- bedRadiance_3 * float3(_S542->path_0) );
    int3 _S549 = int3(_S542->bentPixel_0, int(0));

#line 444
    float3 _S550 = untonemap_0(((kernelContext_26->water_0->refraction_0).read(vec<uint,2>(((_S549)).xy), uint(((_S549)).z))).xyz, kernelContext_26);
    if((_S542->bentDepth_0) > 0.0)
    {
        if(_S547)
        {

#line 447
            float3 _S551 = shallowBedFilter_0(_S539, _S540, float2(_S542->pixel_0) + _S542->bend_0, _S538->clip_0.z, _S542->bed_0.y, _S542->footprint_0, _S550, kernelContext_26);

#line 447
            bedRadiance_3 = mix(_S550, _S551, float3(_S546) );

#line 447
        }
        else
        {

#line 447
            bedRadiance_3 = _S550;

#line 447
        }

#line 447
        float3 _S552 = bedBeforeAir_0(_S541, bedRadiance_3, _S542->bed_0, kernelContext_26);

#line 457
        if((_S545->surface_0.z) > 0.0)
        {

#line 457
            float _S553 = causticGain_1(_S539, _S540, _S542, _S543, kernelContext_26);

#line 457
            bedRadiance_3 = _S552 * float3(_S553) ;

#line 457
        }
        else
        {

#line 457
            bedRadiance_3 = _S552;

#line 457
        }

#line 445
    }
    else
    {

#line 445
        bedRadiance_3 = _S550;

#line 445
    }

#line 462
    return bedRadiance_3 * _S548 + (float3(1.0)  - _S548) * _S545->inScatter_0.xyz * _S544;
}


#line 169 "water.slang"
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_27)
{

#line 169
    WaterParams_0 device* _S554 = kernelContext_27->water_0->params_0;

#line 174
    float3 normal_8 = normalize(input_3->normal_0);

#line 174
    float3 _S555 = input_3->world_0;
    float3 _S556 = normalize(kernelContext_27->push_0->eye_0.xyz - input_3->world_0);

#line 175
    float3 normal_9;
    if((dot(normal_8, _S556)) < 0.0)
    {

#line 176
        normal_9 = - normal_8;

#line 176
    }
    else
    {

#line 176
        normal_9 = normal_8;

#line 176
    }

#line 182
    thread SurfaceDetail_0 detail_3;
    (&detail_3)->normal_1 = normal_9;
    (&detail_3)->folding_0 = 0.0;
    (&detail_3)->unresolvedSlope_0 = 0.0;

#line 185
    SurfaceDetail_0 _S557 = detailSurface_0(_S554, int(0), normal_9, _S555.xz, kernelContext_27);


    detail_3 = _S557;

    float3 _S558 = (&detail_3)->normal_1;
    float3 _S559 = kernelContext_27->push_0->sun_0.xyz;

#line 191
    float _S560 = sunThroughClouds_0(_S555, kernelContext_27);

#line 191
    float3 _S561 = _S559 * float3(_S560) ;
    float _S562 = saturate(dot(normal_9, - kernelContext_27->push_0->light_0.xyz));


    float3 _S563 = kernelContext_27->push_0->ambient_0.xyz + _S561 * float3(saturate(- kernelContext_27->push_0->light_0.y)) ;

#line 195
    WaterBed_0 _S564 = findWaterBed_1(input_3, _S554, int(0), normal_9, (&detail_3)->normal_1, kernelContext_27);

#line 195
    thread WaterBed_0 _S565 = _S564;

#line 195
    float3 _S566 = refractedRadiance_3(input_3, _S554, int(0), table_words_8, &_S565, _S561, _S563, kernelContext_27);

#line 195
    float3 _S567 = crestTransmission_0(input_3, _S554, int(0), _S558, _S556, _S561, kernelContext_27);

#line 202
    float3 refracted_2 = _S566 + _S567;

#line 202
    float3 _S568 = detailedReflection_0(input_3, _S554, int(0), _S564.pixel_0, normal_9, _S558, _S556, (&detail_3)->unresolvedSlope_0, kernelContext_27);

#line 202
    float _S569 = waterFresnel_1(_S554, int(0), _S558, _S556);

#line 202
    float _S570 = sunHighlight_1(_S554, int(0), normal_9, _S558, _S556, (&detail_3)->unresolvedSlope_0, kernelContext_27);

#line 220
    float3 _S571 = _S561 * float3(_S570)  * float3(kernelContext_27->push_0->sun_0.w) ;

#line 220
    thread WaterBed_0 _S572 = _S564;

#line 220
    WaterFoam_0 _S573 = waterFoam_1(input_3, _S554, int(0), &_S572, (&detail_3)->folding_0, kernelContext_27);

#line 220
    bool _S574;

#line 227
    if(_S564.hasBed_0)
    {

#line 227
        _S574 = (_S556.y) > 0.0;

#line 227
    }
    else
    {

#line 227
        _S574 = false;

#line 227
    }

#line 227
    float coverage_1;

#line 227
    if(_S574)
    {

#line 227
        coverage_1 = swashCoverage_0(_S573.filmColumn_0, saturate(_S573.total_0));

#line 227
    }
    else
    {

#line 227
        coverage_1 = 1.0;

#line 227
    }

#line 227
    thread WaterFoam_0 _S575 = _S573;

#line 227
    float3 _S576 = foamRadiance_1(&_S575, _S561, _S562, kernelContext_27);

#line 227
    float3 _S577 = seenThroughAir_0(table_words_8, _S555, refracted_2, _S568, _S569, _S571, _S576, _S573.total_0, kernelContext_27);

#line 227
    float3 _S578 = tonemap_0(_S577, kernelContext_27);

#line 234
    return float4(_S578, coverage_1);
}


#line 28 "../../../src/rendering/shaders/cy/underwater.slang"
float3 cyThroughWater_0(float3 source_1, float3 extinction_1, float3 background_0, float metres_0)
{
    float3 _S579 = exp(- max(extinction_1, float3(0.0) ) * float3(max(metres_0, 0.0)) );
    return background_0 * _S579 + (float3(1.0)  - _S579) * source_1;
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
int2 submergedLookup_0(WaterParams_0 device* _S580, int _S581, float3 _S582, int2 _S583, KernelContext_0 thread* kernelContext_28)
{

#line 60
    WaterParams_0 device* _S584 = _S580+_S581;

#line 244 "water.slang"
    float4 _S585 = float4(_S582, 1.0);
    float _S586 = dot(kernelContext_28->push_0->row3_0, _S585);
    if(_S586 <= 0.00100000004749745)
    {

#line 247
        return _S583;
    }
    float2 _S587 = float2(dot(kernelContext_28->push_0->row0_0, _S585), dot(kernelContext_28->push_0->row1_0, _S585)) / float2(_S586)  * float2(0.5, -0.5) + float2(0.5) ;

#line 249
    bool _S588;
    if(any(_S587 < (float2(0.0) )))
    {

#line 250
        _S588 = true;

)cy_msl",
    R"cy_msl(#line 250
    }
    else
    {

#line 250
        _S588 = any(_S587 >= (float2(1.0) ));

#line 250
    }

#line 250
    if(_S588)
    {

#line 251
        return _S583;
    }

#line 251
    int2 _S589 = clampPixel_0(_S580, _S581, int2(_S587 * _S584->viewport_0.xy));
    return _S589;
}


#line 252
float4 shadeSubmergedSurface_0(const VertexOutput_0 thread* _S590, WaterParams_0 device* _S591, int _S592, KernelContext_0 thread* kernelContext_29)
{

#line 252
    WaterParams_0 device* _S593 = _S591+_S592;

#line 252
    float3 _S594 = _S590->world_0;

#line 258
    float3 _S595 = normalize(_S590->world_0 - kernelContext_29->push_0->eye_0.xyz);
    float3 normal_11 = normalize(_S590->normal_0);

#line 259
    float3 normal_12;
    if((dot(normal_11, _S595)) > 0.0)
    {

#line 260
        normal_12 = - normal_11;

#line 260
    }
    else
    {

#line 260
        normal_12 = normal_11;

#line 260
    }

    float _S596 = saturate(- dot(normal_12, _S595));

#line 262
    float4 _S597 = _S593->dive_0;
    float _S598 = _S593->dive_0.w;
    float _S599 = 1.0 - _S598 * _S598 * (1.0 - _S596 * _S596);
    int2 _S600 = int2(_S590->clip_0.xy);
    float _S601 = length(_S594 - kernelContext_29->push_0->eye_0.xyz);
    float _S602 = max(12.0, _S601 * 2.0);
    float3 _S603 = kernelContext_29->push_0->sun_0.xyz;

#line 268
    float _S604 = sunThroughClouds_0(_S594, kernelContext_29);
    float3 _S605 = _S593->inScatter_0.xyz * (kernelContext_29->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (_S603 * float3(_S604)  * float3(saturate(- kernelContext_29->push_0->light_0.y)) )) * float3(_S597.z) ;

#line 269
    float3 _S606 = float3(_S602) ;

#line 269
    int2 _S607 = submergedLookup_0(_S591, _S592, _S594 + reflect(_S595, normal_12) * _S606, _S600, kernelContext_29);



    int3 _S608 = int3(_S607, int(0));

#line 273
    float _S609 = ((kernelContext_29->water_0->refractionDepth_0).read(vec<uint,2>(((_S608)).xy), uint(((_S608)).z)).x);

#line 273
    float3 reflected_1;

    if(_S609 > 0.0)
    {

#line 275
        float3 _S610 = worldAt_0(_S591, _S592, float2(_S607) + float2(0.5) , _S609);


        if((_S610.y) < (_S594.y))
        {

#line 278
            float3 _S611 = untonemap_0(((kernelContext_29->water_0->refraction_0).read(vec<uint,2>(((_S608)).xy), uint(((_S608)).z))).xyz, kernelContext_29);

#line 278
            reflected_1 = cyThroughWater_0(_S605, _S593->extinction_0.xyz, _S611, length(_S610 - _S594));

#line 278
        }
        else
        {

#line 278
            reflected_1 = _S605;

#line 278
        }

#line 275
    }
    else
    {

#line 275
        reflected_1 = _S605;

#line 275
    }

#line 275
    float3 background_1;

#line 286
    if(_S599 > 0.0)
    {
        float _S612 = sqrt(_S599);
        float _S613 = _S598 * _S596;

#line 289
        float _S614 = _S613 - _S612;

#line 289
        int2 _S615 = submergedLookup_0(_S591, _S592, _S594 + (float3(_S598)  * _S595 + float3(_S614)  * normal_12) * _S606, _S600, kernelContext_29);

        int3 _S616 = int3(_S615, int(0));

#line 291
        float3 _S617 = untonemap_0(((kernelContext_29->water_0->reflection_0).read(vec<uint,2>(((_S616)).xy), uint(((_S616)).z))).xyz, kernelContext_29);
        float _S618 = _S614 / max(_S613 + _S612, 0.00000999999974738);
        float _S619 = _S598 * _S612;

#line 293
        float _S620 = (_S596 - _S619) / max(_S596 + _S619, 0.00000999999974738);

#line 293
        background_1 = mix(_S617, reflected_1, float3(saturate(0.5 * (_S618 * _S618 + _S620 * _S620))) );

#line 286
    }
    else
    {

#line 286
        background_1 = reflected_1;

#line 286
    }

#line 286
    float3 _S621 = tonemap_0(mix(background_1, cyThroughWater_0(_S605, _S593->extinction_0.xyz, background_1, _S601), float3(smoothstep(0.0, 1.0, _S597.x)) ), kernelContext_29);

#line 301
    return float4(_S621, 1.0);
}


[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S622 [[stage_in]], float4 clip_1 [[position]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 305
    thread KernelContext_0 kernelContext_30;

#line 305
    (&kernelContext_30)->water_0 = water_1;

#line 305
    (&kernelContext_30)->push_0 = push_1;

#line 305
    (&kernelContext_30)->cloudShadow_0 = cloudShadow_1;

#line 305
    WaterParams_0 device* _S623 = water_1->params_0;

#line 305
    bool _S624;


    if(((water_1->params_0+int(0))->dive_0.y) > 0.0)
    {

#line 308
        _S624 = (_S622.world_3.y) >= ((&kernelContext_30)->push_0->eye_0.y);

#line 308
    }
    else
    {

#line 308
        _S624 = false;

#line 308
    }

#line 308
    if(_S624)
    {

#line 308
        thread VertexOutput_0 _S625;

#line 308
        (&_S625)->clip_0 = clip_1;

#line 308
        (&_S625)->world_0 = _S622.world_3;

#line 308
        (&_S625)->normal_0 = _S622.normal_10;

#line 308
        (&_S625)->color_0 = _S622.color_1;

#line 308
        float4 _S626 = shadeSubmergedSurface_0(&_S625, _S623, int(0), &kernelContext_30);

#line 308
        pixelOutput_0 _S627 = { _S626 };
        return _S627;
    }

#line 309
    float4 device* table_words_10 = (&kernelContext_30)->cloudShadow_0->aerial_0;



    bool _S628 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 313
    float4 _S629;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S628)
        {

#line 316
            thread VertexOutput_0 _S630;

#line 316
            (&_S630)->clip_0 = clip_1;

#line 316
            (&_S630)->world_0 = _S622.world_3;

#line 316
            (&_S630)->normal_0 = _S622.normal_10;

#line 316
            (&_S630)->color_0 = _S622.color_1;

#line 316
            float4 _S631 = shadeWater_3(&_S630, table_words_10, &kernelContext_30);

#line 316
            _S629 = _S631;

#line 316
        }
        else
        {

#line 316
            thread VertexOutput_0 _S632;

#line 316
            (&_S632)->clip_0 = clip_1;

#line 316
            (&_S632)->world_0 = _S622.world_3;

#line 316
            (&_S632)->normal_0 = _S622.normal_10;

#line 316
            (&_S632)->color_0 = _S622.color_1;

#line 316
            float4 _S633 = shadeWater_2(&_S632, table_words_10, &kernelContext_30);

#line 316
            _S629 = _S633;

)cy_msl",
    R"cy_msl(#line 316
        }

#line 316
        pixelOutput_0 _S634 = { _S629 };

#line 316
        return _S634;
    }
    if(_S628)
    {

#line 318
        thread VertexOutput_0 _S635;

#line 318
        (&_S635)->clip_0 = clip_1;

#line 318
        (&_S635)->world_0 = _S622.world_3;

#line 318
        (&_S635)->normal_0 = _S622.normal_10;

#line 318
        (&_S635)->color_0 = _S622.color_1;

#line 318
        float4 _S636 = shadeWater_1(&_S635, table_words_10, &kernelContext_30);

#line 318
        _S629 = _S636;

#line 318
    }
    else
    {

#line 318
        thread VertexOutput_0 _S637;

#line 318
        (&_S637)->clip_0 = clip_1;

#line 318
        (&_S637)->world_0 = _S622.world_3;

#line 318
        (&_S637)->normal_0 = _S622.normal_10;

#line 318
        (&_S637)->color_0 = _S622.color_1;

#line 318
        float4 _S638 = shadeWater_0(&_S637, table_words_10, &kernelContext_30);

#line 318
        _S629 = _S638;

#line 318
    }

#line 318
    pixelOutput_0 _S639 = { _S629 };

#line 318
    return _S639;
}

)cy_msl");

}  // namespace cy::sample::world
