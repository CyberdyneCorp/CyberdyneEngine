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

/// water_vertex.metal, 1561 bytes.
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


#line 105 "water.slang"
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


#line 195
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_2;
    float3 color_2;
};


#line 195
[[vertex]] waterVertex_Result_0 waterVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 206
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_2 = _S1.normal_1;
    (&output_0)->color_2 = _S1.color_1;

#line 212
    thread waterVertex_Result_0 _S3;

#line 212
    (&_S3)->clip_0 = output_0.clip_1;

#line 212
    (&_S3)->world_0 = output_0.world_1;

#line 212
    (&_S3)->normal_0 = output_0.normal_2;

#line 212
    (&_S3)->color_0 = output_0.color_2;

#line 212
    return _S3;
}

)cy_msl";

/// water_fragment.metal, 97992 bytes.
inline const auto kWaterFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 748 "water.slang"
struct WaterFoam_0
{
    float base_0;
    float total_0;
    float filmColumn_0;
};


#line 123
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
    array<float4, int(7)> ripples_0;
    float4 dive_0;
};


#line 972
struct WaterSurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> reflection_0;
    WaterParams_0 device* params_0;
};


#line 105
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


#line 829 "water.slang"
float3 foamRadiance_0(const WaterFoam_0 thread* foam_0, float3 direct_0, float lambert_0, KernelContext_0 thread* kernelContext_0)
{

#line 839
    return float3(0.89999997615814209)  * (kernelContext_0->push_0->ambient_0.xyz + direct_0 * float3(lambert_0) );
}


#line 829
float3 foamRadiance_1(const WaterFoam_0 thread* foam_1, float3 direct_1, float lambert_1, KernelContext_0 thread* kernelContext_1)
{
    float3 radiance_0 = float3(0.89999997615814209)  * (kernelContext_1->push_0->ambient_0.xyz + direct_1 * float3(lambert_1) );

#line 839
    return mix(radiance_0, mix(radiance_0, float3(dot(radiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((foam_1->total_0 - foam_1->base_0) / max(foam_1->total_0, 0.00009999999747379))) );
}


#line 195
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_0;
    float3 normal_0;
    float3 color_0;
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

#line 283
    uint low_0 = 0U;

#line 283
    uint high_0 = header_1->entries_0;


    for(;;)
    {

)cy_msl",
    R"cy_msl(#line 286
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


#line 177
uint cyFieldEncodingStride_0(uint encoding_1)
{
    if(encoding_1 == 0U)
    {
        return 4U;
    }

#line 181
    bool _S13;

)cy_msl",
    R"cy_msl(    if(encoding_1 == 2U)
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


#line 338
float cyFieldVerticalWeight_0(uint taps_0, uint dy_0, float fy_1)
{
    if(taps_0 == 1U)
    {
        return 1.0;
    }

#line 342
    float _S24;

)cy_msl",
    R"cy_msl(    if(dy_0 == 0U)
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

#line 514
                }
                else
                {

#line 514
                    float _S43;



)cy_msl",
    R"cy_msl(                    if(rule_1 == 3U)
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


#line 240 "water.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_2)
{
    float4 placement_1 = kernelContext_2->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 245
    float _S53 = cyCloudShadowAtImage_0(kernelContext_2->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S53;
}


#line 459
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

#line 277 "water.slang"
    float4 _S59 = float4(_S56.x * 2.0 / _S58->viewport_0.x - 1.0, 1.0 - _S56.y * 2.0 / _S58->viewport_0.y, _S57, 1.0);



    return float3(dot(_S58->inverse0_0, _S59), dot(_S58->inverse1_0, _S59), dot(_S58->inverse2_0, _S59)) / float3(dot(_S58->inverse3_0, _S59)) ;
}


#line 9043 "hlsl.meta.slang"
int2 clampPixel_0(WaterParams_0 device* _S60, int _S61, int2 _S62)
{

#line 286 "water.slang"
    return clamp(_S62, int2(int(0), int(0)), int2((_S60+_S61)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 286
WaterBed_0 findWaterBed_0(const VertexOutput_0 thread* _S63, WaterParams_0 device* _S64, int _S65, float3 _S66, float3 _S67, KernelContext_0 thread* kernelContext_3)
{

#line 286
    WaterParams_0 device* _S68 = _S64+_S65;

#line 484
    thread WaterBed_0 result_1;

#line 484
    float4 _S69 = _S63->clip_0;
    int2 _S70 = int2(_S63->clip_0.xy);

#line 485
    (&result_1)->pixel_0 = _S70;
    int3 _S71 = int3(_S70, int(0));

#line 486
    float _S72 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S71)).xy), uint(((_S71)).z)).x);
    bool _S73 = _S72 > 0.0;

#line 487
    (&result_1)->hasBed_0 = _S73;

)cy_msl",
    R"cy_msl(#line 487
    float2 _S74 = float2(0.5) ;

#line 487
    float3 _S75 = worldAt_0(_S64, _S65, float2(_S70) + _S74, _S72);

    (&result_1)->straightBed_0 = _S75;

#line 489
    float _S76;
    if(_S73)
    {

#line 490
        _S76 = max(_S63->world_0.y - _S75.y, 0.0);

#line 490
    }
    else
    {

#line 490
        _S76 = 10000.0;

#line 490
    }

#line 490
    (&result_1)->column_0 = _S76;

    float3 _S77 = dfdx(_S75);
    float3 _S78 = dfdy(_S75);
    (&result_1)->footprint_0 = max(length(_S77.xz), length(_S78.xz));
    float3 _S79 = cross(_S77, _S78);
    float _S80 = abs(_S79.y) / max(length(_S79), 9.99999997475242708e-07);
    if((&result_1)->hasBed_0)
    {

#line 497
        _S76 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S80);

#line 497
    }
    else
    {

#line 497
        _S76 = 0.0;

#line 497
    }

#line 497
    (&result_1)->wall_0 = _S76;
    (&result_1)->shallow_0 = 0.0;



    float2 _S81 = _S66.xz * float2(_S68->viewport_0.z)  * float2(saturate((&result_1)->column_0 * 0.5)) ;

    (&result_1)->bend_0 = _S81;

#line 504
    int2 _S82 = clampPixel_0(_S64, _S65, (&result_1)->pixel_0 + int2(round(_S81)));
    (&result_1)->bentPixel_0 = _S82;
    int3 _S83 = int3(_S82, int(0));

#line 506
    float _S84 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S83)).xy), uint(((_S83)).z)).x);

#line 506
    (&result_1)->bentDepth_0 = _S84;

#line 506
    bool _S85;

    if(_S84 > (_S69.z))
    {

#line 508
        _S85 = true;

#line 508
    }
    else
    {

#line 508
        if((&result_1)->hasBed_0)
        {

#line 508
            _S85 = ((&result_1)->bentDepth_0) <= 0.0;

#line 508
        }
        else
        {

#line 508
            _S85 = false;

#line 508
        }

#line 508
    }

#line 508
    if(_S85)
    {
        (&result_1)->bentPixel_0 = (&result_1)->pixel_0;
        (&result_1)->bentDepth_0 = _S72;

#line 508
    }

#line 508
    float3 _S86 = worldAt_0(_S64, _S65, float2((&result_1)->bentPixel_0) + _S74, (&result_1)->bentDepth_0);

#line 513
    (&result_1)->bed_0 = _S86;
    if(((&result_1)->bentDepth_0) > 0.0)
    {

#line 514
        _S76 = length((&result_1)->bed_0 - _S63->world_0);

#line 514
    }
    else
    {

#line 514
        _S76 = 10000.0;

#line 514
    }

#line 514
    (&result_1)->path_0 = _S76;
    return result_1;
}


#line 230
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

#line 336 "water.slang"
    uint _S95 = min(uint(_S93->caustic_0.x), 16U);

#line 336
    uint index_5 = 0U;

#line 336
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 337
        if(index_5 < _S95)
        {
        }
        else
        {

#line 337
            break;
        }


        float _S96 = _S93->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S96 * _S92 * 0.63661974668502808) * _S93->trains_0[index_5].w * _S96 * _S96 * cos(dot(_S93->trains_0[index_5].xy, _S90) * _S96 + _S93->phases_0[index_5 / 4U][index_5 % 4U]);

#line 337
        index_5 = index_5 + 1U;

#line 337
        laplacian_0 = laplacian_1;

#line 337
    }

#line 346
    return min(1.0 / max(abs(1.0 + _S91 * _S93->surface_0.w * laplacian_0), 0.00009999999747379), _S94.y);
}


#line 346
float causticGain_0(WaterParams_0 device* _S97, int _S98, const WaterBed_0 thread* _S99, float3 _S100, KernelContext_0 thread* kernelContext_5)
{

#line 346
    WaterParams_0 device* _S101 = _S97+_S98;

#line 346
    float4 _S102 = _S101->surface_0;

#line 522
    float _S103 = max(_S101->surface_0.x - _S99->bed_0.y, 0.0);
    float3 _S104 = _S100 * float3(saturate(- kernelContext_5->push_0->light_0.y)) ;
    float3 _S105 = float3(1.0) ;

#line 524
    float _S106 = dot(_S104, _S105) / max(dot(_S104 + kernelContext_5->push_0->ambient_0.xyz, _S105), 9.99999997475242708e-07);
    float _S107 = exp(- _S101->extinction_0.y * _S103);

#line 525
    float _S108 = causticFocus_0(_S97, _S98, _S99->bed_0.xz, _S103, _S99->footprint_0);

#line 537
    return 1.0 + _S102.z * _S106 * _S107 * (_S108 - 1.0);
}


#line 537
float3 refractedRadiance_0(const VertexOutput_0 thread* _S109, WaterParams_0 device* _S110, int _S111, float4 device* _S112, const WaterBed_0 thread* _S113, float3 _S114, float3 _S115, KernelContext_0 thread* kernelContext_6)
{

#line 537
    WaterParams_0 device* _S116 = _S110+_S111;

#line 577
    float3 _S117 = exp(- _S116->extinction_0.xyz * float3(_S113->path_0) );
    int3 _S118 = int3(_S113->bentPixel_0, int(0));

#line 578
    float3 _S119 = untonemap_0(((kernelContext_6->water_0->refraction_0).read(vec<uint,2>(((_S118)).xy), uint(((_S118)).z))).xyz, kernelContext_6);

#line 578
    float3 bedRadiance_0;
    if((_S113->bentDepth_0) > 0.0)
    {

#line 591
        if((_S116->surface_0.z) > 0.0)
        {

#line 591
            float _S120 = causticGain_0(_S110, _S111, _S113, _S114, kernelContext_6);

#line 591
            bedRadiance_0 = _S119 * float3(_S120) ;

#line 591
        }
        else
        {

#line 591
            bedRadiance_0 = _S119;

#line 591
        }

#line 579
    }
    else
    {

#line 579
        bedRadiance_0 = _S119;

#line 579
    }

#line 596
    return bedRadiance_0 * _S117 + (float3(1.0)  - _S117) * _S116->inScatter_0.xyz * _S115;
}


