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

/// water_fragment.metal, 93592 bytes.
inline const auto kWaterFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 195 "water.slang"
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_0;
    float3 normal_0;
    float3 color_0;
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


#line 792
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


#line 99 "../../../src/rendering/shaders/cy/field.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 99
struct KernelContext_0
{
    WaterSurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
    WaterCloudShadow_default_0 constant* cloudShadow_0;
};


#line 142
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
        uint base_0 = 16U + middle_0 * 4U;
        uint entryLayer_0 = image_words_2[base_0];
        int entryX_0 = (as_type<int>((image_words_2[base_0 + 1U])));
        int entryZ_0 = (as_type<int>((image_words_2[base_0 + 2U])));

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

)cy_msl",
    R"cy_msl(#line 293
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
            *payloadWords_0 = image_words_2[base_0 + 3U];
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

)cy_msl",
    R"cy_msl(#line 187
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

)cy_msl",
    R"cy_msl(#line 449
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


float4 cyFieldCombine_0(uint rule_1, float4 base_1, float4 delta_0, uint components_1)
{
    thread float4 out_1 = base_1;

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
                out_1[index_3] = base_1[_S41] + delta_0[_S42];

#line 510
            }
            else
            {

                if(rule_1 == 2U)
                {
                    out_1[index_3] = base_1[_S41] * delta_0[_S42];

#line 514
                }
                else
                {

#line 514
                    float _S43;



                    if(rule_1 == 3U)
                    {
                        if((base_1[_S41]) > (delta_0[_S42]))
                        {

#line 520
                            _S43 = base_1[_S41];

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
                            if((base_1[_S41]) < (delta_0[_S42]))
                            {

)cy_msl",
    R"cy_msl(#line 524
                                _S43 = base_1[_S41];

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
    thread float4 base_2 = _S44;
    thread float4 delta_1 = _S44;

#line 550
    thread CyFieldHeader_0 _S46 = _S45;

#line 550
    bool _S47 = cyFieldSampleLayer_0(image_words_9, &_S46, 0U, x_3, y_2, z_3, &base_2);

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
            base_2[index_4] = _S45.defaults_0[index_4];

#line 560
            index_4 = index_4 + 1U;

#line 560
        }

#line 558
    }

#line 565
    if(!_S49)
    {
        (&answer_0)->value_0 = base_2;
        return answer_0;
    }
    (&answer_0)->value_0 = cyFieldCombine_0(_S45.rule_0, base_2, delta_1, _S45.components_0);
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
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_0)
{
    float4 placement_1 = kernelContext_0->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 245
    float _S53 = cyCloudShadowAtImage_0(kernelContext_0->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S53;
}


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


#line 230
float3 untonemap_0(float3 display_0, KernelContext_0 thread* kernelContext_1)
{
    if((kernelContext_1->push_0->ambient_0.w) > 0.0)
    {
        return display_0 / float3(kernelContext_1->push_0->ambient_0.w) ;
    }
    float3 _S63 = min(pow(saturate(display_0), float3(2.20000004768371582) ), float3(0.99900001287460327) );
    return _S63 / (float3(1.0)  - _S63);
}


#line 7394 "hlsl.meta.slang"
float causticFocus_0(WaterParams_0 device* _S64, int _S65, float2 _S66, float _S67, float _S68)
{

#line 7394
    WaterParams_0 device* _S69 = _S64+_S65;

#line 7394
    float4 _S70 = _S69->caustic_0;

#line 336 "water.slang"
    uint _S71 = min(uint(_S69->caustic_0.x), 16U);

#line 336
    uint index_5 = 0U;

#line 336
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 337
        if(index_5 < _S71)
        {
        }
        else
        {

#line 337
            break;
        }


        float _S72 = _S69->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S72 * _S68 * 0.63661974668502808) * _S69->trains_0[index_5].w * _S72 * _S72 * cos(dot(_S69->trains_0[index_5].xy, _S66) * _S72 + _S69->phases_0[index_5 / 4U][index_5 % 4U]);

#line 337
        index_5 = index_5 + 1U;

#line 337
        laplacian_0 = laplacian_1;

#line 337
    }

#line 346
    return min(1.0 / max(abs(1.0 + _S67 * _S69->surface_0.w * laplacian_0), 0.00009999999747379), _S70.y);
}


#line 15 "../../../src/rendering/shaders/cy/noise.slang"
uint3 hashPcg3d_0(uint3 value_5)
{
    uint3 _S73 = value_5 * uint3(1664525U)  + uint3(1013904223U) ;

#line 17
    thread uint3 v_1 = _S73;
    v_1.x = v_1.x + _S73.y * _S73.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    uint3 _S74 = v_1 ^ (v_1 >> (uint3(16U) ));

)cy_msl",
    R"cy_msl(#line 21
    v_1 = _S74;
    v_1.x = v_1.x + _S74.y * _S74.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}


#line 36
float valueNoise_0(float3 position_0)
{
    float3 _S75 = floor(position_0);
    float3 _S76 = position_0 - _S75;
    float3 _S77 = _S76 * _S76 * (float3(3.0)  - float3(2.0)  * _S76);
    uint3 _S78 = uint3(int3(_S75) + int3(int(1024)) );

#line 41
    uint corner_0 = 0U;

#line 41
    float result_1 = 0.0;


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
        uint3 _S79 = uint3(corner_0 & 1U, (corner_0 >> 1U) & 1U, (corner_0 >> 2U) & 1U);

        float3 _S80 = mix(float3(1.0)  - _S77, _S77, float3(_S79));
        float result_2 = result_1 + float((hashPcg3d_0(_S78 + _S79).x) >> 8U) * 5.9604644775390625e-08 * _S80.x * _S80.y * _S80.z;

#line 44
        corner_0 = corner_0 + 1U;

#line 44
        result_1 = result_2;

#line 44
    }

#line 51
    return result_1;
}


#line 351 "water.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 218
float3 tonemap_0(float3 radiance_0, KernelContext_0 thread* kernelContext_2)
{
    if((kernelContext_2->push_0->ambient_0.w) > 0.0)
    {
        return min(radiance_0 * float3(kernelContext_2->push_0->ambient_0.w) , float3(65504.0) );
    }

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
}


#line 463
float4 shadeWater_0(const VertexOutput_0 thread* input_0, float4 device* table_words_0, KernelContext_0 thread* kernelContext_3)
{

#line 463
    WaterParams_0 device* _S81 = kernelContext_3->water_0->params_0;

#line 463
    WaterParams_0 device* _S82 = kernelContext_3->water_0->params_0+int(0);

#line 468
    float3 normal_1 = normalize(input_0->normal_0);

#line 468
    float3 _S83 = input_0->world_0;
    float3 _S84 = normalize(kernelContext_3->push_0->eye_0.xyz - input_0->world_0);

#line 469
    float3 normal_2;
    if((dot(normal_1, _S84)) < 0.0)
    {

#line 470
        normal_2 = - normal_1;

#line 470
    }
    else
    {

#line 470
        normal_2 = normal_1;

#line 470
    }

#line 478
    float3 _S85 = kernelContext_3->push_0->sun_0.xyz;

#line 478
    float _S86 = sunThroughClouds_0(_S83, kernelContext_3);

#line 478
    float3 _S87 = _S85 * float3(_S86) ;
    float _S88 = saturate(dot(normal_2, - kernelContext_3->push_0->light_0.xyz));


    float3 _S89 = kernelContext_3->push_0->ambient_0.xyz + _S87 * float3(saturate(- kernelContext_3->push_0->light_0.y)) ;

#line 482
    float4 _S90 = input_0->clip_0;

#line 488
    int2 _S91 = int2(input_0->clip_0.xy);
    int3 _S92 = int3(_S91, int(0));

#line 489
    float _S93 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S92)).xy), uint(((_S92)).z)).x);
    bool _S94 = _S93 > 0.0;

#line 490
    float2 _S95 = float2(0.5) ;

#line 490
    float3 _S96 = worldAt_0(_S81, int(0), float2(_S91) + _S95, _S93);

#line 490
    float shore_0;

    if(_S94)
    {

#line 492
        shore_0 = max(_S83.y - _S96.y, 0.0);

#line 492
    }
    else
    {

#line 492
        shore_0 = 10000.0;

#line 492
    }

    float2 _S97 = _S96.xz;

#line 494
    float _S98 = max(length(dfdx(_S97)), length(dfdy(_S97)));

#line 499
    float2 _S99 = normal_2.xz;

#line 499
    float4 _S100 = _S82->viewport_0;

#line 499
    int2 _S101 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S82->viewport_0.z)  * float2(saturate(shore_0 * 0.5)) )));



    int3 _S102 = int3(_S101, int(0));

#line 503
    float bentDepth_0 = ((kernelContext_3->water_0->refractionDepth_0).read(vec<uint,2>(((_S102)).xy), uint(((_S102)).z)).x);

#line 503
    bool _S103;
    if(bentDepth_0 > (_S90.z))
    {

#line 504
        _S103 = true;

#line 504
    }
    else
    {

#line 504
        if(_S94)
        {

#line 504
            _S103 = bentDepth_0 <= 0.0;

#line 504
        }
        else
        {

#line 504
            _S103 = false;

#line 504
        }

#line 504
    }

#line 504
    float bentDepth_1;

#line 504
    int2 bentPixel_0;

#line 504
    if(_S103)
    {

#line 504
        bentPixel_0 = _S91;

#line 504
        bentDepth_1 = _S93;

#line 504
    }
    else
    {

#line 504
        bentPixel_0 = _S101;

#line 504
        bentDepth_1 = bentDepth_0;

#line 504
    }

#line 504
    float3 _S104 = worldAt_0(_S81, int(0), float2(bentPixel_0) + _S95, bentDepth_1);