#line 13928 "hlsl.meta.slang"
float waterFresnel_0(WaterParams_0 device* _S121, int _S122, float3 _S123, float3 _S124)
{

#line 643 "water.slang"
    float _S125 = (_S121+_S122)->inScatter_0.w;

#line 650
    return _S125 + (1.0 - _S125) * pow(1.0 - saturate(dot(_S123, _S124)), 5.0);
}

)cy_msl",
    R"cy_msl(
#line 650
float sunHighlight_0(WaterParams_0 device* _S126, int _S127, float3 _S128, float3 _S129, float3 _S130, KernelContext_0 thread* kernelContext_7)
{

#line 662
    return pow(saturate(dot(_S128, normalize(- kernelContext_7->push_0->light_0.xyz + _S130))), 120.0);
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_5)
{
    uint3 _S131 = value_5 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S131;
    v_1.x = v_1.x + _S131.y * _S131.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S132 = v_1 ^ (v_1 >> (uint3(16U) ));

#line 21
    v_1 = _S132;
    v_1.x = v_1.x + _S132.y * _S132.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S133 = floor(position_0);
    float3 _S134 = position_0 - _S133;
    float3 _S135 = _S134 * _S134 * (float3(3.0)  - float3(2.0)  * _S134);
    uint3 _S136 = uint3(int3(_S133) + int3(int(1024)) );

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
        uint3 _S137 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S138 = mix(float3(1.0)  - _S135, _S135, float3(_S137));
        float result_3 = result_2 + float((hashPcg3d_0(_S136 + _S137).x) >> 8U) * 5.9604644775390625e-08 * _S138.x * _S138.y * _S138.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_2 = result_3;

#line 44
    }

#line 51
    return result_2;
}


#line 351 "water.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 355
WaterFoam_0 waterFoam_0(const VertexOutput_0 thread* _S139, WaterParams_0 device* _S140, int _S141, const WaterBed_0 thread* _S142)
{

#line 355
    WaterParams_0 device* _S143 = _S140+_S141;

#line 778
    thread WaterFoam_0 result_4;

#line 778
    float _S144 = _S142->column_0;
    (&result_4)->filmColumn_0 = _S142->column_0;
    float open_0 = saturate((_S139->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 785
    float _S145 = _S143->extinction_0.w;

#line 785
    bool _S146;

#line 785
    if(_S145 > 0.0)
    {

#line 785
        _S146 = _S142->hasBed_0;

#line 785
    }
    else
    {

#line 785
        _S146 = false;

#line 785
    }

#line 785
    float shore_0;

#line 785
    if(_S146)
    {

#line 785
        shore_0 = saturate(1.0 - _S144 / _S145) * foamBreakup_0(_S139->world_0.xz, _S143->surface_0.y);

#line 785
    }
    else
    {

#line 785
        shore_0 = 0.0;

#line 785
    }

#line 790
    float _S147 = max(shore_0, open_0);

#line 790
    (&result_4)->base_0 = _S147;
    (&result_4)->total_0 = _S147;
    return result_4;
}


#line 218
float3 tonemap_0(float3 radiance_1, KernelContext_0 thread* kernelContext_8)
{
    if((kernelContext_8->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_1 * float3(kernelContext_8->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_1 / (float3(1.0)  + radiance_1)), float3(0.45454543828964233) );
}


#line 848
float4 shadeWater_0(const VertexOutput_0 thread* input_0, float4 device* table_words_0, KernelContext_0 thread* kernelContext_9)
{

#line 848
    WaterParams_0 device* _S148 = kernelContext_9->water_0->params_0;

#line 848
    WaterParams_0 device* _S149 = kernelContext_9->water_0->params_0+int(0);

#line 853
    float3 normal_1 = normalize(input_0->normal_0);

#line 853
    float3 _S150 = input_0->world_0;
    float3 _S151 = normalize(kernelContext_9->push_0->eye_0.xyz - input_0->world_0);

#line 854
    float3 normal_2;
    if((dot(normal_1, _S151)) < 0.0)
    {

#line 855
        normal_2 = - normal_1;

#line 855
    }
    else
    {

#line 855
        normal_2 = normal_1;

#line 855
    }

#line 861
    float3 _S152 = kernelContext_9->push_0->sun_0.xyz;

#line 861
    float _S153 = sunThroughClouds_0(_S150, kernelContext_9);

#line 861
    float3 _S154 = _S152 * float3(_S153) ;
    float _S155 = saturate(dot(normal_2, - kernelContext_9->push_0->light_0.xyz));


    float3 _S156 = kernelContext_9->push_0->ambient_0.xyz + _S154 * float3(saturate(- kernelContext_9->push_0->light_0.y)) ;

#line 865
    WaterBed_0 _S157 = findWaterBed_0(input_0, _S148, int(0), normal_2, normal_2, kernelContext_9);

#line 865
    thread WaterBed_0 _S158 = _S157;

#line 865
    float3 _S159 = refractedRadiance_0(input_0, _S148, int(0), table_words_0, &_S158, _S154, _S156, kernelContext_9);

#line 865
    int2 _S160 = clampPixel_0(_S148, int(0), _S157.pixel_0 + int2(round(normal_2.xz * float2(_S149->viewport_0.w) )));

#line 885
    int3 _S161 = int3(_S160, int(0));

#line 885
    float3 _S162 = untonemap_0(((kernelContext_9->water_0->reflection_0).read(vec<uint,2>(((_S161)).xy), uint(((_S161)).z))).xyz, kernelContext_9);

#line 885
    float _S163 = waterFresnel_0(_S148, int(0), normal_2, _S151);

#line 885
    float _S164 = sunHighlight_0(_S148, int(0), normal_2, normal_2, _S151, kernelContext_9);


    float3 _S165 = _S154 * float3(_S164)  * float3(kernelContext_9->push_0->sun_0.w) ;

#line 888
    thread WaterBed_0 _S166 = _S157;

#line 888
    WaterFoam_0 _S167 = waterFoam_0(input_0, _S148, int(0), &_S166);

#line 888
    thread WaterFoam_0 _S168 = _S167;

#line 888
    float3 _S169 = foamRadiance_0(&_S168, _S154, _S155, kernelContext_9);

#line 888
    float3 _S170 = tonemap_0(mix(mix(_S159, _S162, float3(_S163) ) + _S165, _S169, float3(_S167.total_0) ), kernelContext_9);

#line 904
    return float4(_S170, 1.0);
}


#line 13885 "hlsl.meta.slang"
float3 microWaterNormal_0(WaterParams_0 device* _S171, int _S172, float3 _S173, float2 _S174)
{

#line 13885
    WaterParams_0 device* _S175 = _S171+_S172;

#line 362 "water.slang"
    float2 _S176 = dfdx(_S174);
    float2 _S177 = dfdy(_S174);
    float2 _S178 = float2(0.0) ;

#line 364
    uint i_0 = 0U;

#line 364
    float2 slope_0 = _S178;
    for(;;)
    {

#line 365
        if(i_0 < 7U)
        {
        }
        else
        {

#line 365
            break;
        }

        float2 _S179 = _S175->ripples_0[i_0].xy;


        float2 slope_1 = slope_0 + normalize(_S179) * float2((cos(dot(_S179, _S174) + _S175->ripples_0[i_0].z) * _S175->ripples_0[i_0].w * (1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(_S179, _S176)), abs(dot(_S179, _S177))))))) ;

)cy_msl",
    R"cy_msl(#line 365
        i_0 = i_0 + 1U;

#line 365
        slope_0 = slope_1;

#line 365
    }

#line 365
    float _S180;

#line 374
    if((_S173.y) < 0.0)
    {

#line 374
        _S180 = -1.0;

#line 374
    }
    else
    {

#line 374
        _S180 = 1.0;

#line 374
    }
    return normalize(_S173 - float3(slope_0.x, 0.0, slope_0.y) * float3((_S180 * _S175->caustic_0.z)) );
}


#line 375
WaterBed_0 findWaterBed_1(const VertexOutput_0 thread* _S181, WaterParams_0 device* _S182, int _S183, float3 _S184, float3 _S185, KernelContext_0 thread* kernelContext_10)
{

#line 375
    WaterParams_0 device* _S186 = _S182+_S183;

#line 484
    thread WaterBed_0 result_5;

#line 484
    float4 _S187 = _S181->clip_0;
    int2 _S188 = int2(_S181->clip_0.xy);

#line 485
    (&result_5)->pixel_0 = _S188;
    int3 _S189 = int3(_S188, int(0));

#line 486
    float _S190 = ((kernelContext_10->water_0->refractionDepth_0).read(vec<uint,2>(((_S189)).xy), uint(((_S189)).z)).x);
    bool _S191 = _S190 > 0.0;

#line 487
    (&result_5)->hasBed_0 = _S191;

#line 487
    float2 _S192 = float2(0.5) ;

#line 487
    float3 _S193 = worldAt_0(_S182, _S183, float2(_S188) + _S192, _S190);

    (&result_5)->straightBed_0 = _S193;

#line 489
    float _S194;
    if(_S191)
    {

#line 490
        _S194 = max(_S181->world_0.y - _S193.y, 0.0);

#line 490
    }
    else
    {

#line 490
        _S194 = 10000.0;

#line 490
    }

#line 490
    (&result_5)->column_0 = _S194;

    float3 _S195 = dfdx(_S193);
    float3 _S196 = dfdy(_S193);
    (&result_5)->footprint_0 = max(length(_S195.xz), length(_S196.xz));
    float3 _S197 = cross(_S195, _S196);
    float _S198 = abs(_S197.y) / max(length(_S197), 9.99999997475242708e-07);
    if((&result_5)->hasBed_0)
    {

#line 497
        _S194 = 1.0 - smoothstep(0.34999999403953552, 0.75, _S198);

#line 497
    }
    else
    {

#line 497
        _S194 = 0.0;

#line 497
    }

#line 497
    (&result_5)->wall_0 = _S194;

    if((&result_5)->hasBed_0)
    {

#line 499
        _S194 = _S186->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, (&result_5)->column_0));

#line 499
    }
    else
    {

#line 499
        _S194 = 0.0;

#line 499
    }

#line 498
    (&result_5)->shallow_0 = _S194;



    float2 _S199 = _S184.xz;

#line 502
    float _S200 = _S186->viewport_0.z;

#line 502
    float2 _S201 = _S199 * float2(_S200)  * float2(saturate((&result_5)->column_0 * 0.5)) ;
    float2 _S202 = (_S185.xz - _S199) * float2((_S194 * 0.25999999046325684 * _S200)) ;
    float2 _S203 = _S201 + _S202;

#line 504
    (&result_5)->bend_0 = _S203;

#line 504
    int2 _S204 = clampPixel_0(_S182, _S183, (&result_5)->pixel_0 + int2(round(_S203)));
    (&result_5)->bentPixel_0 = _S204;
    int3 _S205 = int3(_S204, int(0));

#line 506
    float _S206 = ((kernelContext_10->water_0->refractionDepth_0).read(vec<uint,2>(((_S205)).xy), uint(((_S205)).z)).x);

#line 506
    (&result_5)->bentDepth_0 = _S206;

#line 506
    bool _S207;

    if(_S206 > (_S187.z))
    {

#line 508
        _S207 = true;

#line 508
    }
    else
    {

#line 508
        if((&result_5)->hasBed_0)
        {

#line 508
            _S207 = ((&result_5)->bentDepth_0) <= 0.0;

#line 508
        }
        else
        {

#line 508
            _S207 = false;

#line 508
        }

#line 508
    }

#line 508
    if(_S207)
    {
        (&result_5)->bentPixel_0 = (&result_5)->pixel_0;
        (&result_5)->bentDepth_0 = _S190;

#line 508
    }

#line 508
    float3 _S208 = worldAt_0(_S182, _S183, float2((&result_5)->bentPixel_0) + _S192, (&result_5)->bentDepth_0);

#line 513
    (&result_5)->bed_0 = _S208;
    if(((&result_5)->bentDepth_0) > 0.0)
    {

#line 514
        _S194 = length((&result_5)->bed_0 - _S181->world_0);

#line 514
    }
    else
    {

#line 514
        _S194 = 10000.0;

#line 514
    }

#line 514
    (&result_5)->path_0 = _S194;
    return result_5;
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S209, int _S210, float2 _S211, float _S212, float _S213, float _S214, float3 _S215, KernelContext_0 thread* kernelContext_11)
{

#line 9081
    WaterParams_0 device* _S216 = _S209+_S210;

#line 295 "water.slang"
    float2 _S217 = clamp(_S211, float2(0.0) , _S216->viewport_0.xy - float2(1.0) );
    int2 _S218 = int2(floor(_S217));
    float2 _S219 = fract(_S217);
    float _S220 = clamp(0.34999999403953552 + _S214, 0.34999999403953552, 1.29999995231628418);
    float3 _S221 = float3(0.0) ;

#line 299
    int y_4 = int(0);

#line 299
    float3 sum_0 = _S221;

#line 299
    float total_1 = 0.0;

    for(;;)
    {

#line 301
        if(y_4 < int(2))
        {
        }
        else
        {

#line 301
            break;
        }

#line 301
        int x_5 = int(0);

#line 301
        float3 sum_1 = sum_0;

#line 301
        float total_2 = total_1;

        for(;;)
        {

#line 303
            if(x_5 < int(2))
            {
            }
            else
            {

#line 303
                break;
            }

#line 303
            int2 _S222 = clampPixel_0(_S209, _S210, _S218 + int2(x_5, y_4));


            int3 _S223 = int3(_S222, int(0));

#line 306
            float _S224 = ((kernelContext_11->water_0->refractionDepth_0).read(vec<uint,2>(((_S223)).xy), uint(((_S223)).z)).x);

#line 306
            bool _S225;
            if(_S224 <= 0.0)
            {

)cy_msl",
    R"cy_msl(#line 307
                _S225 = true;

#line 307
            }
            else
            {

#line 307
                _S225 = _S224 > _S212;

#line 307
            }

#line 307
            if(_S225)
            {

#line 308
                x_5 = x_5 + int(1);

#line 303
                continue;
            }

#line 303
            float3 _S226 = worldAt_0(_S209, _S210, float2(_S222) + float2(0.5) , _S224);

#line 309
            float _S227 = _S226.y;
            if(_S227 > (_S216->surface_0.x + 0.05999999865889549))
            {

#line 311
                x_5 = x_5 + int(1);

#line 303
                continue;
            }

#line 312
            float _S228 = 1.0 - smoothstep(0.10000000149011612, _S220, abs(_S227 - _S213));

#line 312
            float _S229;
            if(x_5 == int(0))
            {

#line 313
                _S229 = 1.0 - _S219.x;

#line 313
            }
            else
            {

#line 313
                _S229 = _S219.x;

#line 313
            }

#line 313
            float _S230;

#line 313
            if(y_4 == int(0))
            {

#line 313
                _S230 = 1.0 - _S219.y;

#line 313
            }
            else
            {

#line 313
                _S230 = _S219.y;

#line 313
            }

#line 313
            float _S231 = _S229 * _S230 * _S228;

#line 313
            float3 _S232 = untonemap_0(((kernelContext_11->water_0->refraction_0).read(vec<uint,2>(((_S223)).xy), uint(((_S223)).z))).xyz, kernelContext_11);

            float total_3 = total_2 + _S231;

#line 315
            sum_1 = sum_1 + float3(_S231)  * _S232;

#line 315
            total_2 = total_3;

#line 303
            x_5 = x_5 + int(1);

#line 303
        }

#line 301
        y_4 = y_4 + int(1);

#line 301
        sum_0 = sum_1;

#line 301
        total_1 = total_2;

#line 301
    }

#line 318
    if(total_1 > 0.00999999977648258)
    {

#line 318
        sum_0 = sum_0 / float3(total_1) ;

#line 318
    }
    else
    {

#line 318
        sum_0 = _S215;

#line 318
    }

#line 318
    return sum_0;
}


#line 12322 "hlsl.meta.slang"
float causticGain_1(WaterParams_0 device* _S233, int _S234, const WaterBed_0 thread* _S235, float3 _S236, KernelContext_0 thread* kernelContext_12)
{

#line 12322
    WaterParams_0 device* _S237 = _S233+_S234;

#line 12322
    float4 _S238 = _S237->surface_0;

#line 12322
    float3 _S239 = _S235->bed_0;

#line 522 "water.slang"
    float _S240 = max(_S237->surface_0.x - _S235->bed_0.y, 0.0);
    float3 _S241 = _S236 * float3(saturate(- kernelContext_12->push_0->light_0.y)) ;
    float3 _S242 = float3(1.0) ;

#line 524
    float _S243 = dot(_S241, _S242) / max(dot(_S241 + kernelContext_12->push_0->ambient_0.xyz, _S242), 9.99999997475242708e-07);
    float _S244 = exp(- _S237->extinction_0.y * _S240);

#line 525
    float _S245 = _S235->shallow_0;


    bool _S246 = (_S235->shallow_0) > 0.0;

#line 528
    float focus_0;

    if(_S246)
    {

#line 530
        focus_0 = mix(_S235->footprint_0, max(_S235->footprint_0, 0.34999999403953552 + 0.15999999642372131 * _S240), _S245);

#line 530
    }
    else
    {

#line 530
        focus_0 = _S235->footprint_0;

#line 530
    }

#line 530
    float _S247 = causticFocus_0(_S233, _S234, _S239.xz, _S240, focus_0);


    if(_S246)
    {

#line 533
        focus_0 = 1.0 + (_S247 - 1.0) * (1.0 - 0.46000000834465027 * _S245);

#line 533
    }
    else
    {

#line 533
        focus_0 = _S247;

#line 533
    }



    return 1.0 + _S238.z * _S243 * _S244 * (focus_0 - 1.0);
}


#line 537
float3 refractedRadiance_1(const VertexOutput_0 thread* _S248, WaterParams_0 device* _S249, int _S250, float4 device* _S251, const WaterBed_0 thread* _S252, float3 _S253, float3 _S254, KernelContext_0 thread* kernelContext_13)
{

#line 537
    WaterParams_0 device* _S255 = _S249+_S250;

#line 537
    float _S256 = _S252->shallow_0;

#line 571
    bool _S257 = (_S252->shallow_0) > 0.0;

#line 571
    float3 bedRadiance_1;



    if(_S257)
    {

#line 575
        bedRadiance_1 = _S255->extinction_0.xyz * (float3(1.0)  - float3(_S256)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 575
    }
    else
    {

#line 575
        bedRadiance_1 = _S255->extinction_0.xyz;

#line 575
    }

    float3 _S258 = exp(- bedRadiance_1 * float3(_S252->path_0) );
    int3 _S259 = int3(_S252->bentPixel_0, int(0));

#line 578
    float3 _S260 = untonemap_0(((kernelContext_13->water_0->refraction_0).read(vec<uint,2>(((_S259)).xy), uint(((_S259)).z))).xyz, kernelContext_13);
    if((_S252->bentDepth_0) > 0.0)
    {
        if(_S257)
        {

#line 581
            float3 _S261 = shallowBedFilter_0(_S249, _S250, float2(_S252->pixel_0) + _S252->bend_0, _S248->clip_0.z, _S252->bed_0.y, _S252->footprint_0, _S260, kernelContext_13);

#line 581
            bedRadiance_1 = mix(_S260, _S261, float3(_S256) );

#line 581
        }
        else
        {

#line 581
            bedRadiance_1 = _S260;

#line 581
        }

#line 591
        if((_S255->surface_0.z) > 0.0)
        {

#line 591
            float _S262 = causticGain_1(_S249, _S250, _S252, _S253, kernelContext_13);

#line 591
            bedRadiance_1 = bedRadiance_1 * float3(_S262) ;

#line 591
        }

#line 579
    }
    else
    {

#line 579
        bedRadiance_1 = _S260;

#line 579
    }

#line 596
    return bedRadiance_1 * _S258 + (float3(1.0)  - _S258) * _S255->inScatter_0.xyz * _S254;
}

)cy_msl",
    R"cy_msl(