#line 510
    bool _S105 = bentDepth_1 > 0.0;

#line 510
    if(_S105)
    {

#line 510
        bentDepth_1 = length(_S104 - _S83);

#line 510
    }
    else
    {

#line 510
        bentDepth_1 = 10000.0;

#line 510
    }

#line 510
    float4 _S106 = _S82->extinction_0;



    float3 _S107 = exp(- _S82->extinction_0.xyz * float3(bentDepth_1) );

#line 524
    int3 _S108 = int3(bentPixel_0, int(0));

#line 524
    float3 _S109 = untonemap_0(((kernelContext_3->water_0->refraction_0).read(vec<uint,2>(((_S108)).xy), uint(((_S108)).z))).xyz, kernelContext_3);

#line 524
    float4 _S110 = _S82->surface_0;

#line 535
    float _S111 = _S82->surface_0.z;

#line 535
    if(_S111 > 0.0)
    {

#line 535
        _S103 = _S105;

#line 535
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 535
        _S103 = false;

#line 535
    }

#line 535
    float3 bedRadiance_0;

#line 535
    if(_S103)
    {


        float _S112 = max(_S110.x - _S104.y, 0.0);
        float3 _S113 = _S87 * float3(saturate(- kernelContext_3->push_0->light_0.y)) ;
        float3 _S114 = float3(1.0) ;

#line 541
        float _S115 = dot(_S113, _S114) / max(dot(_S113 + kernelContext_3->push_0->ambient_0.xyz, _S114), 9.99999997475242708e-07);
        float _S116 = exp(- _S106.y * _S112);

#line 542
        float _S117 = causticFocus_0(_S81, int(0), _S104.xz, _S112, _S98);

#line 542
        bedRadiance_0 = _S109 * float3((1.0 + _S111 * _S115 * _S116 * (_S117 - 1.0))) ;

#line 535
    }
    else
    {

#line 535
        bedRadiance_0 = _S109;

#line 535
    }

#line 535
    float4 _S118 = _S82->inScatter_0;

#line 558
    float3 refracted_0 = bedRadiance_0 * _S107 + (float3(1.0)  - _S107) * _S82->inScatter_0.xyz * _S89;

#line 558
    int2 _S119 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S100.w) )));

#line 621
    int3 _S120 = int3(_S119, int(0));

#line 621
    float3 _S121 = untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S120)).xy), uint(((_S120)).z))).xyz, kernelContext_3);

    float _S122 = _S118.w;

#line 651
    float3 lit_0 = mix(refracted_0, _S121, float3((_S122 + (1.0 - _S122) * pow(1.0 - saturate(dot(normal_2, _S84)), 5.0))) ) + _S87 * float3(pow(saturate(dot(normal_2, normalize(- kernelContext_3->push_0->light_0.xyz + _S84))), 120.0))  * float3(kernelContext_3->push_0->sun_0.w) ;

#line 657
    float _S123 = _S106.w;

#line 657
    if(_S123 > 0.0)
    {

#line 657
        _S103 = _S94;

#line 657
    }
    else
    {

#line 657
        _S103 = false;

#line 657
    }

#line 657
    if(_S103)
    {

#line 657
        shore_0 = saturate(1.0 - shore_0 / _S123) * foamBreakup_0(_S83.xz, _S110.y);

#line 657
    }
    else
    {

#line 657
        shore_0 = 0.0;

#line 657
    }

#line 662
    float open_0 = saturate((input_0->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 662
    float3 _S124 = tonemap_0(mix(lit_0, float3(0.89999997615814209)  * (kernelContext_3->push_0->ambient_0.xyz + _S87 * float3(_S88) ), float3(max(max(shore_0, open_0), 0.0)) ), kernelContext_3);

#line 724
    return float4(_S124, 1.0);
}


#line 13885 "hlsl.meta.slang"
float3 microWaterNormal_0(WaterParams_0 device* _S125, int _S126, float3 _S127, float2 _S128)
{

#line 13885
    WaterParams_0 device* _S129 = _S125+_S126;

#line 362 "water.slang"
    float2 _S130 = dfdx(_S128);
    float2 _S131 = dfdy(_S128);
    float2 _S132 = float2(0.0) ;

#line 364
    uint i_0 = 0U;

#line 364
    float2 slope_0 = _S132;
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

        float2 _S133 = _S129->ripples_0[i_0].xy;


        float2 slope_1 = slope_0 + normalize(_S133) * float2((cos(dot(_S133, _S128) + _S129->ripples_0[i_0].z) * _S129->ripples_0[i_0].w * (1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(_S133, _S130)), abs(dot(_S133, _S131))))))) ;

#line 365
        i_0 = i_0 + 1U;

#line 365
        slope_0 = slope_1;

#line 365
    }

#line 365
    float _S134;

#line 374
    if((_S127.y) < 0.0)
    {

#line 374
        _S134 = -1.0;

#line 374
    }
    else
    {

#line 374
        _S134 = 1.0;

#line 374
    }
    return normalize(_S127 - float3(slope_0.x, 0.0, slope_0.y) * float3((_S134 * _S129->caustic_0.z)) );
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S135, int _S136, float2 _S137, float _S138, float _S139, float _S140, float3 _S141, KernelContext_0 thread* kernelContext_4)
{

#line 9081
    WaterParams_0 device* _S142 = _S135+_S136;

#line 295 "water.slang"
    float2 _S143 = clamp(_S137, float2(0.0) , _S142->viewport_0.xy - float2(1.0) );
    int2 _S144 = int2(floor(_S143));
    float2 _S145 = fract(_S143);
    float _S146 = clamp(0.34999999403953552 + _S140, 0.34999999403953552, 1.29999995231628418);
    float3 _S147 = float3(0.0) ;

#line 299
    int y_4 = int(0);

#line 299
    float3 sum_0 = _S147;

#line 299
    float total_0 = 0.0;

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
        float total_1 = total_0;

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
            int2 _S148 = clampPixel_0(_S135, _S136, _S144 + int2(x_5, y_4));


            int3 _S149 = int3(_S148, int(0));

#line 306
            float _S150 = ((kernelContext_4->water_0->refractionDepth_0).read(vec<uint,2>(((_S149)).xy), uint(((_S149)).z)).x);

#line 306
            bool _S151;
            if(_S150 <= 0.0)
            {

#line 307
                _S151 = true;

#line 307
            }
            else
            {

#line 307
                _S151 = _S150 > _S138;

#line 307
            }

#line 307
            if(_S151)
            {

#line 308
                x_5 = x_5 + int(1);

#line 303
                continue;
            }

#line 303
            float3 _S152 = worldAt_0(_S135, _S136, float2(_S148) + float2(0.5) , _S150);

#line 309
            float _S153 = _S152.y;
            if(_S153 > (_S142->surface_0.x + 0.05999999865889549))
            {

#line 311
                x_5 = x_5 + int(1);

#line 303
                continue;
            }

#line 312
            float _S154 = 1.0 - smoothstep(0.10000000149011612, _S146, abs(_S153 - _S139));

#line 312
            float _S155;
            if(x_5 == int(0))
            {

#line 313
                _S155 = 1.0 - _S145.x;

)cy_msl",
    R"cy_msl(#line 313
            }
            else
            {

#line 313
                _S155 = _S145.x;

#line 313
            }

#line 313
            float _S156;

#line 313
            if(y_4 == int(0))
            {

#line 313
                _S156 = 1.0 - _S145.y;

#line 313
            }
            else
            {

#line 313
                _S156 = _S145.y;

#line 313
            }

#line 313
            float _S157 = _S155 * _S156 * _S154;

#line 313
            float3 _S158 = untonemap_0(((kernelContext_4->water_0->refraction_0).read(vec<uint,2>(((_S149)).xy), uint(((_S149)).z))).xyz, kernelContext_4);

            float total_2 = total_1 + _S157;

#line 315
            sum_1 = sum_1 + float3(_S157)  * _S158;

#line 315
            total_1 = total_2;

#line 303
            x_5 = x_5 + int(1);

#line 303
        }

#line 301
        y_4 = y_4 + int(1);

#line 301
        sum_0 = sum_1;

#line 301
        total_0 = total_1;

#line 301
    }

#line 318
    if(total_0 > 0.00999999977648258)
    {

#line 318
        sum_0 = sum_0 / float3(total_0) ;

#line 318
    }
    else
    {

#line 318
        sum_0 = _S141;

#line 318
    }

#line 318
    return sum_0;
}


#line 381
float2 boundedReflectionOffset_0(float2 pixel_0, float2 extent_0, float2 offset_1)
{

    float2 _S159 = min(float2(1.0) , float2(0.5)  * select(extent_0 - float2(1.0)  - pixel_0, pixel_0, offset_1 < (float2(0.0) )) / max(abs(offset_1), float2(0.00000999999974738) ));
    return offset_1 * (_S159 * (float2(2.0)  - _S159));
}