#line 596
float3 crestTransmission_0(const VertexOutput_0 thread* _S263, WaterParams_0 device* _S264, int _S265, float3 _S266, float3 _S267, float3 _S268, KernelContext_0 thread* kernelContext_14)
{

#line 596
    WaterParams_0 device* _S269 = _S264+_S265;

#line 545
    float _S270 = _S263->world_0.y - _S269->surface_0.x;
    float _S271 = length(_S266.xz);



    float3 light_1 = float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S268 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S270) * smoothstep(0.02500000037252903, 0.31999999284744263, _S271) * pow(saturate(dot(_S267, kernelContext_14->push_0->light_0.xyz)), 3.0) * _S269->caustic_0.z)) ;
    float _S272 = _S269->opticalDetail_0.x;

#line 551
    float3 light_2;

#line 551
    if(_S272 > 0.0)
    {

#line 551
        light_2 = light_1 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S268 * float3((0.31000000238418579 * _S272 * smoothstep(0.07999999821186066, 0.72000002861022949, _S270) * smoothstep(0.01499999966472387, 0.23999999463558197, _S271) * pow(saturate(dot(_S267, kernelContext_14->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_14->push_0->light_0.y))) ;

#line 551
    }
    else
    {

#line 551
        light_2 = light_1;

#line 551
    }

#line 562
    return light_2;
}


#line 381
float2 boundedReflectionOffset_0(float2 pixel_1, float2 extent_0, float2 offset_1)
{

    float2 _S273 = min(float2(1.0) , float2(0.5)  * select(extent_0 - float2(1.0)  - pixel_1, pixel_1, offset_1 < (float2(0.0) )) / max(abs(offset_1), float2(0.00000999999974738) ));
    return offset_1 * (_S273 * (float2(2.0)  - _S273));
}


#line 420
float3 filteredWaterReflection_0(WaterParams_0 device* _S274, int _S275, float2 _S276, float _S277, float _S278, KernelContext_0 thread* kernelContext_15)
{

#line 420
    WaterParams_0 device* _S279 = _S274+_S275;

#line 420
    float4 _S280 = _S279->viewport_0;

#line 420
    float2 _S281 = float2(1.0) ;

#line 396
    float2 _S282 = clamp(_S276, float2(0.0) , _S279->viewport_0.xy - _S281);
    int2 _S283 = int2(floor(_S282 + float2(0.5) ));
    float _S284 = _S279->caustic_0.z;

#line 398
    float2 _S285 = _S281 / (_S281 + float2((_S284 * _S277))  * float2(0.5, 0.41999998688697815));
    float2 _S286 = _S282 - float2(_S283);
    float3 _S287 = float3(0.0) ;

#line 400
    int y_5 = int(-1);

#line 400
    float3 radiance_2 = _S287;

#line 400
    float total_4 = 0.0;

    for(;;)
    {

#line 402
        if(y_5 <= int(1))
        {
        }
        else
        {

#line 402
            break;
        }

#line 402
        int x_6 = int(-1);

        for(;;)
        {

#line 404
            if(x_6 <= int(1))
            {
            }
            else
            {

#line 404
                break;
            }
            int2 _S288 = int2(x_6, y_5);
            float2 _S289 = saturate(_S281 - abs(float2(_S288) - _S286) * _S285);
            float _S290 = _S289.x * _S289.y;

#line 408
            int2 _S291 = clampPixel_0(_S274, _S275, _S283 + _S288);

            int3 _S292 = int3(_S291, int(0));

#line 410
            float3 _S293 = untonemap_0(((kernelContext_15->water_0->reflection_0).read(vec<uint,2>(((_S292)).xy), uint(((_S292)).z))).xyz, kernelContext_15);

#line 410
            float3 radiance_3 = radiance_2 + float3(_S290)  * _S293;
            float total_5 = total_4 + _S290;

#line 404
            x_6 = x_6 + int(1);

#line 404
            radiance_2 = radiance_3;

#line 404
            total_4 = total_5;

#line 404
        }

#line 402
        y_5 = y_5 + int(1);

#line 402
    }

#line 414
    float3 _S294 = radiance_2 / float3(max(total_4, 0.00009999999747379)) ;

#line 419
    float2 _S295 = float2(((3.0 + 39.0 * _S278) * (0.34999999403953552 + 0.64999997615814209 * _S277) * (_S280.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S296 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 420
    uint i_1 = 0U;

#line 420
    float3 farRadiance_0 = _S287;


    for(;;)
    {

#line 423
        if(i_1 < 4U)
        {
        }
        else
        {

#line 423
            break;
        }
        float2 _S297 = _S296[i_1] * _S295;

#line 425
        int2 _S298 = clampPixel_0(_S274, _S275, int2(round(_S282 + _S297)));

#line 425
        int2 _S299 = clampPixel_0(_S274, _S275, int2(round(_S282 - _S297)));


        int3 _S300 = int3(_S298, int(0));

#line 428
        float3 _S301 = untonemap_0(((kernelContext_15->water_0->reflection_0).read(vec<uint,2>(((_S300)).xy), uint(((_S300)).z))).xyz, kernelContext_15);

#line 428
        float3 farRadiance_1 = farRadiance_0 + _S301;
        int3 _S302 = int3(_S299, int(0));

#line 429
        float3 _S303 = untonemap_0(((kernelContext_15->water_0->reflection_0).read(vec<uint,2>(((_S302)).xy), uint(((_S302)).z))).xyz, kernelContext_15);

#line 429
        float3 farRadiance_2 = farRadiance_1 + _S303;

#line 423
        i_1 = i_1 + 1U;

#line 423
        farRadiance_0 = farRadiance_2;

#line 423
    }

#line 432
    return mix(_S294, farRadiance_0 * float3(0.125) , float3((_S284 * smoothstep(0.05000000074505806, 0.43000000715255737, _S278) * (0.51999998092651367 + 0.43000000715255737 * _S277))) );
}


#line 15029 "hlsl.meta.slang"
float3 oceanSkyProbe_0(WaterParams_0 device* _S304, int _S305, float3 _S306, float _S307)
{

#line 15029
    WaterParams_0 device* _S308 = _S304+_S305;

#line 439 "water.slang"
    float _S309 = mix(clamp(_S306.y, -1.0, 1.0), 0.27000001072883606, _S307 * _S307);


    return mix(mix(_S308->probeHorizon_0.xyz, _S308->probeZenith_0.xyz, float3(sqrt(max(0.0, _S309))) ), _S308->probeGround_0.xyz, float3(saturate(- _S309)) );
}


#line 442
float3 detailedReflection_0(const VertexOutput_0 thread* _S310, WaterParams_0 device* _S311, int _S312, int2 _S313, float3 _S314, float3 _S315, float3 _S316, KernelContext_0 thread* kernelContext_16)
{

#line 442
    WaterParams_0 device* _S317 = _S311+_S312;

#line 604
    float _S318 = 1.0 - saturate(dot(_S314, _S316));


    float2 _S319 = _S314.xz;

#line 607
    float2 _S320 = _S315.xz - _S319;

#line 607
    float4 _S321 = _S317->caustic_0;

    float _S322 = _S317->caustic_0.w;

#line 609
    float2 _S323 = _S320 * float2((6.0 * _S322 * _S318)) ;



    float2 _S324 = normalize(kernelContext_16->push_0->row0_0.xz);
    float2 _S325 = _S319 + (_S320 * float2(0.46000000834465027)  + _S323 * float2(rsqrt(1.0 + 49.0 * dot(_S323, _S323))) );

#line 614
    float4 _S326 = _S317->viewport_0;

    float2 _S327 = float2(dot(_S325, _S324), dot(_S325, float2(- _S324.y, _S324.x))) * float2(_S317->viewport_0.w) ;

    float2 _S328 = float2(_S313);

#line 618
    float2 _S329 = _S317->viewport_0.xy;

#line 618
    float3 _S330 = filteredWaterReflection_0(_S311, _S312, _S328 + boundedReflectionOffset_0(_S328, _S329, _S327), _S318, _S322, kernelContext_16);

    if((_S317->probeHorizon_0.w) <= 0.5)
    {
        return _S330;
    }



    float2 _S331 = _S328 + _S327;
    float2 _S332 = min(_S331, _S329 - float2(1.0)  - _S331);

#line 634
    float _S333 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S332.x, _S332.y) / _S326.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_16->push_0->eye_0.xyz - _S310->world_0)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S322)));

#line 634
    float3 _S334 = oceanSkyProbe_0(_S311, _S312, reflect(- _S316, _S315), _S322);

    return mix(_S330, _S334, float3((_S333 * _S321.z)) );
}


#line 636
float waterFresnel_1(WaterParams_0 device* _S335, int _S336, float3 _S337, float3 _S338)
{

#line 636
    WaterParams_0 device* _S339 = _S335+_S336;

#line 643
    float _S340 = _S339->inScatter_0.w;
    float _S341 = 1.0 - saturate(dot(_S337, _S338));

)cy_msl",
    R"cy_msl(#line 650
    return _S340 + (1.0 - _S340) * (pow(_S341, 5.0) / (1.0 + 2.59999990463256836 * _S339->caustic_0.z * _S339->caustic_0.w * _S341 * _S341));
}


#line 447
float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S342 = roughness_0 * roughness_0;

    float _S343 = _S342 / max(_S342, 1.0 - (1.0 - _S342) * normalDotHalf_0 * normalDotHalf_0);
    return _S343 * _S343;
}