#line 420
float3 filteredWaterReflection_0(WaterParams_0 device* _S160, int _S161, float2 _S162, float _S163, float _S164, KernelContext_0 thread* kernelContext_5)
{

#line 420
    WaterParams_0 device* _S165 = _S160+_S161;

#line 420
    float4 _S166 = _S165->viewport_0;

#line 420
    float2 _S167 = float2(1.0) ;

#line 396
    float2 _S168 = clamp(_S162, float2(0.0) , _S165->viewport_0.xy - _S167);
    int2 _S169 = int2(floor(_S168 + float2(0.5) ));
    float _S170 = _S165->caustic_0.z;

#line 398
    float2 _S171 = _S167 / (_S167 + float2((_S170 * _S163))  * float2(0.5, 0.41999998688697815));
    float2 _S172 = _S168 - float2(_S169);
    float3 _S173 = float3(0.0) ;

#line 400
    int y_5 = int(-1);

#line 400
    float3 radiance_1 = _S173;

#line 400
    float total_3 = 0.0;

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
            int2 _S174 = int2(x_6, y_5);
            float2 _S175 = saturate(_S167 - abs(float2(_S174) - _S172) * _S171);
            float _S176 = _S175.x * _S175.y;

#line 408
            int2 _S177 = clampPixel_0(_S160, _S161, _S169 + _S174);

            int3 _S178 = int3(_S177, int(0));

#line 410
            float3 _S179 = untonemap_0(((kernelContext_5->water_0->reflection_0).read(vec<uint,2>(((_S178)).xy), uint(((_S178)).z))).xyz, kernelContext_5);

#line 410
            float3 radiance_2 = radiance_1 + float3(_S176)  * _S179;
            float total_4 = total_3 + _S176;

#line 404
            x_6 = x_6 + int(1);

#line 404
            radiance_1 = radiance_2;

#line 404
            total_3 = total_4;

#line 404
        }

#line 402
        y_5 = y_5 + int(1);

#line 402
    }

#line 414
    float3 _S180 = radiance_1 / float3(max(total_3, 0.00009999999747379)) ;

#line 419
    float2 _S181 = float2(((3.0 + 39.0 * _S164) * (0.34999999403953552 + 0.64999997615814209 * _S163) * (_S166.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S182 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 420
    uint i_1 = 0U;

#line 420
    float3 farRadiance_0 = _S173;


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
        float2 _S183 = _S182[i_1] * _S181;

#line 425
        int2 _S184 = clampPixel_0(_S160, _S161, int2(round(_S168 + _S183)));

#line 425
        int2 _S185 = clampPixel_0(_S160, _S161, int2(round(_S168 - _S183)));


        int3 _S186 = int3(_S184, int(0));

#line 428
        float3 _S187 = untonemap_0(((kernelContext_5->water_0->reflection_0).read(vec<uint,2>(((_S186)).xy), uint(((_S186)).z))).xyz, kernelContext_5);

#line 428
        float3 farRadiance_1 = farRadiance_0 + _S187;
        int3 _S188 = int3(_S185, int(0));

#line 429
        float3 _S189 = untonemap_0(((kernelContext_5->water_0->reflection_0).read(vec<uint,2>(((_S188)).xy), uint(((_S188)).z))).xyz, kernelContext_5);

#line 429
        float3 farRadiance_2 = farRadiance_1 + _S189;

#line 423
        i_1 = i_1 + 1U;

#line 423
        farRadiance_0 = farRadiance_2;

#line 423
    }

#line 432
    return mix(_S180, farRadiance_0 * float3(0.125) , float3((_S170 * smoothstep(0.05000000074505806, 0.43000000715255737, _S164) * (0.51999998092651367 + 0.43000000715255737 * _S163))) );
}


#line 15029 "hlsl.meta.slang"
float3 oceanSkyProbe_0(WaterParams_0 device* _S190, int _S191, float3 _S192, float _S193)
{

#line 15029
    WaterParams_0 device* _S194 = _S190+_S191;

#line 439 "water.slang"
    float _S195 = mix(clamp(_S192.y, -1.0, 1.0), 0.27000001072883606, _S193 * _S193);


    return mix(mix(_S194->probeHorizon_0.xyz, _S194->probeZenith_0.xyz, float3(sqrt(max(0.0, _S195))) ), _S194->probeGround_0.xyz, float3(saturate(- _S195)) );
}



float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S196 = roughness_0 * roughness_0;

    float _S197 = _S196 / max(_S196, 1.0 - (1.0 - _S196) * normalDotHalf_0 * normalDotHalf_0);
    return _S197 * _S197;
}


#line 26 "swash_coverage.h"
float shoreFilm_0(float column_0, float grain_0)
{

#line 26
    float tip_0;
    if(column_0 < 0.20000000298023224)
    {

#line 27
        tip_0 = 1.0 - 5.0 * column_0;

#line 27
    }
    else
    {

#line 27
        tip_0 = 0.0;

)cy_msl",
    R"cy_msl(#line 27
    }
    return column_0 * (1.0 - 0.85000002384185791 * tip_0 * tip_0 * (1.0 - grain_0));
}


#line 40
float shoreRamp_0(float lo_0, float hi_0, float x_7)
{

#line 41
    return smoothstep(lo_0, hi_0, x_7);
}

float shoreFoam_0(float depth_0, float crest_0, float grain_1, float coastalTag_0)
{

    float front_0 = 0.03500000014901161 + 0.11999999731779099 * grain_1;
    float wet_0 = shoreRamp_0(0.0, 0.02500000037252903, depth_0);
    float edge_0 = 1.0 - shoreRamp_0(front_0, front_0 + 0.18000000715255737 + 0.20000000298023224 * crest_0, depth_0);
    float lace_0 = shoreRamp_0(0.2800000011920929, 0.75999999046325684, grain_1 + 0.15000000596046448 * crest_0 - 0.40000000596046448 * depth_0);
    float _S198 = 0.47999998927116394 + 0.51999998092651367 * crest_0;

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
        source_0 = _S198;

#line 52
    }



    return wet_0 * edge_0 * source_0 * (0.10000000149011612 + 0.89999997615814209 * lace_0);
}


#line 11
float swashCoverage_0(float column_1, float foam_0)
{


    float t_0 = saturate(column_1 * 5.0);

    float film_0 = t_0 * t_0 * (3.0 - 2.0 * t_0);
    float _S199 = (1.0 - film_0) * foam_0;

#line 18
    float _S200;

#line 18
    if(t_0 < 0.10000000149011612)
    {

#line 18
        _S200 = t_0 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S200 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S199 * _S200;
}


#line 463 "water.slang"
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_6)
{

#line 463
    WaterParams_0 device* _S201 = kernelContext_6->water_0->params_0;

#line 463
    WaterParams_0 device* _S202 = kernelContext_6->water_0->params_0+int(0);

#line 468
    float3 normal_3 = normalize(input_1->normal_0);

#line 468
    float3 _S203 = input_1->world_0;
    float3 _S204 = normalize(kernelContext_6->push_0->eye_0.xyz - input_1->world_0);

#line 469
    float3 normal_4;
    if((dot(normal_3, _S204)) < 0.0)
    {

#line 470
        normal_4 = - normal_3;

#line 470
    }
    else
    {

#line 470
        normal_4 = normal_3;

#line 470
    }

#line 477
    float2 _S205 = _S203.xz;

#line 477
    float3 _S206 = microWaterNormal_0(_S201, int(0), normal_4, _S205);
    float3 _S207 = kernelContext_6->push_0->sun_0.xyz;

#line 478
    float _S208 = sunThroughClouds_0(_S203, kernelContext_6);

#line 478
    float3 _S209 = _S207 * float3(_S208) ;
    float _S210 = saturate(dot(normal_4, - kernelContext_6->push_0->light_0.xyz));


    float3 _S211 = kernelContext_6->push_0->ambient_0.xyz + _S209 * float3(saturate(- kernelContext_6->push_0->light_0.y)) ;

#line 482
    float4 _S212 = input_1->clip_0;

#line 488
    int2 _S213 = int2(input_1->clip_0.xy);
    int3 _S214 = int3(_S213, int(0));

#line 489
    float _S215 = ((kernelContext_6->water_0->refractionDepth_0).read(vec<uint,2>(((_S214)).xy), uint(((_S214)).z)).x);
    bool _S216 = _S215 > 0.0;
    float2 _S217 = float2(_S213);

#line 491
    float2 _S218 = float2(0.5) ;

#line 491
    float3 _S219 = worldAt_0(_S201, int(0), _S217 + _S218, _S215);

#line 491
    float shore_1;
    if(_S216)
    {

#line 492
        shore_1 = max(_S203.y - _S219.y, 0.0);

#line 492
    }
    else
    {

#line 492
        shore_1 = 10000.0;

#line 492
    }

    float2 _S220 = _S219.xz;

#line 494
    float _S221 = max(length(dfdx(_S220)), length(dfdy(_S220)));

#line 494
    float trailCoverage_0;


    if(_S216)
    {

#line 497
        trailCoverage_0 = _S202->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, shore_1));

#line 497
    }
    else
    {

#line 497
        trailCoverage_0 = 0.0;

#line 497
    }

    float2 _S222 = normal_4.xz;

#line 499
    float4 _S223 = _S202->viewport_0;

#line 499
    float _S224 = _S202->viewport_0.z;

#line 499
    float2 _S225 = _S222 * float2(_S224)  * float2(saturate(shore_1 * 0.5)) ;
    float2 _S226 = _S206.xz - _S222;

#line 500
    float2 _S227 = _S226 * float2((trailCoverage_0 * 0.25999999046325684 * _S224)) ;
    float2 _S228 = _S225 + _S227;

#line 501
    int2 _S229 = clampPixel_0(_S201, int(0), _S213 + int2(round(_S228)));

    int3 _S230 = int3(_S229, int(0));

#line 503
    float bentDepth_2 = ((kernelContext_6->water_0->refractionDepth_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z)).x);
    float _S231 = _S212.z;

#line 504
    bool _S232;

#line 504
    if(bentDepth_2 > _S231)
    {

#line 504
        _S232 = true;

#line 504
    }
    else
    {

#line 504
        if(_S216)
        {

#line 504
            _S232 = bentDepth_2 <= 0.0;

#line 504
        }
        else
        {

#line 504
            _S232 = false;

#line 504
        }

#line 504
    }

#line 504
    float bentDepth_3;

#line 504
    int2 bentPixel_1;

#line 504
    if(_S232)
    {

#line 504
        bentPixel_1 = _S213;

#line 504
        bentDepth_3 = _S215;

#line 504
    }
    else
    {

#line 504
        bentPixel_1 = _S229;

)cy_msl",
    R"cy_msl(#line 504
        bentDepth_3 = bentDepth_2;

#line 504
    }

#line 504
    float3 _S233 = worldAt_0(_S201, int(0), float2(bentPixel_1) + _S218, bentDepth_3);

#line 510
    bool _S234 = bentDepth_3 > 0.0;

#line 510
    if(_S234)
    {

#line 510
        bentDepth_3 = length(_S233 - _S203);

#line 510
    }
    else
    {

#line 510
        bentDepth_3 = 10000.0;

#line 510
    }

#line 510
    float4 _S235 = _S202->extinction_0;



    float3 _S236 = _S202->extinction_0.xyz;

#line 514
    float3 _S237 = exp(- _S236 * float3(bentDepth_3) );
    bool _S238 = trailCoverage_0 > 0.0;

#line 515
    float3 transmittance_0;

#line 515
    if(_S238)
    {

#line 515
        transmittance_0 = exp(- (_S236 * (float3(1.0)  - float3(trailCoverage_0)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_3) );

#line 515
    }
    else
    {

#line 515
        transmittance_0 = _S237;

#line 515
    }

#line 524
    int3 _S239 = int3(bentPixel_1, int(0));

#line 524
    float3 _S240 = untonemap_0(((kernelContext_6->water_0->refraction_0).read(vec<uint,2>(((_S239)).xy), uint(((_S239)).z))).xyz, kernelContext_6);
    if(_S238)
    {

#line 525
        _S232 = _S234;

#line 525
    }
    else
    {

#line 525
        _S232 = false;

#line 525
    }

#line 525
    float3 bedRadiance_1;

#line 525
    if(_S232)
    {

#line 525
        float3 _S241 = shallowBedFilter_0(_S201, int(0), _S217 + _S228, _S231, _S233.y, _S221, _S240, kernelContext_6);

#line 525
        bedRadiance_1 = mix(_S240, _S241, float3(trailCoverage_0) );

#line 525
    }
    else
    {

#line 525
        bedRadiance_1 = _S240;

#line 525
    }

#line 525
    float4 _S242 = _S202->surface_0;

#line 535
    float _S243 = _S202->surface_0.z;

#line 535
    if(_S243 > 0.0)
    {

#line 535
        _S232 = _S234;

#line 535
    }
    else
    {

#line 535
        _S232 = false;

#line 535
    }

#line 535
    float filmColumn_0;

#line 535
    if(_S232)
    {


        float _S244 = max(_S242.x - _S233.y, 0.0);
        float3 _S245 = _S209 * float3(saturate(- kernelContext_6->push_0->light_0.y)) ;
        float3 _S246 = float3(1.0) ;

#line 541
        float _S247 = dot(_S245, _S246) / max(dot(_S245 + kernelContext_6->push_0->ambient_0.xyz, _S246), 9.99999997475242708e-07);
        float _S248 = exp(- _S235.y * _S244);



        if(_S238)
        {

#line 546
            filmColumn_0 = mix(_S221, max(_S221, 0.34999999403953552 + 0.15999999642372131 * _S244), trailCoverage_0);

#line 546
        }
        else
        {

#line 546
            filmColumn_0 = _S221;

#line 546
        }

#line 546
        float _S249 = causticFocus_0(_S201, int(0), _S233.xz, _S244, filmColumn_0);

#line 551
        if(_S238)
        {

#line 551
            trailCoverage_0 = 1.0 + (_S249 - 1.0) * (1.0 - 0.46000000834465027 * trailCoverage_0);

#line 551
        }
        else
        {

#line 551
            trailCoverage_0 = _S249;

#line 551
        }

#line 551
        bedRadiance_1 = bedRadiance_1 * float3((1.0 + _S243 * _S247 * _S248 * (trailCoverage_0 - 1.0))) ;

#line 535
    }

#line 535
    float4 _S250 = _S202->inScatter_0;

#line 558
    float3 refracted_1 = bedRadiance_1 * transmittance_0 + (float3(1.0)  - transmittance_0) * _S202->inScatter_0.xyz * _S211;

#line 563
    float _S251 = _S203.y - _S242.x;
    float _S252 = length(_S222);

#line 564
    float4 _S253 = _S202->caustic_0;

    float _S254 = _S202->caustic_0.z;
    float3 refracted_2 = refracted_1 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S209 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S251) * smoothstep(0.02500000037252903, 0.31999999284744263, _S252) * pow(saturate(dot(_S204, kernelContext_6->push_0->light_0.xyz)), 3.0) * _S254)) ;

#line 567
    float4 _S255 = _S202->opticalDetail_0;
    float _S256 = _S202->opticalDetail_0.x;

#line 568
    float3 refracted_3;

#line 568
    if(_S256 > 0.0)
    {

#line 568
        refracted_3 = refracted_2 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S209 * float3((0.31000000238418579 * _S256 * smoothstep(0.07999999821186066, 0.72000002861022949, _S251) * smoothstep(0.01499999966472387, 0.23999999463558197, _S252) * pow(saturate(dot(_S204, kernelContext_6->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_6->push_0->light_0.y))) ;

#line 568
    }
    else
    {

#line 568
        refracted_3 = refracted_2;

#line 568
    }

#line 585
    float _S257 = 1.0 - saturate(dot(normal_4, _S204));

#line 590
    float _S258 = _S253.w;

#line 590
    float2 _S259 = _S226 * float2((6.0 * _S258 * _S257)) ;



    float2 _S260 = normalize(kernelContext_6->push_0->row0_0.xz);
    float2 _S261 = _S222 + (_S226 * float2(0.46000000834465027)  + _S259 * float2(rsqrt(1.0 + 49.0 * dot(_S259, _S259))) );
    float2 _S262 = float2(dot(_S261, _S260), dot(_S261, float2(- _S260.y, _S260.x))) * float2(_S223.w) ;

    float2 _S263 = _S223.xy;

#line 598
    float3 _S264 = filteredWaterReflection_0(_S201, int(0), _S217 + boundedReflectionOffset_0(_S217, _S263, _S262), _S257, _S258, kernelContext_6);

#line 598
    float3 reflected_0;


    if((_S202->probeHorizon_0.w) > 0.5)
    {



        float2 _S265 = _S217 + _S262;
        float2 _S266 = min(_S265, _S263 - float2(1.0)  - _S265);

#line 613
        float _S267 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S266.x, _S266.y) / _S223.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_6->push_0->eye_0.xyz - _S203)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S258)));

#line 613
        float3 _S268 = oceanSkyProbe_0(_S201, int(0), reflect(- _S204, _S206), _S258);

#line 613
        reflected_0 = mix(_S264, _S268, float3((_S267 * _S254)) );

#line 601
    }
    else
    {

#line 601
        reflected_0 = _S264;

#line 601
    }

#line 623
    float _S269 = _S250.w;
    float _S270 = 1.0 - saturate(dot(_S206, _S204));

#line 636
    float3 _S271 = normalize(- kernelContext_6->push_0->light_0.xyz + _S204);

#line 641
    float _S272 = saturate(dot(_S206, _S271));

#line 651
    float3 lit_1 = mix(refracted_3, reflected_0, float3((_S269 + (1.0 - _S269) * (pow(_S270, 5.0) / (1.0 + 2.59999990463256836 * _S254 * _S258 * _S270 * _S270)))) ) + _S209 * float3(mix(pow(saturate(dot(normal_4, _S271)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S272, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S272, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_6->push_0->light_0.y), _S254))  * float3(kernelContext_6->push_0->sun_0.w) ;

#line 651
    float3 _S273 = input_1->color_0;

)cy_msl",
    R"cy_msl(#line 662
    float open_1 = saturate((input_1->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 670
    float _S274 = _S242.y;

#line 670
    float _S275 = foamBreakup_0((_S205 + _S255.yz) * float2(1.70000004768371582)  + float2(2.0) , _S274);
    float _S276 = smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S275);


    float _S277 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(input_1->color_0.y));
    float _S278 = max(length(dfdx(_S205)), length(dfdy(_S205)));
    if(_S277 > 0.0)
    {



        float _S279 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S205 * float2(1.89999997615814209) , _S274 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S278));
        float _S280 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S275 - 0.5) * 2.0);
        if(_S216)
        {

#line 683
            trailCoverage_0 = smoothstep(0.34999999403953552, 2.29999995231628418, shore_1);

#line 683
        }
        else
        {

#line 683
            trailCoverage_0 = 1.0;

#line 683
        }

#line 683
        trailCoverage_0 = _S254 * _S277 * (0.07000000029802322 + 0.87999999523162842 * _S279 * _S280) * trailCoverage_0;

#line 676
    }
    else
    {

#line 676
        trailCoverage_0 = 0.0;

#line 676
    }

#line 686
    float _S281 = mix(open_1, _S276, _S254);
    if(_S216)
    {

#line 687
        _S232 = shore_1 < (_S235.w);

#line 687
    }
    else
    {

#line 687
        _S232 = false;

#line 687
    }

#line 687
    if(_S232)
    {
        float _S282 = shore_1 / _S235.w;

#line 694
        float _S283 = mix(0.5, (_S275 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S278));
        float _S284 = shoreFilm_0(shore_1, _S283);

#line 695
        shore_1 = mix((1.0 - _S282) * _S275, shoreFoam_0(_S282, smoothstep(0.00999999977648258, 0.2199999988079071, _S251), _S283, _S273.z), _S254);

#line 695
        filmColumn_0 = _S284;

#line 687
    }
    else
    {

#line 492
        float _S285 = shore_1;

#line 492
        shore_1 = 0.0;

#line 492
        filmColumn_0 = _S285;

#line 492
    }