#line 452
float sunHighlight_1(WaterParams_0 device* _S344, int _S345, float3 _S346, float3 _S347, float3 _S348, KernelContext_0 thread* kernelContext_17)
{

#line 658
    float3 _S349 = normalize(- kernelContext_17->push_0->light_0.xyz + _S348);

#line 664
    float _S350 = saturate(dot(_S347, _S349));

#line 670
    return mix(pow(saturate(dot(_S346, _S349)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S350, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S350, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_17->push_0->light_0.y), (_S344+_S345)->caustic_0.z);
}


#line 706
float bubbleHoles_0(float2 p_0, float openness_0)
{
    float2 _S351 = floor(p_0);

#line 708
    float hole_0 = 0.0;

#line 708
    int y_6 = int(-1);

    for(;;)
    {

#line 710
        if(y_6 <= int(1))
        {
        }
        else
        {

#line 710
            break;
        }

#line 710
        int x_7 = int(-1);

        for(;;)
        {

#line 712
            if(x_7 <= int(1))
            {
            }
            else
            {

#line 712
                break;
            }
            float2 _S352 = _S351 + float2(float(x_7), float(y_6));

            float3 _S353 = float3((hashPcg3d_0(uint3(int3(int2(_S352) + int2(int(4096)) , int(7))))) >> (uint3(8U) )) * float3(5.9604644775390625e-08) ;

            float _S354 = openness_0 * (0.34999999403953552 + 0.44999998807907104 * _S353.z);
            float _S355 = max(hole_0, 1.0 - smoothstep(0.55000001192092896 * _S354, _S354, length(p_0 - (_S352 + float2(0.15000000596046448)  + float2(0.69999998807907104)  * _S353.xy))));

#line 712
            int x_8 = x_7 + int(1);

#line 712
            hole_0 = _S355;

#line 712
            x_7 = x_8;

#line 712
        }

#line 710
        y_6 = y_6 + int(1);

#line 710
    }

#line 722
    return hole_0;
}


#line 729
float foamLace_0(float2 xz_1, float seconds_1, float pixelMetres_0)
{
    float3 _S356 = float3(xz_1 * float2(0.89999997615814209) , seconds_1 * 0.05000000074505806);
    float2 _S357 = float2(valueNoise_0(_S356), valueNoise_0(_S356 + float3(31.0) )) - float2(0.5) ;
    float _S358 = smoothstep(0.15000000596046448, 0.85000002384185791, valueNoise_0(float3(xz_1 * float2(0.44999998807907104)  + float2(57.0) , seconds_1 * 0.03999999910593033)));

    array<float, int(2)> _S359 = { 0.2199999988079071, 0.75 };

#line 735
    uint i_2 = 0U;

#line 735
    float lace_0 = 1.0;
    for(;;)
    {

#line 736
        if(i_2 < 2U)
        {
        }
        else
        {

#line 736
            break;
        }
        float2 _S360 = float2(0.10999999940395355, -0.07000000029802322) * float2(seconds_1) ;

#line 738
        float _S361;

#line 738
        if(i_2 == 0U)
        {

#line 738
            _S361 = 1.0;

#line 738
        }
        else
        {

#line 738
            _S361 = 0.60000002384185791;

#line 738
        }



        float lace_1 = lace_0 * mix(0.60000002384185791, 1.0 - bubbleHoles_0((xz_1 + _S357 * float2((0.80000001192092896 * _S359[i_2])) ) / float2(_S359[i_2])  + _S360 * float2(_S361)  + float2((float(i_2) * 17.29999923706054688)) , mix(0.55000001192092896, 1.14999997615814209, _S358)), 1.0 - smoothstep(0.18000000715255737, 0.40000000596046448, pixelMetres_0 / _S359[i_2]));

#line 736
        i_2 = i_2 + 1U;

#line 736
        lace_0 = lace_1;

#line 736
    }

#line 744
    return lace_0;
}


#line 111 "swash_coverage.h"
float lacedFoam_0(float foam_2, float lace_2)
{



    return saturate(foam_2 * (0.30000001192092896 + 0.94999998807907104 * lace_2));
}


#line 116
float trailFoam_0(const VertexOutput_0 thread* _S362, WaterParams_0 device* _S363, int _S364, const WaterBed_0 thread* _S365, float _S366, float _S367)
{

#line 116
    WaterParams_0 device* _S368 = _S363+_S364;

#line 760 "water.slang"
    float _S369 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S362->color_0.y));
    if(_S369 <= 0.0)
    {
        return 0.0;
    }



    float _S370 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S362->world_0.xz * float2(1.89999997615814209) , _S368->surface_0.y * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S367));
    float _S371 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S366 - 0.5) * 2.0);

#line 769
    float _S372;
    if(_S365->hasBed_0)
    {

#line 770
        _S372 = smoothstep(0.34999999403953552, 2.29999995231628418, _S365->column_0);

#line 770
    }
    else
    {

#line 770
        _S372 = 1.0;

#line 770
    }
    return _S368->caustic_0.z * _S369 * (0.07000000029802322 + 0.87999999523162842 * _S370 * _S371) * _S372;
}


#line 70 "swash_coverage.h"
float shoreTapX_0(int i_3)
{

#line 71
    if(i_3 == int(0))
    {

#line 72
        return 1.0;
    }
    if(i_3 == int(3))
    {

#line 75
        return -1.0;
    }

#line 75
    bool _S373;

    if(i_3 == int(1))
    {

#line 77
        _S373 = true;

#line 77
    }
    else
    {

#line 77
        _S373 = i_3 == int(5);

#line 77
    }

#line 77
    float _S374;

#line 77
    if(_S373)
    {

#line 77
        _S374 = 0.5;

#line 77
    }
    else
    {

#line 77
        _S374 = -0.5;

#line 77
    }

#line 77
    return _S374;
}




float shoreTapZ_0(int i_4)
{

#line 83
    bool _S375;
    if(i_4 == int(0))
    {

#line 84
        _S375 = true;

#line 84
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 84
        _S375 = i_4 == int(3);

#line 84
    }

#line 84
    if(_S375)
    {

#line 85
        return 0.0;
    }

#line 85
    float _S376;

    if(i_4 < int(3))
    {

#line 87
        _S376 = 0.86602538824081421;

#line 87
    }
    else
    {

#line 87
        _S376 = -0.86602538824081421;

#line 87
    }

#line 87
    return _S376;
}


#line 98
bool shoreTapUsable_0(float tapHeight_0, float centreBedHeight_0, float apartMetres_0)
{

#line 99
    float rise_0 = tapHeight_0 - centreBedHeight_0;

#line 99
    bool _S377;
    if(rise_0 <= 1.39999997615814209)
    {

#line 100
        _S377 = rise_0 >= -1.39999997615814209;

#line 100
    }
    else
    {

#line 100
        _S377 = false;

#line 100
    }

#line 100
    if(_S377)
    {

#line 100
        _S377 = apartMetres_0 <= 5.59999990463256836;

#line 100
    }
    else
    {

#line 100
        _S377 = false;

#line 100
    }

#line 100
    return _S377;
}


#line 100
float smoothedShoreColumn_0(const VertexOutput_0 thread* _S378, WaterParams_0 device* _S379, int _S380, const WaterBed_0 thread* _S381, float _S382, KernelContext_0 thread* kernelContext_18)
{

#line 680 "water.slang"
    float _S383 = clamp(1.39999997615814209 / max(_S382, 0.00100000004749745), 1.0, 24.0);

#line 680
    float3 _S384 = _S381->straightBed_0;
    float _S385 = _S381->straightBed_0.y;

#line 681
    int i_5 = int(0);

#line 681
    float heightSum_0 = _S385;

#line 681
    float weight_0 = 1.0;

    for(;;)
    {

#line 683
        if(i_5 < int(6))
        {
        }
        else
        {

#line 683
            break;
        }

#line 683
        int2 _S386 = clampPixel_0(_S379, _S380, _S381->pixel_0 + int2(round(float2(shoreTapX_0(i_5), shoreTapZ_0(i_5)) * float2(_S383) )));



        int3 _S387 = int3(_S386, int(0));

#line 687
        float _S388 = ((kernelContext_18->water_0->refractionDepth_0).read(vec<uint,2>(((_S387)).xy), uint(((_S387)).z)).x);
        if(_S388 <= 0.0)
        {

#line 689
            i_5 = i_5 + int(1);

#line 683
            continue;
        }

#line 683
        float3 _S389 = worldAt_0(_S379, _S380, float2(_S386) + float2(0.5) , _S388);

#line 691
        float _S390 = _S389.y;

#line 691
        if(!shoreTapUsable_0(_S390, _S385, length(_S389.xz - _S384.xz)))
        {

#line 692
            i_5 = i_5 + int(1);

#line 683
            continue;
        }

#line 694
        float weight_1 = weight_0 + 1.0;

#line 694
        heightSum_0 = heightSum_0 + _S390;

#line 694
        weight_0 = weight_1;

#line 683
        i_5 = i_5 + int(1);

#line 683
    }

#line 699
    float _S391 = max(_S378->world_0.y - heightSum_0 / weight_0, 0.0);

    return mix(_S391, max(_S391, length(_S384.xz - _S378->world_0.xz)), _S381->wall_0);
}


#line 26 "swash_coverage.h"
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
    float _S392 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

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
        source_0 = _S392;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_3);
}