#line 700
    float _S286 = max(shore_1, _S281);
    float _S287 = max(_S286, trailCoverage_0);

    if((kernelContext_6->push_0->light_0.w) > 0.5)
    {

#line 703
        _S232 = _S216;

#line 703
    }
    else
    {

#line 703
        _S232 = false;

#line 703
    }

#line 703
    if(_S232)
    {

#line 703
        _S232 = (_S204.y) > 0.0;

#line 703
    }
    else
    {

#line 703
        _S232 = false;

#line 703
    }

#line 703
    float coverage_0;

#line 703
    if(_S232)
    {

#line 703
        coverage_0 = swashCoverage_0(filmColumn_0, saturate(_S287));

#line 703
    }
    else
    {

#line 703
        coverage_0 = 1.0;

#line 703
    }



    float3 foamRadiance_0 = float3(0.89999997615814209)  * (kernelContext_6->push_0->ambient_0.xyz + _S209 * float3(_S210) );

#line 707
    float3 _S288 = tonemap_0(mix(lit_1, mix(foamRadiance_0, mix(foamRadiance_0, float3(dot(foamRadiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S287 - _S286) / max(_S287, 0.00009999999747379))) ), float3(_S287) ), kernelContext_6);

#line 724
    return float4(_S288, coverage_0);
}


#line 42 "../../../src/rendering/shaders/cy/aerial_perspective.slang"
struct CyAerialPerspective_0
{
    float3 transmittance_1;
    float3 inScattering_0;
};


#line 63
float cyAerialSliceDepth_0(float4 shape_0, float4 planes_0, float slice_0)
{
    float _S289 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S289) / _S289, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_8, uint y_6, uint which_0)
{

    uint width_0 = uint(shape_1.x);


    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_6 * width_0 + x_8) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S290 = shape_2.x;
    float _S291 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S290 - 1.0, _S291 - 1.0));
    float _S292 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S292);
    float _S293 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S293);
    uint _S294 = min(x0_0 + 1U, uint(_S290) - 1U);
    uint _S295 = min(y0_0 + 1U, uint(_S291) - 1U);



    float3 _S296 = float3((_S292 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S294, y0_0, which_1), _S296), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S295, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S294, _S295, which_1), _S296), float3((_S293 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_2)
{
    thread CyAerialPerspective_0 result_3;
    float3 _S297 = float3(1.0) ;

#line 102
    (&result_3)->transmittance_1 = _S297;
    float3 _S298 = float3(0.0) ;

#line 103
    (&result_3)->inScattering_0 = _S298;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_1 = dot(offset_2, forward_0.xyz);

#line 110
    bool _S299;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S299 = true;

#line 111
    }
    else
    {

#line 111
        _S299 = depth_1 <= 0.0;

#line 111
    }

#line 111
    if(_S299)
    {
        return result_3;
    }



    float2 texel_1 = float2((dot(offset_2, right_0.xyz) / (depth_1 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_2, up_0.xyz) / (depth_1 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S300 = shape_3.z;

#line 122
    uint last_0 = uint(_S300) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S301 = saturate(depth_1 / max(first_0, 9.99999997475242708e-07));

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
        float _S302 = planes_1.x;


)cy_msl",
    R"cy_msl(        uint _S303 = min(uint(max(pow(saturate((depth_1 - _S302) / max(planes_1.y - _S302, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S300 - 1.0, 0.0)), last_0);

#line 133
        float3 _S304 = cyAerialPlane_0(table_words_4, shape_3, _S303, texel_1, 0U);

#line 133
        float3 _S305 = cyAerialPlane_0(table_words_4, shape_3, _S303, texel_1, 1U);


        uint _S306 = _S303 + 1U;

#line 136
        uint _S307 = min(_S306, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S303));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S306));
        if(_S303 == last_0)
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
        farSlice_0 = _S307;

#line 139
        nearT_0 = _S304;

#line 139
        nearS_0 = _S305;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S297;

#line 128
        fraction_0 = _S301;

#line 128
        nearS_0 = _S298;

#line 128
    }

#line 128
    float3 _S308 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S309 = float3(fraction_0) ;

#line 143
    (&result_3)->transmittance_1 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S309);
    (&result_3)->inScattering_0 = mix(nearS_0, _S308, _S309);
    return result_3;
}


#line 254 "water.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_0, KernelContext_0 thread* kernelContext_7)
{

#line 254
    CyAerialPerspective_0 _S310 = cyAerialPerspectiveAt_0(table_words_5, bed_0 - kernelContext_7->push_0->eye_0.xyz);


    return max(stored_0 - _S310.inScattering_0, float3(0.0) ) / max(_S310.transmittance_1, float3(0.00009999999747379) );
}



float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_4, float3 reflected_1, float fresnel_0, float3 glitter_0, float3 foamRadiance_1, float foam_1, KernelContext_0 thread* kernelContext_8)
{
    CyAerialPerspective_0 _S311 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_8->push_0->eye_0.xyz);

#line 264
    float3 _S312 = float3((1.0 - fresnel_0)) ;

#line 271
    return mix(float3(fresnel_0)  * reflected_1 + (_S312 * refracted_4 + glitter_0) * _S311.transmittance_1 + _S312 * _S311.inScattering_0, foamRadiance_1 * _S311.transmittance_1 + _S311.inScattering_0, float3(foam_1) );
}


#line 463
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_9)
{

#line 463
    WaterParams_0 device* _S313 = kernelContext_9->water_0->params_0;

#line 463
    WaterParams_0 device* _S314 = kernelContext_9->water_0->params_0+int(0);

#line 468
    float3 normal_5 = normalize(input_2->normal_0);

#line 468
    float3 _S315 = input_2->world_0;
    float3 _S316 = normalize(kernelContext_9->push_0->eye_0.xyz - input_2->world_0);

#line 469
    float3 normal_6;
    if((dot(normal_5, _S316)) < 0.0)
    {

#line 470
        normal_6 = - normal_5;

#line 470
    }
    else
    {

#line 470
        normal_6 = normal_5;

#line 470
    }

#line 478
    float3 _S317 = kernelContext_9->push_0->sun_0.xyz;

#line 478
    float _S318 = sunThroughClouds_0(_S315, kernelContext_9);

#line 478
    float3 _S319 = _S317 * float3(_S318) ;
    float _S320 = saturate(dot(normal_6, - kernelContext_9->push_0->light_0.xyz));


    float3 _S321 = kernelContext_9->push_0->ambient_0.xyz + _S319 * float3(saturate(- kernelContext_9->push_0->light_0.y)) ;

#line 482
    float4 _S322 = input_2->clip_0;

#line 488
    int2 _S323 = int2(input_2->clip_0.xy);
    int3 _S324 = int3(_S323, int(0));

#line 489
    float _S325 = ((kernelContext_9->water_0->refractionDepth_0).read(vec<uint,2>(((_S324)).xy), uint(((_S324)).z)).x);
    bool _S326 = _S325 > 0.0;

#line 490
    float2 _S327 = float2(0.5) ;

#line 490
    float3 _S328 = worldAt_0(_S313, int(0), float2(_S323) + _S327, _S325);

#line 490
    float shore_2;

    if(_S326)
    {

#line 492
        shore_2 = max(_S315.y - _S328.y, 0.0);

#line 492
    }
    else
    {

#line 492
        shore_2 = 10000.0;

#line 492
    }

    float2 _S329 = _S328.xz;

#line 494
    float _S330 = max(length(dfdx(_S329)), length(dfdy(_S329)));

#line 499
    float2 _S331 = normal_6.xz;

#line 499
    float4 _S332 = _S314->viewport_0;

#line 499
    int2 _S333 = clampPixel_0(_S313, int(0), _S323 + int2(round(_S331 * float2(_S314->viewport_0.z)  * float2(saturate(shore_2 * 0.5)) )));



    int3 _S334 = int3(_S333, int(0));

#line 503
    float bentDepth_4 = ((kernelContext_9->water_0->refractionDepth_0).read(vec<uint,2>(((_S334)).xy), uint(((_S334)).z)).x);

#line 503
    bool _S335;
    if(bentDepth_4 > (_S322.z))
    {

#line 504
        _S335 = true;

#line 504
    }
    else
    {

#line 504
        if(_S326)
        {

#line 504
            _S335 = bentDepth_4 <= 0.0;

#line 504
        }
        else
        {

#line 504
            _S335 = false;

#line 504
        }

#line 504
    }

#line 504
    float bentDepth_5;

#line 504
    int2 bentPixel_2;

#line 504
    if(_S335)
    {

#line 504
        bentPixel_2 = _S323;

#line 504
        bentDepth_5 = _S325;

#line 504
    }
    else
    {

#line 504
        bentPixel_2 = _S333;

#line 504
        bentDepth_5 = bentDepth_4;

#line 504
    }

#line 504
    float3 _S336 = worldAt_0(_S313, int(0), float2(bentPixel_2) + _S327, bentDepth_5);

#line 510
    bool _S337 = bentDepth_5 > 0.0;

#line 510
    if(_S337)
    {

#line 510
        bentDepth_5 = length(_S336 - _S315);

#line 510
    }
    else
    {

#line 510
        bentDepth_5 = 10000.0;

#line 510
    }

#line 510
    float4 _S338 = _S314->extinction_0;



    float3 _S339 = exp(- _S314->extinction_0.xyz * float3(bentDepth_5) );

)cy_msl",
    R"cy_msl(#line 524
    int3 _S340 = int3(bentPixel_2, int(0));

#line 524
    float3 _S341 = untonemap_0(((kernelContext_9->water_0->refraction_0).read(vec<uint,2>(((_S340)).xy), uint(((_S340)).z))).xyz, kernelContext_9);

#line 524
    float3 bedRadiance_2;

#line 531
    if(_S337)
    {

#line 531
        float3 _S342 = bedBeforeAir_0(table_words_7, _S341, _S336, kernelContext_9);

#line 531
        bedRadiance_2 = _S342;

#line 531
    }
    else
    {

#line 531
        bedRadiance_2 = _S341;

#line 531
    }

#line 531
    float4 _S343 = _S314->surface_0;



    float _S344 = _S314->surface_0.z;

#line 535
    if(_S344 > 0.0)
    {

#line 535
        _S335 = _S337;

#line 535
    }
    else
    {

#line 535
        _S335 = false;

#line 535
    }

#line 535
    if(_S335)
    {


        float _S345 = max(_S343.x - _S336.y, 0.0);
        float3 _S346 = _S319 * float3(saturate(- kernelContext_9->push_0->light_0.y)) ;
        float3 _S347 = float3(1.0) ;

#line 541
        float _S348 = dot(_S346, _S347) / max(dot(_S346 + kernelContext_9->push_0->ambient_0.xyz, _S347), 9.99999997475242708e-07);
        float _S349 = exp(- _S338.y * _S345);

#line 542
        float _S350 = causticFocus_0(_S313, int(0), _S336.xz, _S345, _S330);

#line 542
        bedRadiance_2 = bedRadiance_2 * float3((1.0 + _S344 * _S348 * _S349 * (_S350 - 1.0))) ;

#line 535
    }

#line 535
    float4 _S351 = _S314->inScatter_0;

#line 558
    float3 refracted_5 = bedRadiance_2 * _S339 + (float3(1.0)  - _S339) * _S314->inScatter_0.xyz * _S321;

#line 558
    int2 _S352 = clampPixel_0(_S313, int(0), _S323 + int2(round(_S331 * float2(_S332.w) )));

#line 621
    int3 _S353 = int3(_S352, int(0));

#line 621
    float3 _S354 = untonemap_0(((kernelContext_9->water_0->reflection_0).read(vec<uint,2>(((_S353)).xy), uint(((_S353)).z))).xyz, kernelContext_9);

    float _S355 = _S351.w;

#line 632
    float _S356 = _S355 + (1.0 - _S355) * pow(1.0 - saturate(dot(normal_6, _S316)), 5.0);

#line 650
    float3 _S357 = _S319 * float3(pow(saturate(dot(normal_6, normalize(- kernelContext_9->push_0->light_0.xyz + _S316))), 120.0))  * float3(kernelContext_9->push_0->sun_0.w) ;

#line 657
    float _S358 = _S338.w;

#line 657
    if(_S358 > 0.0)
    {

#line 657
        _S335 = _S326;

#line 657
    }
    else
    {

#line 657
        _S335 = false;

#line 657
    }

#line 657
    if(_S335)
    {

#line 657
        shore_2 = saturate(1.0 - shore_2 / _S358) * foamBreakup_0(_S315.xz, _S343.y);

#line 657
    }
    else
    {

#line 657
        shore_2 = 0.0;

#line 657
    }

#line 662
    float open_2 = saturate((input_2->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 662
    float3 _S359 = seenThroughAir_0(table_words_7, _S315, refracted_5, _S354, _S356, _S357, float3(0.89999997615814209)  * (kernelContext_9->push_0->ambient_0.xyz + _S319 * float3(_S320) ), max(max(shore_2, open_2), 0.0), kernelContext_9);

#line 662
    float3 _S360 = tonemap_0(_S359, kernelContext_9);

#line 718
    return float4(_S360, 1.0);
}


#line 463
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_10)
{

#line 463
    WaterParams_0 device* _S361 = kernelContext_10->water_0->params_0;

#line 463
    WaterParams_0 device* _S362 = kernelContext_10->water_0->params_0+int(0);

#line 468
    float3 normal_7 = normalize(input_3->normal_0);

#line 468
    float3 _S363 = input_3->world_0;
    float3 _S364 = normalize(kernelContext_10->push_0->eye_0.xyz - input_3->world_0);

#line 469
    float3 normal_8;
    if((dot(normal_7, _S364)) < 0.0)
    {

#line 470
        normal_8 = - normal_7;

#line 470
    }
    else
    {

#line 470
        normal_8 = normal_7;

#line 470
    }

#line 477
    float2 _S365 = _S363.xz;

#line 477
    float3 _S366 = microWaterNormal_0(_S361, int(0), normal_8, _S365);
    float3 _S367 = kernelContext_10->push_0->sun_0.xyz;

#line 478
    float _S368 = sunThroughClouds_0(_S363, kernelContext_10);

#line 478
    float3 _S369 = _S367 * float3(_S368) ;
    float _S370 = saturate(dot(normal_8, - kernelContext_10->push_0->light_0.xyz));


    float3 _S371 = kernelContext_10->push_0->ambient_0.xyz + _S369 * float3(saturate(- kernelContext_10->push_0->light_0.y)) ;

#line 482
    float4 _S372 = input_3->clip_0;

#line 488
    int2 _S373 = int2(input_3->clip_0.xy);
    int3 _S374 = int3(_S373, int(0));

#line 489
    float _S375 = ((kernelContext_10->water_0->refractionDepth_0).read(vec<uint,2>(((_S374)).xy), uint(((_S374)).z)).x);
    bool _S376 = _S375 > 0.0;
    float2 _S377 = float2(_S373);

#line 491
    float2 _S378 = float2(0.5) ;

#line 491
    float3 _S379 = worldAt_0(_S361, int(0), _S377 + _S378, _S375);

#line 491
    float shore_3;
    if(_S376)
    {

#line 492
        shore_3 = max(_S363.y - _S379.y, 0.0);

#line 492
    }
    else
    {

#line 492
        shore_3 = 10000.0;

#line 492
    }

    float2 _S380 = _S379.xz;

#line 494
    float _S381 = max(length(dfdx(_S380)), length(dfdy(_S380)));

#line 494
    float trailCoverage_1;


    if(_S376)
    {

#line 497
        trailCoverage_1 = _S362->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, shore_3));

#line 497
    }
    else
    {

#line 497
        trailCoverage_1 = 0.0;

#line 497
    }

    float2 _S382 = normal_8.xz;

#line 499
    float4 _S383 = _S362->viewport_0;

#line 499
    float _S384 = _S362->viewport_0.z;

#line 499
    float2 _S385 = _S382 * float2(_S384)  * float2(saturate(shore_3 * 0.5)) ;
    float2 _S386 = _S366.xz - _S382;

#line 500
    float2 _S387 = _S386 * float2((trailCoverage_1 * 0.25999999046325684 * _S384)) ;
    float2 _S388 = _S385 + _S387;

#line 501
    int2 _S389 = clampPixel_0(_S361, int(0), _S373 + int2(round(_S388)));

    int3 _S390 = int3(_S389, int(0));

#line 503
    float bentDepth_6 = ((kernelContext_10->water_0->refractionDepth_0).read(vec<uint,2>(((_S390)).xy), uint(((_S390)).z)).x);
    float _S391 = _S372.z;

#line 504
    bool _S392;

#line 504
    if(bentDepth_6 > _S391)
    {

)cy_msl",
    R"cy_msl(#line 504
        _S392 = true;

#line 504
    }
    else
    {

#line 504
        if(_S376)
        {

#line 504
            _S392 = bentDepth_6 <= 0.0;

#line 504
        }
        else
        {

#line 504
            _S392 = false;

#line 504
        }

#line 504
    }

#line 504
    float bentDepth_7;

#line 504
    int2 bentPixel_3;

#line 504
    if(_S392)
    {

#line 504
        bentPixel_3 = _S373;

#line 504
        bentDepth_7 = _S375;

#line 504
    }
    else
    {

#line 504
        bentPixel_3 = _S389;

#line 504
        bentDepth_7 = bentDepth_6;

#line 504
    }

#line 504
    float3 _S393 = worldAt_0(_S361, int(0), float2(bentPixel_3) + _S378, bentDepth_7);

#line 510
    bool _S394 = bentDepth_7 > 0.0;

#line 510
    if(_S394)
    {

#line 510
        bentDepth_7 = length(_S393 - _S363);

#line 510
    }
    else
    {

#line 510
        bentDepth_7 = 10000.0;

#line 510
    }

#line 510
    float4 _S395 = _S362->extinction_0;



    float3 _S396 = _S362->extinction_0.xyz;

#line 514
    float3 _S397 = exp(- _S396 * float3(bentDepth_7) );
    bool _S398 = trailCoverage_1 > 0.0;

#line 515
    float3 transmittance_2;