#line 56
WaterFoam_0 waterFoam_1(const VertexOutput_0 thread* _S393, WaterParams_0 device* _S394, int _S395, const WaterBed_0 thread* _S396, KernelContext_0 thread* kernelContext_19)
{

#line 56
    WaterParams_0 device* _S397 = _S394+_S395;

#line 778 "water.slang"
    thread WaterFoam_0 result_6;

#line 778
    float _S398 = _S396->column_0;
    (&result_6)->filmColumn_0 = _S396->column_0;

#line 779
    float3 _S399 = _S393->color_0;
    float open_1 = saturate((_S393->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 780
    float3 _S400 = _S393->world_0;

#line 796
    float2 _S401 = _S393->world_0.xz;

#line 796
    float2 _S402 = _S401 + _S397->opticalDetail_0.yz;

#line 796
    float4 _S403 = _S397->surface_0;
    float _S404 = _S397->surface_0.y;

#line 797
    float _S405 = foamBreakup_0(_S402 * float2(1.70000004768371582)  + float2(2.0) , _S404);
    float _S406 = max(length(dfdx(_S401)), length(dfdy(_S401)));

)cy_msl",
    R"cy_msl(#line 798
    bool _S407;

    if(open_1 > 0.05999999865889549)
    {

#line 800
        _S407 = true;

#line 800
    }
    else
    {

#line 800
        if(_S396->hasBed_0)
        {

#line 800
            _S407 = _S398 < (2.0 * _S397->extinction_0.w);

#line 800
        }
        else
        {

#line 800
            _S407 = false;

#line 800
        }

#line 800
    }

#line 800
    float shore_1;
    if(_S407)
    {

#line 801
        shore_1 = foamLace_0(_S402, _S404, _S406);

#line 801
    }
    else
    {

#line 801
        shore_1 = 0.0;

#line 801
    }
    float _S408 = lacedFoam_0(smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S405), shore_1);

#line 802
    float _S409 = trailFoam_0(_S393, _S394, _S395, _S396, _S405, _S406);

    float _S410 = _S397->caustic_0.z;

#line 804
    float open_2 = mix(open_1, _S408, _S410);

#line 804
    bool _S411 = _S396->hasBed_0;

    if(_S396->hasBed_0)
    {

#line 806
        _S407 = _S398 < (2.0 * _S397->extinction_0.w);

#line 806
    }
    else
    {

#line 806
        _S407 = false;

#line 806
    }

#line 806
    float _S412;
    if(_S407)
    {

#line 807
        float _S413 = smoothedShoreColumn_0(_S393, _S394, _S395, _S396, _S406, kernelContext_19);

#line 807
        _S412 = _S413;

#line 807
    }
    else
    {

#line 807
        _S412 = _S398;

#line 807
    }

    (&result_6)->filmColumn_0 = _S412;
    if(_S411)
    {

#line 810
        _S407 = _S412 < (_S397->extinction_0.w);

#line 810
    }
    else
    {

#line 810
        _S407 = false;

#line 810
    }

#line 810
    if(_S407)
    {
        float _S414 = _S412 / _S397->extinction_0.w;
        float _S415 = smoothstep(0.00999999977648258, 0.2199999988079071, _S400.y - _S403.x);



        float _S416 = mix(0.5, (_S405 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S406));
        (&result_6)->filmColumn_0 = shoreFilm_0(_S412, _S416);

#line 818
        shore_1 = mix((1.0 - _S414) * _S405, lacedFoam_0(shoreFoam_0(_S414, _S415, _S416, _S399.z), shore_1), _S410);

#line 810
    }
    else
    {

#line 810
        shore_1 = 0.0;

#line 810
    }

#line 822
    float _S417 = max(shore_1, open_2);

#line 822
    (&result_6)->base_0 = _S417;
    (&result_6)->total_0 = max(_S417, _S409);
    return result_6;
}


#line 11 "swash_coverage.h"
float swashCoverage_0(float column_2, float foam_3)
{


    float t_0 = saturate(column_2 * 5.0);

    float film_0 = t_0 * t_0 * (3.0 - 2.0 * t_0);
    float _S418 = (1.0 - film_0) * foam_3;

#line 18
    float _S419;

#line 18
    if(t_0 < 0.10000000149011612)
    {

#line 18
        _S419 = t_0 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S419 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S418 * _S419;
}


#line 848 "water.slang"
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_20)
{

#line 848
    WaterParams_0 device* _S420 = kernelContext_20->water_0->params_0;

#line 853
    float3 normal_3 = normalize(input_1->normal_0);

#line 853
    float3 _S421 = input_1->world_0;
    float3 _S422 = normalize(kernelContext_20->push_0->eye_0.xyz - input_1->world_0);

#line 854
    float3 normal_4;
    if((dot(normal_3, _S422)) < 0.0)
    {

#line 855
        normal_4 = - normal_3;

#line 855
    }
    else
    {

#line 855
        normal_4 = normal_3;

#line 855
    }

#line 855
    float3 _S423 = microWaterNormal_0(_S420, int(0), normal_4, _S421.xz);

#line 861
    float3 _S424 = kernelContext_20->push_0->sun_0.xyz;

#line 861
    float _S425 = sunThroughClouds_0(_S421, kernelContext_20);

#line 861
    float3 _S426 = _S424 * float3(_S425) ;
    float _S427 = saturate(dot(normal_4, - kernelContext_20->push_0->light_0.xyz));


    float3 _S428 = kernelContext_20->push_0->ambient_0.xyz + _S426 * float3(saturate(- kernelContext_20->push_0->light_0.y)) ;

#line 865
    WaterBed_0 _S429 = findWaterBed_1(input_1, _S420, int(0), normal_4, _S423, kernelContext_20);

#line 865
    thread WaterBed_0 _S430 = _S429;

#line 865
    float3 _S431 = refractedRadiance_1(input_1, _S420, int(0), table_words_1, &_S430, _S426, _S428, kernelContext_20);

#line 865
    float3 _S432 = crestTransmission_0(input_1, _S420, int(0), normal_4, _S422, _S426, kernelContext_20);

#line 872
    float3 refracted_0 = _S431 + _S432;

#line 872
    float3 _S433 = detailedReflection_0(input_1, _S420, int(0), _S429.pixel_0, normal_4, _S423, _S422, kernelContext_20);

#line 872
    float _S434 = waterFresnel_1(_S420, int(0), _S423, _S422);

#line 872
    float _S435 = sunHighlight_1(_S420, int(0), normal_4, _S423, _S422, kernelContext_20);

#line 888
    float3 _S436 = _S426 * float3(_S435)  * float3(kernelContext_20->push_0->sun_0.w) ;

#line 888
    thread WaterBed_0 _S437 = _S429;

#line 888
    WaterFoam_0 _S438 = waterFoam_1(input_1, _S420, int(0), &_S437, kernelContext_20);

#line 888
    bool _S439;



    if((kernelContext_20->push_0->light_0.w) > 0.5)
    {

#line 892
        _S439 = _S429.hasBed_0;

#line 892
    }
    else
    {

#line 892
        _S439 = false;

#line 892
    }

#line 892
    if(_S439)
    {

)cy_msl",
    R"cy_msl(#line 892
        _S439 = (_S422.y) > 0.0;

#line 892
    }
    else
    {

#line 892
        _S439 = false;

#line 892
    }

#line 892
    float coverage_0;

#line 892
    if(_S439)
    {

#line 892
        coverage_0 = swashCoverage_0(_S438.filmColumn_0, saturate(_S438.total_0));

#line 892
    }
    else
    {

#line 892
        coverage_0 = 1.0;

#line 892
    }

#line 892
    thread WaterFoam_0 _S440 = _S438;

#line 892
    float3 _S441 = foamRadiance_1(&_S440, _S426, _S427, kernelContext_20);

#line 892
    float3 _S442 = tonemap_0(mix(mix(refracted_0, _S433, float3(_S434) ) + _S436, _S441, float3(_S438.total_0) ), kernelContext_20);

#line 904
    return float4(_S442, coverage_0);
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
    float _S443 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S443) / _S443, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_10, uint y_7, uint which_0)
{

    uint width_0 = uint(shape_1.x);


    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_7 * width_0 + x_10) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S444 = shape_2.x;
    float _S445 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S444 - 1.0, _S445 - 1.0));
    float _S446 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S446);
    float _S447 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S447);
    uint _S448 = min(x0_0 + 1U, uint(_S444) - 1U);
    uint _S449 = min(y0_0 + 1U, uint(_S445) - 1U);



    float3 _S450 = float3((_S446 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S448, y0_0, which_1), _S450), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S449, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S448, _S449, which_1), _S450), float3((_S447 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_2)
{
    thread CyAerialPerspective_0 result_7;
    float3 _S451 = float3(1.0) ;

#line 102
    (&result_7)->transmittance_0 = _S451;
    float3 _S452 = float3(0.0) ;

#line 103
    (&result_7)->inScattering_0 = _S452;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_1 = dot(offset_2, forward_0.xyz);

#line 110
    bool _S453;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S453 = true;

#line 111
    }
    else
    {

#line 111
        _S453 = depth_1 <= 0.0;

#line 111
    }

#line 111
    if(_S453)
    {
        return result_7;
    }



    float2 texel_1 = float2((dot(offset_2, right_0.xyz) / (depth_1 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_2, up_0.xyz) / (depth_1 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S454 = shape_3.z;

#line 122
    uint last_0 = uint(_S454) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S455 = saturate(depth_1 / max(first_0, 9.99999997475242708e-07));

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
        float _S456 = planes_1.x;


        uint _S457 = min(uint(max(pow(saturate((depth_1 - _S456) / max(planes_1.y - _S456, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S454 - 1.0, 0.0)), last_0);

#line 133
        float3 _S458 = cyAerialPlane_0(table_words_4, shape_3, _S457, texel_1, 0U);

#line 133
        float3 _S459 = cyAerialPlane_0(table_words_4, shape_3, _S457, texel_1, 1U);


        uint _S460 = _S457 + 1U;

#line 136
        uint _S461 = min(_S460, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S457));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S460));
        if(_S457 == last_0)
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
        farSlice_0 = _S461;

#line 139
        nearT_0 = _S458;

#line 139
        nearS_0 = _S459;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S451;

#line 128
        fraction_0 = _S455;

#line 128
        nearS_0 = _S452;

#line 128
    }

#line 128
    float3 _S462 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S463 = float3(fraction_0) ;

#line 143
    (&result_7)->transmittance_0 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S463);
    (&result_7)->inScattering_0 = mix(nearS_0, _S462, _S463);
    return result_7;
}


#line 254 "water.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_1, KernelContext_0 thread* kernelContext_21)
{

#line 254
    CyAerialPerspective_0 _S464 = cyAerialPerspectiveAt_0(table_words_5, bed_1 - kernelContext_21->push_0->eye_0.xyz);


    return max(stored_0 - _S464.inScattering_0, float3(0.0) ) / max(_S464.transmittance_0, float3(0.00009999999747379) );
}


#line 257
float3 refractedRadiance_2(const VertexOutput_0 thread* _S465, WaterParams_0 device* _S466, int _S467, float4 device* _S468, const WaterBed_0 thread* _S469, float3 _S470, float3 _S471, KernelContext_0 thread* kernelContext_22)
{

#line 257
    WaterParams_0 device* _S472 = _S466+_S467;

#line 577
    float3 _S473 = exp(- _S472->extinction_0.xyz * float3(_S469->path_0) );
    int3 _S474 = int3(_S469->bentPixel_0, int(0));

#line 578
    float3 _S475 = untonemap_0(((kernelContext_22->water_0->refraction_0).read(vec<uint,2>(((_S474)).xy), uint(((_S474)).z))).xyz, kernelContext_22);

#line 578
    float3 bedRadiance_2;
    if((_S469->bentDepth_0) > 0.0)
    {

#line 579
        float3 _S476 = bedBeforeAir_0(_S468, _S475, _S469->bed_0, kernelContext_22);

#line 591
        if((_S472->surface_0.z) > 0.0)
        {

#line 591
            float _S477 = causticGain_0(_S466, _S467, _S469, _S470, kernelContext_22);

#line 591
            bedRadiance_2 = _S476 * float3(_S477) ;

#line 591
        }
        else
        {

#line 591
            bedRadiance_2 = _S476;

)cy_msl",
    R"cy_msl(#line 591
        }

#line 579
    }
    else
    {

#line 579
        bedRadiance_2 = _S475;

#line 579
    }

#line 596
    return bedRadiance_2 * _S473 + (float3(1.0)  - _S473) * _S472->inScatter_0.xyz * _S471;
}