#line 515
    if(_S398)
    {

#line 515
        transmittance_2 = exp(- (_S396 * (float3(1.0)  - float3(trailCoverage_1)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_7) );

#line 515
    }
    else
    {

#line 515
        transmittance_2 = _S397;

#line 515
    }

#line 524
    int3 _S399 = int3(bentPixel_3, int(0));

#line 524
    float3 _S400 = untonemap_0(((kernelContext_10->water_0->refraction_0).read(vec<uint,2>(((_S399)).xy), uint(((_S399)).z))).xyz, kernelContext_10);
    if(_S398)
    {

#line 525
        _S392 = _S394;

#line 525
    }
    else
    {

#line 525
        _S392 = false;

#line 525
    }

#line 525
    float3 bedRadiance_3;

#line 525
    if(_S392)
    {

#line 525
        float3 _S401 = shallowBedFilter_0(_S361, int(0), _S377 + _S388, _S391, _S393.y, _S381, _S400, kernelContext_10);

#line 525
        bedRadiance_3 = mix(_S400, _S401, float3(trailCoverage_1) );

#line 525
    }
    else
    {

#line 525
        bedRadiance_3 = _S400;

#line 525
    }

#line 531
    if(_S394)
    {

#line 531
        float3 _S402 = bedBeforeAir_0(table_words_8, bedRadiance_3, _S393, kernelContext_10);

#line 531
        bedRadiance_3 = _S402;

#line 531
    }

#line 531
    float4 _S403 = _S362->surface_0;



    float _S404 = _S362->surface_0.z;

#line 535
    if(_S404 > 0.0)
    {

#line 535
        _S392 = _S394;

#line 535
    }
    else
    {

#line 535
        _S392 = false;

#line 535
    }

#line 535
    float filmColumn_1;

#line 535
    if(_S392)
    {


        float _S405 = max(_S403.x - _S393.y, 0.0);
        float3 _S406 = _S369 * float3(saturate(- kernelContext_10->push_0->light_0.y)) ;
        float3 _S407 = float3(1.0) ;

#line 541
        float _S408 = dot(_S406, _S407) / max(dot(_S406 + kernelContext_10->push_0->ambient_0.xyz, _S407), 9.99999997475242708e-07);
        float _S409 = exp(- _S395.y * _S405);



        if(_S398)
        {

#line 546
            filmColumn_1 = mix(_S381, max(_S381, 0.34999999403953552 + 0.15999999642372131 * _S405), trailCoverage_1);

#line 546
        }
        else
        {

#line 546
            filmColumn_1 = _S381;

#line 546
        }

#line 546
        float _S410 = causticFocus_0(_S361, int(0), _S393.xz, _S405, filmColumn_1);

#line 551
        if(_S398)
        {

#line 551
            trailCoverage_1 = 1.0 + (_S410 - 1.0) * (1.0 - 0.46000000834465027 * trailCoverage_1);

#line 551
        }
        else
        {

#line 551
            trailCoverage_1 = _S410;

#line 551
        }

#line 551
        bedRadiance_3 = bedRadiance_3 * float3((1.0 + _S404 * _S408 * _S409 * (trailCoverage_1 - 1.0))) ;

#line 535
    }

#line 535
    float4 _S411 = _S362->inScatter_0;

#line 558
    float3 refracted_6 = bedRadiance_3 * transmittance_2 + (float3(1.0)  - transmittance_2) * _S362->inScatter_0.xyz * _S371;

#line 563
    float _S412 = _S363.y - _S403.x;
    float _S413 = length(_S382);

#line 564
    float4 _S414 = _S362->caustic_0;

    float _S415 = _S362->caustic_0.z;
    float3 refracted_7 = refracted_6 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S369 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S412) * smoothstep(0.02500000037252903, 0.31999999284744263, _S413) * pow(saturate(dot(_S364, kernelContext_10->push_0->light_0.xyz)), 3.0) * _S415)) ;

#line 567
    float4 _S416 = _S362->opticalDetail_0;
    float _S417 = _S362->opticalDetail_0.x;

#line 568
    float3 refracted_8;

#line 568
    if(_S417 > 0.0)
    {

#line 568
        refracted_8 = refracted_7 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S369 * float3((0.31000000238418579 * _S417 * smoothstep(0.07999999821186066, 0.72000002861022949, _S412) * smoothstep(0.01499999966472387, 0.23999999463558197, _S413) * pow(saturate(dot(_S364, kernelContext_10->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_10->push_0->light_0.y))) ;

#line 568
    }
    else
    {

#line 568
        refracted_8 = refracted_7;

#line 568
    }

)cy_msl",
    R"cy_msl(#line 585
    float _S418 = 1.0 - saturate(dot(normal_8, _S364));

#line 590
    float _S419 = _S414.w;

#line 590
    float2 _S420 = _S386 * float2((6.0 * _S419 * _S418)) ;



    float2 _S421 = normalize(kernelContext_10->push_0->row0_0.xz);
    float2 _S422 = _S382 + (_S386 * float2(0.46000000834465027)  + _S420 * float2(rsqrt(1.0 + 49.0 * dot(_S420, _S420))) );
    float2 _S423 = float2(dot(_S422, _S421), dot(_S422, float2(- _S421.y, _S421.x))) * float2(_S383.w) ;

    float2 _S424 = _S383.xy;

#line 598
    float3 _S425 = filteredWaterReflection_0(_S361, int(0), _S377 + boundedReflectionOffset_0(_S377, _S424, _S423), _S418, _S419, kernelContext_10);

#line 598
    float3 reflected_2;


    if((_S362->probeHorizon_0.w) > 0.5)
    {



        float2 _S426 = _S377 + _S423;
        float2 _S427 = min(_S426, _S424 - float2(1.0)  - _S426);

#line 613
        float _S428 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S427.x, _S427.y) / _S383.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_10->push_0->eye_0.xyz - _S363)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S419)));

#line 613
        float3 _S429 = oceanSkyProbe_0(_S361, int(0), reflect(- _S364, _S366), _S419);

#line 613
        reflected_2 = mix(_S425, _S429, float3((_S428 * _S415)) );

#line 601
    }
    else
    {

#line 601
        reflected_2 = _S425;

#line 601
    }

#line 623
    float _S430 = _S411.w;
    float _S431 = 1.0 - saturate(dot(_S366, _S364));

#line 632
    float _S432 = _S430 + (1.0 - _S430) * (pow(_S431, 5.0) / (1.0 + 2.59999990463256836 * _S415 * _S419 * _S431 * _S431));



    float3 _S433 = normalize(- kernelContext_10->push_0->light_0.xyz + _S364);

#line 641
    float _S434 = saturate(dot(_S366, _S433));

#line 650
    float3 _S435 = _S369 * float3(mix(pow(saturate(dot(normal_8, _S433)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S434, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S434, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_10->push_0->light_0.y), _S415))  * float3(kernelContext_10->push_0->sun_0.w) ;

#line 650
    float3 _S436 = input_3->color_0;

#line 662
    float open_3 = saturate((input_3->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 670
    float _S437 = _S403.y;

#line 670
    float _S438 = foamBreakup_0((_S365 + _S416.yz) * float2(1.70000004768371582)  + float2(2.0) , _S437);
    float _S439 = smoothstep(0.05999999865889549, 0.43999999761581421, open_3) * (0.55000001192092896 + 0.44999998807907104 * _S438);


    float _S440 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(input_3->color_0.y));
    float _S441 = max(length(dfdx(_S365)), length(dfdy(_S365)));
    if(_S440 > 0.0)
    {



        float _S442 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S365 * float2(1.89999997615814209) , _S437 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S441));
        float _S443 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S438 - 0.5) * 2.0);
        if(_S376)
        {

#line 683
            trailCoverage_1 = smoothstep(0.34999999403953552, 2.29999995231628418, shore_3);

#line 683
        }
        else
        {

#line 683
            trailCoverage_1 = 1.0;

#line 683
        }

#line 683
        trailCoverage_1 = _S415 * _S440 * (0.07000000029802322 + 0.87999999523162842 * _S442 * _S443) * trailCoverage_1;

#line 676
    }
    else
    {

#line 676
        trailCoverage_1 = 0.0;

#line 676
    }

#line 686
    float _S444 = mix(open_3, _S439, _S415);
    if(_S376)
    {

#line 687
        _S392 = shore_3 < (_S395.w);

#line 687
    }
    else
    {

#line 687
        _S392 = false;

#line 687
    }

#line 687
    if(_S392)
    {
        float _S445 = shore_3 / _S395.w;

#line 694
        float _S446 = mix(0.5, (_S438 - 0.5) * 2.0, 1.0 - smoothstep(0.11999999731779099, 0.60000002384185791, _S441));
        float _S447 = shoreFilm_0(shore_3, _S446);

#line 695
        shore_3 = mix((1.0 - _S445) * _S438, shoreFoam_0(_S445, smoothstep(0.00999999977648258, 0.2199999988079071, _S412), _S446, _S436.z), _S415);

#line 695
        filmColumn_1 = _S447;

#line 687
    }
    else
    {

#line 492
        float _S448 = shore_3;

#line 492
        shore_3 = 0.0;

#line 492
        filmColumn_1 = _S448;

#line 492
    }

#line 700
    float _S449 = max(shore_3, _S444);
    float _S450 = max(_S449, trailCoverage_1);

    if((kernelContext_10->push_0->light_0.w) > 0.5)
    {

#line 703
        _S392 = _S376;

#line 703
    }
    else
    {

#line 703
        _S392 = false;

#line 703
    }

#line 703
    if(_S392)
    {

#line 703
        _S392 = (_S364.y) > 0.0;

#line 703
    }
    else
    {

#line 703
        _S392 = false;

#line 703
    }

#line 703
    float coverage_1;

#line 703
    if(_S392)
    {

#line 703
        coverage_1 = swashCoverage_0(filmColumn_1, saturate(_S450));

#line 703
    }
    else
    {

#line 703
        coverage_1 = 1.0;

#line 703
    }



    float3 foamRadiance_2 = float3(0.89999997615814209)  * (kernelContext_10->push_0->ambient_0.xyz + _S369 * float3(_S370) );

#line 707
    float3 _S451 = seenThroughAir_0(table_words_8, _S363, refracted_8, reflected_2, _S432, _S435, mix(foamRadiance_2, mix(foamRadiance_2, float3(dot(foamRadiance_2, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S450 - _S449) / max(_S450, 0.00009999999747379))) ), _S450, kernelContext_10);

#line 707
    float3 _S452 = tonemap_0(_S451, kernelContext_10);

#line 718
    return float4(_S452, coverage_1);
}