#line 262
float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_1, float3 reflected_0, float fresnel_0, float3 glitter_0, float3 foamRadiance_2, float foam_4, KernelContext_0 thread* kernelContext_23)
{
    CyAerialPerspective_0 _S478 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_23->push_0->eye_0.xyz);

#line 264
    float3 _S479 = float3((1.0 - fresnel_0)) ;

#line 271
    return mix(float3(fresnel_0)  * reflected_0 + (_S479 * refracted_1 + glitter_0) * _S478.transmittance_0 + _S479 * _S478.inScattering_0, foamRadiance_2 * _S478.transmittance_0 + _S478.inScattering_0, float3(foam_4) );
}


#line 848
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_24)
{

#line 848
    WaterParams_0 device* _S480 = kernelContext_24->water_0->params_0;

#line 848
    WaterParams_0 device* _S481 = kernelContext_24->water_0->params_0+int(0);

#line 853
    float3 normal_5 = normalize(input_2->normal_0);

#line 853
    float3 _S482 = input_2->world_0;
    float3 _S483 = normalize(kernelContext_24->push_0->eye_0.xyz - input_2->world_0);

#line 854
    float3 normal_6;
    if((dot(normal_5, _S483)) < 0.0)
    {

#line 855
        normal_6 = - normal_5;

#line 855
    }
    else
    {

#line 855
        normal_6 = normal_5;

#line 855
    }

#line 861
    float3 _S484 = kernelContext_24->push_0->sun_0.xyz;

#line 861
    float _S485 = sunThroughClouds_0(_S482, kernelContext_24);

#line 861
    float3 _S486 = _S484 * float3(_S485) ;
    float _S487 = saturate(dot(normal_6, - kernelContext_24->push_0->light_0.xyz));


    float3 _S488 = kernelContext_24->push_0->ambient_0.xyz + _S486 * float3(saturate(- kernelContext_24->push_0->light_0.y)) ;

#line 865
    WaterBed_0 _S489 = findWaterBed_0(input_2, _S480, int(0), normal_6, normal_6, kernelContext_24);

#line 865
    thread WaterBed_0 _S490 = _S489;

#line 865
    float3 _S491 = refractedRadiance_2(input_2, _S480, int(0), table_words_7, &_S490, _S486, _S488, kernelContext_24);

#line 865
    int2 _S492 = clampPixel_0(_S480, int(0), _S489.pixel_0 + int2(round(normal_6.xz * float2(_S481->viewport_0.w) )));

#line 885
    int3 _S493 = int3(_S492, int(0));

#line 885
    float3 _S494 = untonemap_0(((kernelContext_24->water_0->reflection_0).read(vec<uint,2>(((_S493)).xy), uint(((_S493)).z))).xyz, kernelContext_24);

#line 885
    float _S495 = waterFresnel_0(_S480, int(0), normal_6, _S483);

#line 885
    float _S496 = sunHighlight_0(_S480, int(0), normal_6, normal_6, _S483, kernelContext_24);


    float3 _S497 = _S486 * float3(_S496)  * float3(kernelContext_24->push_0->sun_0.w) ;

#line 888
    thread WaterBed_0 _S498 = _S489;

#line 888
    WaterFoam_0 _S499 = waterFoam_0(input_2, _S480, int(0), &_S498);

#line 888
    thread WaterFoam_0 _S500 = _S499;

#line 888
    float3 _S501 = foamRadiance_0(&_S500, _S486, _S487, kernelContext_24);

#line 888
    float3 _S502 = seenThroughAir_0(table_words_7, _S482, _S491, _S494, _S495, _S497, _S501, _S499.total_0, kernelContext_24);

#line 888
    float3 _S503 = tonemap_0(_S502, kernelContext_24);

#line 899
    return float4(_S503, 1.0);
}


#line 899
float3 refractedRadiance_3(const VertexOutput_0 thread* _S504, WaterParams_0 device* _S505, int _S506, float4 device* _S507, const WaterBed_0 thread* _S508, float3 _S509, float3 _S510, KernelContext_0 thread* kernelContext_25)
{

#line 899
    WaterParams_0 device* _S511 = _S505+_S506;

#line 899
    float _S512 = _S508->shallow_0;

#line 571
    bool _S513 = (_S508->shallow_0) > 0.0;

#line 571
    float3 bedRadiance_3;



    if(_S513)
    {

#line 575
        bedRadiance_3 = _S511->extinction_0.xyz * (float3(1.0)  - float3(_S512)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806));

#line 575
    }
    else
    {

#line 575
        bedRadiance_3 = _S511->extinction_0.xyz;

#line 575
    }

    float3 _S514 = exp(- bedRadiance_3 * float3(_S508->path_0) );
    int3 _S515 = int3(_S508->bentPixel_0, int(0));

#line 578
    float3 _S516 = untonemap_0(((kernelContext_25->water_0->refraction_0).read(vec<uint,2>(((_S515)).xy), uint(((_S515)).z))).xyz, kernelContext_25);
    if((_S508->bentDepth_0) > 0.0)
    {
        if(_S513)
        {

#line 581
            float3 _S517 = shallowBedFilter_0(_S505, _S506, float2(_S508->pixel_0) + _S508->bend_0, _S504->clip_0.z, _S508->bed_0.y, _S508->footprint_0, _S516, kernelContext_25);

#line 581
            bedRadiance_3 = mix(_S516, _S517, float3(_S512) );

#line 581
        }
        else
        {

#line 581
            bedRadiance_3 = _S516;

#line 581
        }

#line 581
        float3 _S518 = bedBeforeAir_0(_S507, bedRadiance_3, _S508->bed_0, kernelContext_25);

#line 591
        if((_S511->surface_0.z) > 0.0)
        {

#line 591
            float _S519 = causticGain_1(_S505, _S506, _S508, _S509, kernelContext_25);

#line 591
            bedRadiance_3 = _S518 * float3(_S519) ;

#line 591
        }
        else
        {

#line 591
            bedRadiance_3 = _S518;

#line 591
        }

#line 579
    }
    else
    {

#line 579
        bedRadiance_3 = _S516;

#line 579
    }

#line 596
    return bedRadiance_3 * _S514 + (float3(1.0)  - _S514) * _S511->inScatter_0.xyz * _S510;
}


#line 848
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_26)
{

#line 848
    WaterParams_0 device* _S520 = kernelContext_26->water_0->params_0;

#line 853
    float3 normal_7 = normalize(input_3->normal_0);

#line 853
    float3 _S521 = input_3->world_0;
    float3 _S522 = normalize(kernelContext_26->push_0->eye_0.xyz - input_3->world_0);

#line 854
    float3 normal_8;
    if((dot(normal_7, _S522)) < 0.0)
    {

#line 855
        normal_8 = - normal_7;

#line 855
    }
    else
    {

#line 855
        normal_8 = normal_7;

#line 855
    }

#line 855
    float3 _S523 = microWaterNormal_0(_S520, int(0), normal_8, _S521.xz);

#line 861
    float3 _S524 = kernelContext_26->push_0->sun_0.xyz;

#line 861
    float _S525 = sunThroughClouds_0(_S521, kernelContext_26);

#line 861
    float3 _S526 = _S524 * float3(_S525) ;
    float _S527 = saturate(dot(normal_8, - kernelContext_26->push_0->light_0.xyz));


    float3 _S528 = kernelContext_26->push_0->ambient_0.xyz + _S526 * float3(saturate(- kernelContext_26->push_0->light_0.y)) ;

#line 865
    WaterBed_0 _S529 = findWaterBed_1(input_3, _S520, int(0), normal_8, _S523, kernelContext_26);

#line 865
    thread WaterBed_0 _S530 = _S529;

#line 865
    float3 _S531 = refractedRadiance_3(input_3, _S520, int(0), table_words_8, &_S530, _S526, _S528, kernelContext_26);

#line 865
    float3 _S532 = crestTransmission_0(input_3, _S520, int(0), normal_8, _S522, _S526, kernelContext_26);

#line 872
    float3 refracted_2 = _S531 + _S532;

#line 872
    float3 _S533 = detailedReflection_0(input_3, _S520, int(0), _S529.pixel_0, normal_8, _S523, _S522, kernelContext_26);

#line 872
    float _S534 = waterFresnel_1(_S520, int(0), _S523, _S522);

)cy_msl",
    R"cy_msl(#line 872
    float _S535 = sunHighlight_1(_S520, int(0), normal_8, _S523, _S522, kernelContext_26);

#line 888
    float3 _S536 = _S526 * float3(_S535)  * float3(kernelContext_26->push_0->sun_0.w) ;

#line 888
    thread WaterBed_0 _S537 = _S529;

#line 888
    WaterFoam_0 _S538 = waterFoam_1(input_3, _S520, int(0), &_S537, kernelContext_26);

#line 888
    bool _S539;



    if((kernelContext_26->push_0->light_0.w) > 0.5)
    {

#line 892
        _S539 = _S529.hasBed_0;

#line 892
    }
    else
    {

#line 892
        _S539 = false;

#line 892
    }

#line 892
    if(_S539)
    {

#line 892
        _S539 = (_S522.y) > 0.0;

#line 892
    }
    else
    {

#line 892
        _S539 = false;

#line 892
    }

#line 892
    float coverage_1;

#line 892
    if(_S539)
    {

#line 892
        coverage_1 = swashCoverage_0(_S538.filmColumn_0, saturate(_S538.total_0));

#line 892
    }
    else
    {

#line 892
        coverage_1 = 1.0;

#line 892
    }

#line 892
    thread WaterFoam_0 _S540 = _S538;

#line 892
    float3 _S541 = foamRadiance_1(&_S540, _S526, _S527, kernelContext_26);

#line 892
    float3 _S542 = seenThroughAir_0(table_words_8, _S521, refracted_2, _S533, _S534, _S536, _S541, _S538.total_0, kernelContext_26);

#line 892
    float3 _S543 = tonemap_0(_S542, kernelContext_26);

#line 899
    return float4(_S543, coverage_1);
}


#line 28 "../../../src/rendering/shaders/cy/underwater.slang"
float3 cyThroughWater_0(float3 source_1, float3 extinction_1, float3 background_0, float metres_0)
{
    float3 _S544 = exp(- max(extinction_1, float3(0.0) ) * float3(max(metres_0, 0.0)) );
    return background_0 * _S544 + (float3(1.0)  - _S544) * source_1;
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
    float3 normal_9 [[user(TEXCOORD_1)]];
    float3 color_1 [[user(TEXCOORD_2)]];
};


#line 60
int2 submergedLookup_0(WaterParams_0 device* _S545, int _S546, float3 _S547, int2 _S548, KernelContext_0 thread* kernelContext_27)
{

#line 60
    WaterParams_0 device* _S549 = _S545+_S546;

#line 909 "water.slang"
    float4 _S550 = float4(_S547, 1.0);
    float _S551 = dot(kernelContext_27->push_0->row3_0, _S550);
    if(_S551 <= 0.00100000004749745)
    {

#line 912
        return _S548;
    }
    float2 _S552 = float2(dot(kernelContext_27->push_0->row0_0, _S550), dot(kernelContext_27->push_0->row1_0, _S550)) / float2(_S551)  * float2(0.5, -0.5) + float2(0.5) ;

#line 914
    bool _S553;
    if(any(_S552 < (float2(0.0) )))
    {

#line 915
        _S553 = true;

#line 915
    }
    else
    {

#line 915
        _S553 = any(_S552 >= (float2(1.0) ));

#line 915
    }

#line 915
    if(_S553)
    {

#line 916
        return _S548;
    }

#line 916
    int2 _S554 = clampPixel_0(_S545, _S546, int2(_S552 * _S549->viewport_0.xy));
    return _S554;
}


#line 917
float4 shadeSubmergedSurface_0(const VertexOutput_0 thread* _S555, WaterParams_0 device* _S556, int _S557, KernelContext_0 thread* kernelContext_28)
{

#line 917
    WaterParams_0 device* _S558 = _S556+_S557;

#line 917
    float3 _S559 = _S555->world_0;

#line 923
    float3 _S560 = normalize(_S555->world_0 - kernelContext_28->push_0->eye_0.xyz);
    float3 normal_10 = normalize(_S555->normal_0);

#line 924
    float3 normal_11;
    if((dot(normal_10, _S560)) > 0.0)
    {

#line 925
        normal_11 = - normal_10;

#line 925
    }
    else
    {

#line 925
        normal_11 = normal_10;

#line 925
    }

    float _S561 = saturate(- dot(normal_11, _S560));

#line 927
    float4 _S562 = _S558->dive_0;
    float _S563 = _S558->dive_0.w;
    float _S564 = 1.0 - _S563 * _S563 * (1.0 - _S561 * _S561);
    int2 _S565 = int2(_S555->clip_0.xy);
    float _S566 = length(_S559 - kernelContext_28->push_0->eye_0.xyz);
    float _S567 = max(12.0, _S566 * 2.0);
    float3 _S568 = kernelContext_28->push_0->sun_0.xyz;

#line 933
    float _S569 = sunThroughClouds_0(_S559, kernelContext_28);
    float3 _S570 = _S558->inScatter_0.xyz * (kernelContext_28->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (_S568 * float3(_S569)  * float3(saturate(- kernelContext_28->push_0->light_0.y)) )) * float3(_S562.z) ;

#line 934
    float3 _S571 = float3(_S567) ;

#line 934
    int2 _S572 = submergedLookup_0(_S556, _S557, _S559 + reflect(_S560, normal_11) * _S571, _S565, kernelContext_28);



    int3 _S573 = int3(_S572, int(0));

#line 938
    float _S574 = ((kernelContext_28->water_0->refractionDepth_0).read(vec<uint,2>(((_S573)).xy), uint(((_S573)).z)).x);

#line 938
    float3 reflected_1;

    if(_S574 > 0.0)
    {

#line 940
        float3 _S575 = worldAt_0(_S556, _S557, float2(_S572) + float2(0.5) , _S574);


        if((_S575.y) < (_S559.y))
        {

#line 943
            float3 _S576 = untonemap_0(((kernelContext_28->water_0->refraction_0).read(vec<uint,2>(((_S573)).xy), uint(((_S573)).z))).xyz, kernelContext_28);

#line 943
            reflected_1 = cyThroughWater_0(_S570, _S558->extinction_0.xyz, _S576, length(_S575 - _S559));

#line 943
        }
        else
        {

#line 943
            reflected_1 = _S570;

#line 943
        }

#line 940
    }
    else
    {

#line 940
        reflected_1 = _S570;

#line 940
    }

#line 940
    float3 background_1;

#line 951
    if(_S564 > 0.0)
    {
        float _S577 = sqrt(_S564);
        float _S578 = _S563 * _S561;

#line 954
        float _S579 = _S578 - _S577;

#line 954
        int2 _S580 = submergedLookup_0(_S556, _S557, _S559 + (float3(_S563)  * _S560 + float3(_S579)  * normal_11) * _S571, _S565, kernelContext_28);

        int3 _S581 = int3(_S580, int(0));

#line 956
        float3 _S582 = untonemap_0(((kernelContext_28->water_0->reflection_0).read(vec<uint,2>(((_S581)).xy), uint(((_S581)).z))).xyz, kernelContext_28);
        float _S583 = _S579 / max(_S578 + _S577, 0.00000999999974738);
        float _S584 = _S563 * _S577;

#line 958
        float _S585 = (_S561 - _S584) / max(_S561 + _S584, 0.00000999999974738);

#line 958
        background_1 = mix(_S582, reflected_1, float3(saturate(0.5 * (_S583 * _S583 + _S585 * _S585))) );

)cy_msl",
    R"cy_msl(#line 951
    }
    else
    {

#line 951
        background_1 = reflected_1;

#line 951
    }

#line 951
    float3 _S586 = tonemap_0(mix(background_1, cyThroughWater_0(_S570, _S558->extinction_0.xyz, background_1, _S566), float3(smoothstep(0.0, 1.0, _S562.x)) ), kernelContext_28);

#line 966
    return float4(_S586, 1.0);
}


[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S587 [[stage_in]], float4 clip_1 [[position]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 970
    thread KernelContext_0 kernelContext_29;

#line 970
    (&kernelContext_29)->water_0 = water_1;

#line 970
    (&kernelContext_29)->push_0 = push_1;

#line 970
    (&kernelContext_29)->cloudShadow_0 = cloudShadow_1;

#line 970
    WaterParams_0 device* _S588 = water_1->params_0;

#line 970
    bool _S589;


    if(((water_1->params_0+int(0))->dive_0.y) > 0.0)
    {

#line 973
        _S589 = (_S587.world_3.y) >= ((&kernelContext_29)->push_0->eye_0.y);

#line 973
    }
    else
    {

#line 973
        _S589 = false;

#line 973
    }

#line 973
    if(_S589)
    {

#line 973
        thread VertexOutput_0 _S590;

#line 973
        (&_S590)->clip_0 = clip_1;

#line 973
        (&_S590)->world_0 = _S587.world_3;

#line 973
        (&_S590)->normal_0 = _S587.normal_9;

#line 973
        (&_S590)->color_0 = _S587.color_1;

#line 973
        float4 _S591 = shadeSubmergedSurface_0(&_S590, _S588, int(0), &kernelContext_29);

#line 973
        pixelOutput_0 _S592 = { _S591 };
        return _S592;
    }

#line 974
    float4 device* table_words_10 = (&kernelContext_29)->cloudShadow_0->aerial_0;



    bool _S593 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 978
    float4 _S594;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S593)
        {

#line 981
            thread VertexOutput_0 _S595;

#line 981
            (&_S595)->clip_0 = clip_1;

#line 981
            (&_S595)->world_0 = _S587.world_3;

#line 981
            (&_S595)->normal_0 = _S587.normal_9;

#line 981
            (&_S595)->color_0 = _S587.color_1;

#line 981
            float4 _S596 = shadeWater_3(&_S595, table_words_10, &kernelContext_29);

#line 981
            _S594 = _S596;

#line 981
        }
        else
        {

#line 981
            thread VertexOutput_0 _S597;

#line 981
            (&_S597)->clip_0 = clip_1;

#line 981
            (&_S597)->world_0 = _S587.world_3;

#line 981
            (&_S597)->normal_0 = _S587.normal_9;

#line 981
            (&_S597)->color_0 = _S587.color_1;

#line 981
            float4 _S598 = shadeWater_2(&_S597, table_words_10, &kernelContext_29);

#line 981
            _S594 = _S598;

#line 981
        }

#line 981
        pixelOutput_0 _S599 = { _S594 };

#line 981
        return _S599;
    }
    if(_S593)
    {

#line 983
        thread VertexOutput_0 _S600;

#line 983
        (&_S600)->clip_0 = clip_1;

#line 983
        (&_S600)->world_0 = _S587.world_3;

#line 983
        (&_S600)->normal_0 = _S587.normal_9;

#line 983
        (&_S600)->color_0 = _S587.color_1;

#line 983
        float4 _S601 = shadeWater_1(&_S600, table_words_10, &kernelContext_29);

#line 983
        _S594 = _S601;

#line 983
    }
    else
    {

#line 983
        thread VertexOutput_0 _S602;

#line 983
        (&_S602)->clip_0 = clip_1;

#line 983
        (&_S602)->world_0 = _S587.world_3;

#line 983
        (&_S602)->normal_0 = _S587.normal_9;

#line 983
        (&_S602)->color_0 = _S587.color_1;

#line 983
        float4 _S603 = shadeWater_0(&_S602, table_words_10, &kernelContext_29);

#line 983
        _S594 = _S603;

#line 983
    }

#line 983
    pixelOutput_0 _S604 = { _S594 };

#line 983
    return _S604;
}

)cy_msl");

}  // namespace cy::sample::world