#line 28 "../../../src/rendering/shaders/cy/underwater.slang"
float3 cyThroughWater_0(float3 source_1, float3 extinction_1, float3 background_0, float metres_0)
{
    float3 _S453 = exp(- max(extinction_1, float3(0.0) ) * float3(max(metres_0, 0.0)) );
    return background_0 * _S453 + (float3(1.0)  - _S453) * source_1;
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
int2 submergedLookup_0(WaterParams_0 device* _S454, int _S455, float3 _S456, int2 _S457, KernelContext_0 thread* kernelContext_11)
{

#line 60
    WaterParams_0 device* _S458 = _S454+_S455;

#line 729 "water.slang"
    float4 _S459 = float4(_S456, 1.0);
    float _S460 = dot(kernelContext_11->push_0->row3_0, _S459);
    if(_S460 <= 0.00100000004749745)
    {

#line 732
        return _S457;
    }
    float2 _S461 = float2(dot(kernelContext_11->push_0->row0_0, _S459), dot(kernelContext_11->push_0->row1_0, _S459)) / float2(_S460)  * float2(0.5, -0.5) + float2(0.5) ;

#line 734
    bool _S462;
    if(any(_S461 < (float2(0.0) )))
    {

)cy_msl",
    R"cy_msl(#line 735
        _S462 = true;

#line 735
    }
    else
    {

#line 735
        _S462 = any(_S461 >= (float2(1.0) ));

#line 735
    }

#line 735
    if(_S462)
    {

#line 736
        return _S457;
    }

#line 736
    int2 _S463 = clampPixel_0(_S454, _S455, int2(_S461 * _S458->viewport_0.xy));
    return _S463;
}


#line 737
float4 shadeSubmergedSurface_0(const VertexOutput_0 thread* _S464, WaterParams_0 device* _S465, int _S466, KernelContext_0 thread* kernelContext_12)
{

#line 737
    WaterParams_0 device* _S467 = _S465+_S466;

#line 737
    float3 _S468 = _S464->world_0;

#line 743
    float3 _S469 = normalize(_S464->world_0 - kernelContext_12->push_0->eye_0.xyz);
    float3 normal_10 = normalize(_S464->normal_0);

#line 744
    float3 normal_11;
    if((dot(normal_10, _S469)) > 0.0)
    {

#line 745
        normal_11 = - normal_10;

#line 745
    }
    else
    {

#line 745
        normal_11 = normal_10;

#line 745
    }

    float _S470 = saturate(- dot(normal_11, _S469));

#line 747
    float4 _S471 = _S467->dive_0;
    float _S472 = _S467->dive_0.w;
    float _S473 = 1.0 - _S472 * _S472 * (1.0 - _S470 * _S470);
    int2 _S474 = int2(_S464->clip_0.xy);
    float _S475 = length(_S468 - kernelContext_12->push_0->eye_0.xyz);
    float _S476 = max(12.0, _S475 * 2.0);
    float3 _S477 = kernelContext_12->push_0->sun_0.xyz;

#line 753
    float _S478 = sunThroughClouds_0(_S468, kernelContext_12);
    float3 _S479 = _S467->inScatter_0.xyz * (kernelContext_12->push_0->ambient_0.xyz + float3(0.34999999403953552)  * (_S477 * float3(_S478)  * float3(saturate(- kernelContext_12->push_0->light_0.y)) )) * float3(_S471.z) ;

#line 754
    float3 _S480 = float3(_S476) ;

#line 754
    int2 _S481 = submergedLookup_0(_S465, _S466, _S468 + reflect(_S469, normal_11) * _S480, _S474, kernelContext_12);



    int3 _S482 = int3(_S481, int(0));

#line 758
    float _S483 = ((kernelContext_12->water_0->refractionDepth_0).read(vec<uint,2>(((_S482)).xy), uint(((_S482)).z)).x);

#line 758
    float3 reflected_3;

    if(_S483 > 0.0)
    {

#line 760
        float3 _S484 = worldAt_0(_S465, _S466, float2(_S481) + float2(0.5) , _S483);


        if((_S484.y) < (_S468.y))
        {

#line 763
            float3 _S485 = untonemap_0(((kernelContext_12->water_0->refraction_0).read(vec<uint,2>(((_S482)).xy), uint(((_S482)).z))).xyz, kernelContext_12);

#line 763
            reflected_3 = cyThroughWater_0(_S479, _S467->extinction_0.xyz, _S485, length(_S484 - _S468));

#line 763
        }
        else
        {

#line 763
            reflected_3 = _S479;

#line 763
        }

#line 760
    }
    else
    {

#line 760
        reflected_3 = _S479;

#line 760
    }

#line 760
    float3 background_1;

#line 771
    if(_S473 > 0.0)
    {
        float _S486 = sqrt(_S473);
        float _S487 = _S472 * _S470;

#line 774
        float _S488 = _S487 - _S486;

#line 774
        int2 _S489 = submergedLookup_0(_S465, _S466, _S468 + (float3(_S472)  * _S469 + float3(_S488)  * normal_11) * _S480, _S474, kernelContext_12);

        int3 _S490 = int3(_S489, int(0));

#line 776
        float3 _S491 = untonemap_0(((kernelContext_12->water_0->reflection_0).read(vec<uint,2>(((_S490)).xy), uint(((_S490)).z))).xyz, kernelContext_12);
        float _S492 = _S488 / max(_S487 + _S486, 0.00000999999974738);
        float _S493 = _S472 * _S486;

#line 778
        float _S494 = (_S470 - _S493) / max(_S470 + _S493, 0.00000999999974738);

#line 778
        background_1 = mix(_S491, reflected_3, float3(saturate(0.5 * (_S492 * _S492 + _S494 * _S494))) );

#line 771
    }
    else
    {

#line 771
        background_1 = reflected_3;

#line 771
    }

#line 771
    float3 _S495 = tonemap_0(mix(background_1, cyThroughWater_0(_S479, _S467->extinction_0.xyz, background_1, _S475), float3(smoothstep(0.0, 1.0, _S471.x)) ), kernelContext_12);

#line 786
    return float4(_S495, 1.0);
}


[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S496 [[stage_in]], float4 clip_1 [[position]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]])
{

#line 790
    thread KernelContext_0 kernelContext_13;

#line 790
    (&kernelContext_13)->water_0 = water_1;

#line 790
    (&kernelContext_13)->push_0 = push_1;

#line 790
    (&kernelContext_13)->cloudShadow_0 = cloudShadow_1;

#line 790
    WaterParams_0 device* _S497 = water_1->params_0;

#line 790
    bool _S498;


    if(((water_1->params_0+int(0))->dive_0.y) > 0.0)
    {

#line 793
        _S498 = (_S496.world_3.y) >= ((&kernelContext_13)->push_0->eye_0.y);

#line 793
    }
    else
    {

#line 793
        _S498 = false;

#line 793
    }

#line 793
    if(_S498)
    {

#line 793
        thread VertexOutput_0 _S499;

#line 793
        (&_S499)->clip_0 = clip_1;

#line 793
        (&_S499)->world_0 = _S496.world_3;

#line 793
        (&_S499)->normal_0 = _S496.normal_9;

#line 793
        (&_S499)->color_0 = _S496.color_1;

#line 793
        float4 _S500 = shadeSubmergedSurface_0(&_S499, _S497, int(0), &kernelContext_13);

#line 793
        pixelOutput_0 _S501 = { _S500 };
        return _S501;
    }

#line 794
    float4 device* table_words_10 = (&kernelContext_13)->cloudShadow_0->aerial_0;



    bool _S502 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 798
    float4 _S503;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S502)
        {

#line 801
            thread VertexOutput_0 _S504;

#line 801
            (&_S504)->clip_0 = clip_1;

#line 801
            (&_S504)->world_0 = _S496.world_3;

#line 801
            (&_S504)->normal_0 = _S496.normal_9;

#line 801
            (&_S504)->color_0 = _S496.color_1;

#line 801
            float4 _S505 = shadeWater_3(&_S504, table_words_10, &kernelContext_13);

#line 801
            _S503 = _S505;

#line 801
        }
        else
        {

#line 801
            thread VertexOutput_0 _S506;

#line 801
            (&_S506)->clip_0 = clip_1;

#line 801
            (&_S506)->world_0 = _S496.world_3;

#line 801
            (&_S506)->normal_0 = _S496.normal_9;

#line 801
            (&_S506)->color_0 = _S496.color_1;

#line 801
            float4 _S507 = shadeWater_2(&_S506, table_words_10, &kernelContext_13);

)cy_msl",
    R"cy_msl(#line 801
            _S503 = _S507;

#line 801
        }

#line 801
        pixelOutput_0 _S508 = { _S503 };

#line 801
        return _S508;
    }
    if(_S502)
    {

#line 803
        thread VertexOutput_0 _S509;

#line 803
        (&_S509)->clip_0 = clip_1;

#line 803
        (&_S509)->world_0 = _S496.world_3;

#line 803
        (&_S509)->normal_0 = _S496.normal_9;

#line 803
        (&_S509)->color_0 = _S496.color_1;

#line 803
        float4 _S510 = shadeWater_1(&_S509, table_words_10, &kernelContext_13);

#line 803
        _S503 = _S510;

#line 803
    }
    else
    {

#line 803
        thread VertexOutput_0 _S511;

#line 803
        (&_S511)->clip_0 = clip_1;

#line 803
        (&_S511)->world_0 = _S496.world_3;

#line 803
        (&_S511)->normal_0 = _S496.normal_9;

#line 803
        (&_S511)->color_0 = _S496.color_1;

#line 803
        float4 _S512 = shadeWater_0(&_S511, table_words_10, &kernelContext_13);

#line 803
        _S503 = _S512;

#line 803
    }

#line 803
    pixelOutput_0 _S513 = { _S503 };

#line 803
    return _S513;
}

)cy_msl");

}  // namespace cy::sample::world
