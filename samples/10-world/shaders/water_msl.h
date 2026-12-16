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


#line 104 "water.slang"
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


#line 189
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_2;
    float3 color_2;
};


#line 189
[[vertex]] waterVertex_Result_0 waterVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 200
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_2 = _S1.normal_1;
    (&output_0)->color_2 = _S1.color_1;

#line 206
    thread waterVertex_Result_0 _S3;

#line 206
    (&_S3)->clip_0 = output_0.clip_1;

#line 206
    (&_S3)->world_0 = output_0.world_1;

#line 206
    (&_S3)->normal_0 = output_0.normal_2;

#line 206
    (&_S3)->color_0 = output_0.color_2;

#line 206
    return _S3;
}

)cy_msl";

/// water_fragment.metal, 82763 bytes.
inline const auto kWaterFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 189 "water.slang"
struct VertexOutput_0
{
    float4 clip_0;
    float3 world_0;
    float3 normal_0;
    float3 color_0;
};


#line 99 "../../../src/rendering/shaders/cy/field.slang"
struct WaterCloudShadow_default_0
{
    uint device* field_0;
    float4 device* placement_0;
    float4 device* aerial_0;
};


#line 122 "water.slang"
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
    array<float4, int(16)> trains_0;
    array<float4, int(4)> phases_0;
    array<float4, int(7)> ripples_0;
};


#line 665
struct WaterSurface_default_0
{
    texture2d<float, access::sample> refraction_0;
    texture2d<float, access::sample> refractionDepth_0;
    texture2d<float, access::sample> reflection_0;
    WaterParams_0 device* params_0;
};


#line 104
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


#line 5319 "core.meta.slang"
struct KernelContext_0
{
    WaterCloudShadow_default_0 constant* cloudShadow_0;
    WaterSurface_default_0 constant* water_0;
    WorldPush_0 constant* push_0;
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

#line 293
            if(entryLayer_0 == layer_1)
            {

)cy_msl",
    R"cy_msl(#line 293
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

#line 187
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 187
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

#line 449
    *result_0 = _S25;

    thread CyFieldTile_0 centre_1;
    (&centre_1)->layer_0 = layer_2;
    int _S26 = cyFieldFloorDiv_0(cyFieldIfloor_0(x_2 / header_5->cellMetres_0), int(16));

)cy_msl",
    R"cy_msl(#line 453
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

#line 524
                                _S43 = base_1[_S41];

)cy_msl",
    R"cy_msl(#line 524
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


#line 225 "water.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_0)
{
    float4 placement_1 = kernelContext_0->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 230
    float _S53 = cyCloudShadowAtImage_0(kernelContext_0->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S53;
}


#line 10027 "hlsl.meta.slang"
float3 worldAt_0(WaterParams_0 device* _S54, int _S55, float2 _S56, float _S57)
{

#line 10027
    WaterParams_0 device* _S58 = _S54+_S55;

#line 262 "water.slang"
    float4 _S59 = float4(_S56.x * 2.0 / _S58->viewport_0.x - 1.0, 1.0 - _S56.y * 2.0 / _S58->viewport_0.y, _S57, 1.0);



    return float3(dot(_S58->inverse0_0, _S59), dot(_S58->inverse1_0, _S59), dot(_S58->inverse2_0, _S59)) / float3(dot(_S58->inverse3_0, _S59)) ;
}


#line 9043 "hlsl.meta.slang"
int2 clampPixel_0(WaterParams_0 device* _S60, int _S61, int2 _S62)
{

#line 271 "water.slang"
    return clamp(_S62, int2(int(0), int(0)), int2((_S60+_S61)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 219
float3 untonemap_0(float3 display_0)
{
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

#line 321 "water.slang"
    uint _S71 = min(uint(_S69->caustic_0.x), 16U);

#line 321
    uint index_5 = 0U;

#line 321
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 322
        if(index_5 < _S71)
        {
        }
        else
        {

#line 322
            break;
        }


        float _S72 = _S69->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S72 * _S68 * 0.63661974668502808) * _S69->trains_0[index_5].w * _S72 * _S72 * cos(dot(_S69->trains_0[index_5].xy, _S66) * _S72 + _S69->phases_0[index_5 / 4U][index_5 % 4U]);

#line 322
        index_5 = index_5 + 1U;

#line 322
        laplacian_0 = laplacian_1;

#line 322
    }

#line 331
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

#line 21
    v_1 = _S74;
    v_1.x = v_1.x + _S74.y * _S74.z;
    v_1.y = v_1.y + v_1.z * v_1.x;
    v_1.z = v_1.z + v_1.x * v_1.y;
    return v_1;
}

)cy_msl",
    R"cy_msl(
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


#line 336 "water.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 211
float3 tonemap_0(float3 radiance_0)
{

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
}


#line 428
float4 shadeWater_0(const VertexOutput_0 thread* input_0, float4 device* table_words_0, KernelContext_0 thread* kernelContext_1)
{

#line 428
    WaterParams_0 device* _S81 = kernelContext_1->water_0->params_0;

#line 428
    WaterParams_0 device* _S82 = kernelContext_1->water_0->params_0+int(0);

#line 433
    float3 normal_1 = normalize(input_0->normal_0);

#line 433
    float3 _S83 = input_0->world_0;
    float3 _S84 = normalize(kernelContext_1->push_0->eye_0.xyz - input_0->world_0);

#line 434
    float3 normal_2;
    if((dot(normal_1, _S84)) < 0.0)
    {

#line 435
        normal_2 = - normal_1;

#line 435
    }
    else
    {

#line 435
        normal_2 = normal_1;

#line 435
    }

#line 443
    float3 _S85 = kernelContext_1->push_0->sun_0.xyz;

#line 443
    float _S86 = sunThroughClouds_0(_S83, kernelContext_1);

#line 443
    float3 _S87 = _S85 * float3(_S86) ;
    float _S88 = saturate(dot(normal_2, - kernelContext_1->push_0->light_0.xyz));


    float3 _S89 = kernelContext_1->push_0->ambient_0.xyz + _S87 * float3(saturate(- kernelContext_1->push_0->light_0.y)) ;

#line 447
    float4 _S90 = input_0->clip_0;

#line 453
    int2 _S91 = int2(input_0->clip_0.xy);
    int3 _S92 = int3(_S91, int(0));

#line 454
    float _S93 = ((kernelContext_1->water_0->refractionDepth_0).read(vec<uint,2>(((_S92)).xy), uint(((_S92)).z)).x);
    bool _S94 = _S93 > 0.0;

#line 455
    float2 _S95 = float2(0.5) ;

#line 455
    float3 _S96 = worldAt_0(_S81, int(0), float2(_S91) + _S95, _S93);

#line 455
    float shore_0;

    if(_S94)
    {

#line 457
        shore_0 = max(_S83.y - _S96.y, 0.0);

#line 457
    }
    else
    {

#line 457
        shore_0 = 10000.0;

#line 457
    }

    float2 _S97 = _S96.xz;

#line 459
    float _S98 = max(length(dfdx(_S97)), length(dfdy(_S97)));

#line 464
    float2 _S99 = normal_2.xz;

#line 464
    float4 _S100 = _S82->viewport_0;

#line 464
    int2 _S101 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S82->viewport_0.z)  * float2(saturate(shore_0 * 0.5)) )));



    int3 _S102 = int3(_S101, int(0));

#line 468
    float bentDepth_0 = ((kernelContext_1->water_0->refractionDepth_0).read(vec<uint,2>(((_S102)).xy), uint(((_S102)).z)).x);

#line 468
    bool _S103;
    if(bentDepth_0 > (_S90.z))
    {

#line 469
        _S103 = true;

#line 469
    }
    else
    {

#line 469
        if(_S94)
        {

#line 469
            _S103 = bentDepth_0 <= 0.0;

#line 469
        }
        else
        {

#line 469
            _S103 = false;

#line 469
        }

#line 469
    }

#line 469
    float bentDepth_1;

#line 469
    int2 bentPixel_0;

#line 469
    if(_S103)
    {

#line 469
        bentPixel_0 = _S91;

#line 469
        bentDepth_1 = _S93;

#line 469
    }
    else
    {

#line 469
        bentPixel_0 = _S101;

#line 469
        bentDepth_1 = bentDepth_0;

#line 469
    }

#line 469
    float3 _S104 = worldAt_0(_S81, int(0), float2(bentPixel_0) + _S95, bentDepth_1);

#line 475
    bool _S105 = bentDepth_1 > 0.0;

#line 475
    if(_S105)
    {

#line 475
        bentDepth_1 = length(_S104 - _S83);

#line 475
    }
    else
    {

#line 475
        bentDepth_1 = 10000.0;

#line 475
    }

#line 475
    float4 _S106 = _S82->extinction_0;



    float3 _S107 = exp(- _S82->extinction_0.xyz * float3(bentDepth_1) );

#line 489
    int3 _S108 = int3(bentPixel_0, int(0));

#line 489
    float3 bedRadiance_0 = untonemap_0(((kernelContext_1->water_0->refraction_0).read(vec<uint,2>(((_S108)).xy), uint(((_S108)).z))).xyz);

#line 489
    float4 _S109 = _S82->surface_0;

#line 500
    float _S110 = _S82->surface_0.z;

#line 500
    if(_S110 > 0.0)
    {

#line 500
        _S103 = _S105;

#line 500
    }
    else
    {

#line 500
        _S103 = false;

#line 500
    }

#line 500
    float3 bedRadiance_1;

#line 500
    if(_S103)
    {

)cy_msl",
    R"cy_msl(
        float _S111 = max(_S109.x - _S104.y, 0.0);
        float3 _S112 = _S87 * float3(saturate(- kernelContext_1->push_0->light_0.y)) ;
        float3 _S113 = float3(1.0) ;

#line 506
        float _S114 = dot(_S112, _S113) / max(dot(_S112 + kernelContext_1->push_0->ambient_0.xyz, _S113), 9.99999997475242708e-07);
        float _S115 = exp(- _S106.y * _S111);

#line 507
        float _S116 = causticFocus_0(_S81, int(0), _S104.xz, _S111, _S98);

#line 507
        bedRadiance_1 = bedRadiance_0 * float3((1.0 + _S110 * _S114 * _S115 * (_S116 - 1.0))) ;

#line 500
    }
    else
    {

#line 500
        bedRadiance_1 = bedRadiance_0;

#line 500
    }

#line 500
    float4 _S117 = _S82->inScatter_0;

#line 523
    float3 refracted_0 = bedRadiance_1 * _S107 + (float3(1.0)  - _S107) * _S82->inScatter_0.xyz * _S89;

#line 523
    int2 _S118 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S100.w) )));

#line 558
    int3 _S119 = int3(_S118, int(0));

    float _S120 = _S117.w;

#line 588
    float3 lit_0 = mix(refracted_0, untonemap_0(((kernelContext_1->water_0->reflection_0).read(vec<uint,2>(((_S119)).xy), uint(((_S119)).z))).xyz), float3((_S120 + (1.0 - _S120) * pow(1.0 - saturate(dot(normal_2, _S84)), 5.0))) ) + _S87 * float3(pow(saturate(dot(normal_2, normalize(- kernelContext_1->push_0->light_0.xyz + _S84))), 120.0))  * float3(kernelContext_1->push_0->sun_0.w) ;

#line 593
    float _S121 = _S106.w;

#line 593
    if(_S121 > 0.0)
    {

#line 593
        _S103 = _S94;

#line 593
    }
    else
    {

#line 593
        _S103 = false;

#line 593
    }

#line 593
    if(_S103)
    {

#line 593
        shore_0 = saturate(1.0 - shore_0 / _S121) * foamBreakup_0(_S83.xz, _S109.y);

#line 593
    }
    else
    {

#line 593
        shore_0 = 0.0;

#line 593
    }

#line 598
    float open_0 = saturate((input_0->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 656
    return float4(tonemap_0(mix(lit_0, float3(0.89999997615814209)  * (kernelContext_1->push_0->ambient_0.xyz + _S87 * float3(_S88) ), float3(max(max(shore_0, open_0), 0.0)) )), 1.0);
}


#line 13885 "hlsl.meta.slang"
float3 microWaterNormal_0(WaterParams_0 device* _S122, int _S123, float3 _S124, float2 _S125)
{

#line 13885
    WaterParams_0 device* _S126 = _S122+_S123;

#line 347 "water.slang"
    float2 _S127 = dfdx(_S125);
    float2 _S128 = dfdy(_S125);
    float2 _S129 = float2(0.0) ;

#line 349
    uint i_0 = 0U;

#line 349
    float2 slope_0 = _S129;
    for(;;)
    {

#line 350
        if(i_0 < 7U)
        {
        }
        else
        {

#line 350
            break;
        }

        float2 _S130 = _S126->ripples_0[i_0].xy;


        float2 slope_1 = slope_0 + normalize(_S130) * float2((cos(dot(_S130, _S125) + _S126->ripples_0[i_0].z) * _S126->ripples_0[i_0].w * (1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(_S130, _S127)), abs(dot(_S130, _S128))))))) ;

#line 350
        i_0 = i_0 + 1U;

#line 350
        slope_0 = slope_1;

#line 350
    }

#line 350
    float _S131;

#line 359
    if((_S124.y) < 0.0)
    {

#line 359
        _S131 = -1.0;

#line 359
    }
    else
    {

#line 359
        _S131 = 1.0;

#line 359
    }
    return normalize(_S124 - float3(slope_0.x, 0.0, slope_0.y) * float3((_S131 * _S126->caustic_0.z)) );
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S132, int _S133, float2 _S134, float _S135, float _S136, float _S137, float3 _S138, KernelContext_0 thread* kernelContext_2)
{

#line 9081
    WaterParams_0 device* _S139 = _S132+_S133;

#line 280 "water.slang"
    float2 _S140 = clamp(_S134, float2(0.0) , _S139->viewport_0.xy - float2(1.0) );
    int2 _S141 = int2(floor(_S140));
    float2 _S142 = fract(_S140);
    float _S143 = clamp(0.34999999403953552 + _S137, 0.34999999403953552, 1.29999995231628418);
    float3 _S144 = float3(0.0) ;

#line 284
    int y_4 = int(0);

#line 284
    float3 sum_0 = _S144;

#line 284
    float total_0 = 0.0;

    for(;;)
    {

#line 286
        if(y_4 < int(2))
        {
        }
        else
        {

#line 286
            break;
        }

#line 286
        int x_5 = int(0);

#line 286
        float3 sum_1 = sum_0;

#line 286
        float total_1 = total_0;

        for(;;)
        {

#line 288
            if(x_5 < int(2))
            {
            }
            else
            {

#line 288
                break;
            }

#line 288
            int2 _S145 = clampPixel_0(_S132, _S133, _S141 + int2(x_5, y_4));


            int3 _S146 = int3(_S145, int(0));

#line 291
            float _S147 = ((kernelContext_2->water_0->refractionDepth_0).read(vec<uint,2>(((_S146)).xy), uint(((_S146)).z)).x);

#line 291
            bool _S148;
            if(_S147 <= 0.0)
            {

#line 292
                _S148 = true;

#line 292
            }
            else
            {

#line 292
                _S148 = _S147 > _S135;

#line 292
            }

#line 292
            if(_S148)
            {

#line 293
                x_5 = x_5 + int(1);

#line 288
                continue;
            }

#line 288
            float3 _S149 = worldAt_0(_S132, _S133, float2(_S145) + float2(0.5) , _S147);

#line 294
            float _S150 = _S149.y;
            if(_S150 > (_S139->surface_0.x + 0.05999999865889549))
            {

#line 296
                x_5 = x_5 + int(1);

#line 288
                continue;
            }

#line 297
            float _S151 = 1.0 - smoothstep(0.10000000149011612, _S143, abs(_S150 - _S136));

#line 297
            float _S152;
            if(x_5 == int(0))
            {

#line 298
                _S152 = 1.0 - _S142.x;

#line 298
            }
            else
            {

#line 298
                _S152 = _S142.x;

#line 298
            }

#line 298
            float _S153;

#line 298
            if(y_4 == int(0))
            {

)cy_msl",
    R"cy_msl(#line 298
                _S153 = 1.0 - _S142.y;

#line 298
            }
            else
            {

#line 298
                _S153 = _S142.y;

#line 298
            }

#line 298
            float _S154 = _S152 * _S153 * _S151;

            float total_2 = total_1 + _S154;

#line 300
            sum_1 = sum_1 + float3(_S154)  * untonemap_0(((kernelContext_2->water_0->refraction_0).read(vec<uint,2>(((_S146)).xy), uint(((_S146)).z))).xyz);

#line 300
            total_1 = total_2;

#line 288
            x_5 = x_5 + int(1);

#line 288
        }

#line 286
        y_4 = y_4 + int(1);

#line 286
        sum_0 = sum_1;

#line 286
        total_0 = total_1;

#line 286
    }

#line 303
    if(total_0 > 0.00999999977648258)
    {

#line 303
        sum_0 = sum_0 / float3(total_0) ;

#line 303
    }
    else
    {

#line 303
        sum_0 = _S138;

#line 303
    }

#line 303
    return sum_0;
}


#line 395
float3 filteredWaterReflection_0(WaterParams_0 device* _S155, int _S156, float2 _S157, float _S158, float _S159, KernelContext_0 thread* kernelContext_3)
{

#line 395
    WaterParams_0 device* _S160 = _S155+_S156;

#line 395
    float4 _S161 = _S160->viewport_0;

#line 395
    float2 _S162 = float2(1.0) ;

#line 371
    float2 _S163 = clamp(_S157, float2(0.0) , _S160->viewport_0.xy - _S162);
    int2 _S164 = int2(floor(_S163 + float2(0.5) ));
    float _S165 = _S160->caustic_0.z;

#line 373
    float2 _S166 = _S162 / (_S162 + float2((_S165 * _S158))  * float2(0.5, 0.41999998688697815));
    float2 _S167 = _S163 - float2(_S164);
    float3 _S168 = float3(0.0) ;

#line 375
    int y_5 = int(-1);

#line 375
    float3 radiance_1 = _S168;

#line 375
    float total_3 = 0.0;

    for(;;)
    {

#line 377
        if(y_5 <= int(1))
        {
        }
        else
        {

#line 377
            break;
        }

#line 377
        int x_6 = int(-1);

        for(;;)
        {

#line 379
            if(x_6 <= int(1))
            {
            }
            else
            {

#line 379
                break;
            }
            int2 _S169 = int2(x_6, y_5);
            float2 _S170 = saturate(_S162 - abs(float2(_S169) - _S167) * _S166);
            float _S171 = _S170.x * _S170.y;

#line 383
            int2 _S172 = clampPixel_0(_S155, _S156, _S164 + _S169);

            int3 _S173 = int3(_S172, int(0));

#line 385
            float3 radiance_2 = radiance_1 + float3(_S171)  * untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S173)).xy), uint(((_S173)).z))).xyz);
            float total_4 = total_3 + _S171;

#line 379
            x_6 = x_6 + int(1);

#line 379
            radiance_1 = radiance_2;

#line 379
            total_3 = total_4;

#line 379
        }

#line 377
        y_5 = y_5 + int(1);

#line 377
    }

#line 389
    float3 _S174 = radiance_1 / float3(max(total_3, 0.00009999999747379)) ;

#line 394
    float2 _S175 = float2(((3.0 + 39.0 * _S159) * (0.34999999403953552 + 0.64999997615814209 * _S158) * (_S161.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S176 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 395
    uint i_1 = 0U;

#line 395
    float3 farRadiance_0 = _S168;


    for(;;)
    {

#line 398
        if(i_1 < 4U)
        {
        }
        else
        {

#line 398
            break;
        }
        float2 _S177 = _S176[i_1] * _S175;

#line 400
        int2 _S178 = clampPixel_0(_S155, _S156, int2(round(_S163 + _S177)));

#line 400
        int2 _S179 = clampPixel_0(_S155, _S156, int2(round(_S163 - _S177)));


        int3 _S180 = int3(_S178, int(0));
        int3 _S181 = int3(_S179, int(0));

#line 404
        float3 farRadiance_1 = farRadiance_0 + untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S180)).xy), uint(((_S180)).z))).xyz) + untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S181)).xy), uint(((_S181)).z))).xyz);

#line 398
        i_1 = i_1 + 1U;

#line 398
        farRadiance_0 = farRadiance_1;

#line 398
    }

#line 407
    return mix(_S174, farRadiance_0 * float3(0.125) , float3((_S165 * smoothstep(0.05000000074505806, 0.43000000715255737, _S159) * (0.51999998092651367 + 0.43000000715255737 * _S158))) );
}



float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S182 = roughness_0 * roughness_0;

    float _S183 = _S182 / max(_S182, 1.0 - (1.0 - _S182) * normalDotHalf_0 * normalDotHalf_0);
    return _S183 * _S183;
}


#line 11 "swash_coverage.h"
float swashCoverage_0(float column_0, float foam_0)
{


    float t_0 = saturate(column_0 * 5.0);

    float film_0 = t_0 * t_0 * (3.0 - 2.0 * t_0);
    float _S184 = (1.0 - film_0) * foam_0;

#line 18
    float _S185;

#line 18
    if(t_0 < 0.10000000149011612)
    {

#line 18
        _S185 = t_0 * 10.0;

#line 18
    }
    else
    {

#line 18
        _S185 = 1.0;

#line 18
    }

#line 18
    return film_0 + _S184 * _S185;
}


#line 428 "water.slang"
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_4)
{

#line 428
    WaterParams_0 device* _S186 = kernelContext_4->water_0->params_0;

#line 428
    WaterParams_0 device* _S187 = kernelContext_4->water_0->params_0+int(0);

#line 433
    float3 normal_3 = normalize(input_1->normal_0);

#line 433
    float3 _S188 = input_1->world_0;
    float3 _S189 = normalize(kernelContext_4->push_0->eye_0.xyz - input_1->world_0);

#line 434
    float3 normal_4;
    if((dot(normal_3, _S189)) < 0.0)
    {

#line 435
        normal_4 = - normal_3;

#line 435
    }
    else
    {

#line 435
        normal_4 = normal_3;

#line 435
    }

#line 442
    float2 _S190 = _S188.xz;

#line 442
    float3 _S191 = microWaterNormal_0(_S186, int(0), normal_4, _S190);
    float3 _S192 = kernelContext_4->push_0->sun_0.xyz;

)cy_msl",
    R"cy_msl(#line 443
    float _S193 = sunThroughClouds_0(_S188, kernelContext_4);

#line 443
    float3 _S194 = _S192 * float3(_S193) ;
    float _S195 = saturate(dot(normal_4, - kernelContext_4->push_0->light_0.xyz));


    float3 _S196 = kernelContext_4->push_0->ambient_0.xyz + _S194 * float3(saturate(- kernelContext_4->push_0->light_0.y)) ;

#line 447
    float4 _S197 = input_1->clip_0;

#line 453
    int2 _S198 = int2(input_1->clip_0.xy);
    int3 _S199 = int3(_S198, int(0));

#line 454
    float _S200 = ((kernelContext_4->water_0->refractionDepth_0).read(vec<uint,2>(((_S199)).xy), uint(((_S199)).z)).x);
    bool _S201 = _S200 > 0.0;
    float2 _S202 = float2(_S198);

#line 456
    float2 _S203 = float2(0.5) ;

#line 456
    float3 _S204 = worldAt_0(_S186, int(0), _S202 + _S203, _S200);

#line 456
    float coverage_0;
    if(_S201)
    {

#line 457
        coverage_0 = max(_S188.y - _S204.y, 0.0);

#line 457
    }
    else
    {

#line 457
        coverage_0 = 10000.0;

#line 457
    }

    float2 _S205 = _S204.xz;

#line 459
    float _S206 = max(length(dfdx(_S205)), length(dfdy(_S205)));

#line 459
    float shore_1;


    if(_S201)
    {

#line 462
        shore_1 = _S187->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, coverage_0));

#line 462
    }
    else
    {

#line 462
        shore_1 = 0.0;

#line 462
    }

    float2 _S207 = normal_4.xz;

#line 464
    float4 _S208 = _S187->viewport_0;

#line 464
    float _S209 = _S187->viewport_0.z;

#line 464
    float2 _S210 = _S207 * float2(_S209)  * float2(saturate(coverage_0 * 0.5)) ;
    float2 _S211 = _S191.xz - _S207;

#line 465
    float2 _S212 = _S211 * float2((shore_1 * 0.25999999046325684 * _S209)) ;
    float2 _S213 = _S210 + _S212;

#line 466
    int2 _S214 = clampPixel_0(_S186, int(0), _S198 + int2(round(_S213)));

    int3 _S215 = int3(_S214, int(0));

#line 468
    float bentDepth_2 = ((kernelContext_4->water_0->refractionDepth_0).read(vec<uint,2>(((_S215)).xy), uint(((_S215)).z)).x);
    float _S216 = _S197.z;

#line 469
    bool _S217;

#line 469
    if(bentDepth_2 > _S216)
    {

#line 469
        _S217 = true;

#line 469
    }
    else
    {

#line 469
        if(_S201)
        {

#line 469
            _S217 = bentDepth_2 <= 0.0;

#line 469
        }
        else
        {

#line 469
            _S217 = false;

#line 469
        }

#line 469
    }

#line 469
    float bentDepth_3;

#line 469
    int2 bentPixel_1;

#line 469
    if(_S217)
    {

#line 469
        bentPixel_1 = _S198;

#line 469
        bentDepth_3 = _S200;

#line 469
    }
    else
    {

#line 469
        bentPixel_1 = _S214;

#line 469
        bentDepth_3 = bentDepth_2;

#line 469
    }

#line 469
    float3 _S218 = worldAt_0(_S186, int(0), float2(bentPixel_1) + _S203, bentDepth_3);

#line 475
    bool _S219 = bentDepth_3 > 0.0;

#line 475
    if(_S219)
    {

#line 475
        bentDepth_3 = length(_S218 - _S188);

#line 475
    }
    else
    {

#line 475
        bentDepth_3 = 10000.0;

#line 475
    }

#line 475
    float4 _S220 = _S187->extinction_0;



    float3 _S221 = _S187->extinction_0.xyz;

#line 479
    float3 _S222 = exp(- _S221 * float3(bentDepth_3) );
    bool _S223 = shore_1 > 0.0;

#line 480
    float3 transmittance_0;

#line 480
    if(_S223)
    {

#line 480
        transmittance_0 = exp(- (_S221 * (float3(1.0)  - float3(shore_1)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_3) );

#line 480
    }
    else
    {

#line 480
        transmittance_0 = _S222;

#line 480
    }

#line 489
    int3 _S224 = int3(bentPixel_1, int(0));

#line 489
    float3 bedRadiance_2 = untonemap_0(((kernelContext_4->water_0->refraction_0).read(vec<uint,2>(((_S224)).xy), uint(((_S224)).z))).xyz);
    if(_S223)
    {

#line 490
        _S217 = _S219;

#line 490
    }
    else
    {

#line 490
        _S217 = false;

#line 490
    }

#line 490
    float3 bedRadiance_3;

#line 490
    if(_S217)
    {

#line 490
        float3 _S225 = shallowBedFilter_0(_S186, int(0), _S202 + _S213, _S216, _S218.y, _S206, bedRadiance_2, kernelContext_4);

#line 490
        bedRadiance_3 = mix(bedRadiance_2, _S225, float3(shore_1) );

#line 490
    }
    else
    {

#line 490
        bedRadiance_3 = bedRadiance_2;

#line 490
    }

#line 490
    float4 _S226 = _S187->surface_0;

#line 500
    float _S227 = _S187->surface_0.z;

#line 500
    if(_S227 > 0.0)
    {

#line 500
        _S217 = _S219;

#line 500
    }
    else
    {

#line 500
        _S217 = false;

#line 500
    }

#line 500
    float trailCoverage_0;

#line 500
    if(_S217)
    {


        float _S228 = max(_S226.x - _S218.y, 0.0);
        float3 _S229 = _S194 * float3(saturate(- kernelContext_4->push_0->light_0.y)) ;
        float3 _S230 = float3(1.0) ;

)cy_msl",
    R"cy_msl(#line 506
        float _S231 = dot(_S229, _S230) / max(dot(_S229 + kernelContext_4->push_0->ambient_0.xyz, _S230), 9.99999997475242708e-07);
        float _S232 = exp(- _S220.y * _S228);



        if(_S223)
        {

#line 511
            trailCoverage_0 = mix(_S206, max(_S206, 0.34999999403953552 + 0.15999999642372131 * _S228), shore_1);

#line 511
        }
        else
        {

#line 511
            trailCoverage_0 = _S206;

#line 511
        }

#line 511
        float _S233 = causticFocus_0(_S186, int(0), _S218.xz, _S228, trailCoverage_0);

#line 516
        if(_S223)
        {

#line 516
            shore_1 = 1.0 + (_S233 - 1.0) * (1.0 - 0.46000000834465027 * shore_1);

#line 516
        }
        else
        {

#line 516
            shore_1 = _S233;

#line 516
        }

#line 516
        bedRadiance_3 = bedRadiance_3 * float3((1.0 + _S227 * _S231 * _S232 * (shore_1 - 1.0))) ;

#line 500
    }

#line 500
    float4 _S234 = _S187->inScatter_0;

#line 523
    float3 refracted_1 = bedRadiance_3 * transmittance_0 + (float3(1.0)  - transmittance_0) * _S187->inScatter_0.xyz * _S196;

#line 528
    float _S235 = _S188.y - _S226.x;
    float _S236 = length(_S207);

#line 529
    float4 _S237 = _S187->caustic_0;

    float _S238 = _S187->caustic_0.z;
    float3 refracted_2 = refracted_1 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S194 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S235) * smoothstep(0.02500000037252903, 0.31999999284744263, _S236) * pow(saturate(dot(_S189, kernelContext_4->push_0->light_0.xyz)), 3.0) * _S238)) ;
    float _S239 = _S187->opticalDetail_0.x;

#line 533
    float3 refracted_3;

#line 533
    if(_S239 > 0.0)
    {

#line 533
        refracted_3 = refracted_2 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S194 * float3((0.31000000238418579 * _S239 * smoothstep(0.07999999821186066, 0.72000002861022949, _S235) * smoothstep(0.01499999966472387, 0.23999999463558197, _S236) * pow(saturate(dot(_S189, kernelContext_4->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_4->push_0->light_0.y))) ;

#line 533
    }
    else
    {

#line 533
        refracted_3 = refracted_2;

#line 533
    }

#line 553
    float _S240 = _S237.w;

#line 553
    float3 _S241 = filteredWaterReflection_0(_S186, int(0), _S202 + (_S207 + _S211 * float2(0.46000000834465027) ) * float2(_S208.w) , 1.0 - saturate(dot(normal_4, _S189)), _S240, kernelContext_4);

#line 560
    float _S242 = _S234.w;
    float _S243 = 1.0 - saturate(dot(_S191, _S189));

#line 573
    float3 _S244 = normalize(- kernelContext_4->push_0->light_0.xyz + _S189);

#line 578
    float _S245 = saturate(dot(_S191, _S244));

#line 588
    float3 lit_1 = mix(refracted_3, _S241, float3((_S242 + (1.0 - _S242) * (pow(_S243, 5.0) / (1.0 + 2.59999990463256836 * _S238 * _S240 * _S243 * _S243)))) ) + _S194 * float3(mix(pow(saturate(dot(normal_4, _S244)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S245, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S245, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_4->push_0->light_0.y), _S238))  * float3(kernelContext_4->push_0->sun_0.w) ;

#line 593
    float _S246 = _S220.w;

#line 593
    bool _S247 = _S246 > 0.0;

#line 593
    if(_S247)
    {

#line 593
        _S217 = _S201;

#line 593
    }
    else
    {

#line 593
        _S217 = false;

#line 593
    }

#line 593
    if(_S217)
    {

#line 593
        shore_1 = saturate(1.0 - coverage_0 / _S246) * foamBreakup_0(_S190, _S226.y);

#line 593
    }
    else
    {

#line 593
        shore_1 = 0.0;

#line 593
    }

#line 593
    float3 _S248 = input_1->color_0;

#line 598
    float open_1 = saturate((input_1->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 604
    float _S249 = _S226.y;

#line 604
    float _S250 = foamBreakup_0(_S190 * float2(1.70000004768371582)  + float2(2.0) , _S249);
    float _S251 = smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S250);


    float _S252 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S248.y));
    float _S253 = max(length(dfdx(_S190)), length(dfdy(_S190)));
    if(_S252 > 0.0)
    {



        float _S254 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S190 * float2(1.89999997615814209) , _S249 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S253));
        float _S255 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S250 - 0.5) * 2.0);
        if(_S201)
        {

#line 617
            bentDepth_3 = smoothstep(0.34999999403953552, 2.29999995231628418, coverage_0);

#line 617
        }
        else
        {

#line 617
            bentDepth_3 = 1.0;

#line 617
        }

#line 617
        trailCoverage_0 = _S238 * _S252 * (0.07000000029802322 + 0.87999999523162842 * _S254 * _S255) * bentDepth_3;

#line 610
    }
    else
    {

#line 610
        trailCoverage_0 = 0.0;

#line 610
    }

#line 620
    float _S256 = mix(open_1, _S251, _S238);
    if(_S201)
    {

#line 621
        _S217 = _S247;

#line 621
    }
    else
    {

#line 621
        _S217 = false;

#line 621
    }

#line 621
    if(_S217)
    {

        float _S257 = 1.0 - smoothstep(0.11999999731779099, 1.12000000476837158, coverage_0 / _S246);
        float _S258 = smoothstep(0.15000000596046448, 0.85000002384185791, (_S250 - 0.5) * 2.0 + _S257 * 0.43000000715255737);
        float _S259 = _S248.z;
        if(_S259 >= 0.99989998340606689)
        {

#line 627
            bentDepth_3 = saturate(_S259 - 1.0) * (0.36000001430511475 + 0.63999998569488525 * _S258);

#line 627
        }
        else
        {

#line 627
            bentDepth_3 = _S257 * _S258;

#line 627
        }

#line 627
        shore_1 = mix(shore_1, bentDepth_3, _S238);

#line 621
    }

#line 632
    float _S260 = max(shore_1, _S256);
    float _S261 = max(_S260, trailCoverage_0);

    if((kernelContext_4->push_0->light_0.w) > 0.5)
    {

#line 635
        _S217 = _S201;

#line 635
    }
    else
    {

#line 635
        _S217 = false;

#line 635
    }

#line 635
    if(_S217)
    {

#line 635
        _S217 = (_S189.y) > 0.0;

#line 635
    }
    else
    {

#line 635
        _S217 = false;

#line 635
    }

#line 635
    if(_S217)
    {

#line 635
        coverage_0 = swashCoverage_0(coverage_0, saturate(_S261));

#line 635
    }
    else
    {

)cy_msl",
    R"cy_msl(#line 635
        coverage_0 = 1.0;

#line 635
    }



    float3 foamRadiance_0 = float3(0.89999997615814209)  * (kernelContext_4->push_0->ambient_0.xyz + _S194 * float3(_S195) );

#line 656
    return float4(tonemap_0(mix(lit_1, mix(foamRadiance_0, mix(foamRadiance_0, float3(dot(foamRadiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S261 - _S260) / max(_S261, 0.00009999999747379))) ), float3(_S261) )), coverage_0);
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
    float _S262 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S262) / _S262, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_7, uint y_6, uint which_0)
{

    uint width_0 = uint(shape_1.x);


    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_6 * width_0 + x_7) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S263 = shape_2.x;
    float _S264 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S263 - 1.0, _S264 - 1.0));
    float _S265 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S265);
    float _S266 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S266);
    uint _S267 = min(x0_0 + 1U, uint(_S263) - 1U);
    uint _S268 = min(y0_0 + 1U, uint(_S264) - 1U);



    float3 _S269 = float3((_S265 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S267, y0_0, which_1), _S269), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S268, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S267, _S268, which_1), _S269), float3((_S266 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_1)
{
    thread CyAerialPerspective_0 result_3;
    float3 _S270 = float3(1.0) ;

#line 102
    (&result_3)->transmittance_1 = _S270;
    float3 _S271 = float3(0.0) ;

#line 103
    (&result_3)->inScattering_0 = _S271;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_0 = dot(offset_1, forward_0.xyz);

#line 110
    bool _S272;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S272 = true;

#line 111
    }
    else
    {

#line 111
        _S272 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S272)
    {
        return result_3;
    }



    float2 texel_1 = float2((dot(offset_1, right_0.xyz) / (depth_0 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_1, up_0.xyz) / (depth_0 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S273 = shape_3.z;

#line 122
    uint last_0 = uint(_S273) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S274 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

#line 127
    float fraction_0;

#line 127
    uint farSlice_0;

#line 127
    float3 nearT_0;

#line 127
    float3 nearS_0;
    if(depth_0 > first_0)
    {
        float _S275 = planes_1.x;


        uint _S276 = min(uint(max(pow(saturate((depth_0 - _S275) / max(planes_1.y - _S275, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S273 - 1.0, 0.0)), last_0);

#line 133
        float3 _S277 = cyAerialPlane_0(table_words_4, shape_3, _S276, texel_1, 0U);

#line 133
        float3 _S278 = cyAerialPlane_0(table_words_4, shape_3, _S276, texel_1, 1U);


        uint _S279 = _S276 + 1U;

#line 136
        uint _S280 = min(_S279, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S276));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S279));
        if(_S276 == last_0)
        {

#line 139
            fraction_0 = 1.0;

#line 139
        }
        else
        {

#line 139
            fraction_0 = saturate((depth_0 - nearEdge_0) / max(farEdge_0 - nearEdge_0, 9.99999997475242708e-07));

#line 139
        }

#line 139
        farSlice_0 = _S280;

#line 139
        nearT_0 = _S277;

#line 139
        nearS_0 = _S278;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S270;

#line 128
        fraction_0 = _S274;

#line 128
        nearS_0 = _S271;

#line 128
    }

#line 128
    float3 _S281 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S282 = float3(fraction_0) ;

#line 143
    (&result_3)->transmittance_1 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S282);
    (&result_3)->inScattering_0 = mix(nearS_0, _S281, _S282);
    return result_3;
}


#line 239 "water.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_0, KernelContext_0 thread* kernelContext_5)
{

#line 239
    CyAerialPerspective_0 _S283 = cyAerialPerspectiveAt_0(table_words_5, bed_0 - kernelContext_5->push_0->eye_0.xyz);


    return max(stored_0 - _S283.inScattering_0, float3(0.0) ) / max(_S283.transmittance_1, float3(0.00009999999747379) );
}



float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_4, float3 reflected_0, float fresnel_0, float3 glitter_0, float3 foamRadiance_1, float foam_1, KernelContext_0 thread* kernelContext_6)
{
    CyAerialPerspective_0 _S284 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_6->push_0->eye_0.xyz);

#line 249
    float3 _S285 = float3((1.0 - fresnel_0)) ;

#line 256
    return mix(float3(fresnel_0)  * reflected_0 + (_S285 * refracted_4 + glitter_0) * _S284.transmittance_1 + _S285 * _S284.inScattering_0, foamRadiance_1 * _S284.transmittance_1 + _S284.inScattering_0, float3(foam_1) );
}


#line 428
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_7)
{

#line 428
    WaterParams_0 device* _S286 = kernelContext_7->water_0->params_0;

#line 428
    WaterParams_0 device* _S287 = kernelContext_7->water_0->params_0+int(0);

#line 433
    float3 normal_5 = normalize(input_2->normal_0);

#line 433
    float3 _S288 = input_2->world_0;
    float3 _S289 = normalize(kernelContext_7->push_0->eye_0.xyz - input_2->world_0);

#line 434
    float3 normal_6;
    if((dot(normal_5, _S289)) < 0.0)
    {

#line 435
        normal_6 = - normal_5;

#line 435
    }
    else
    {

#line 435
        normal_6 = normal_5;

#line 435
    }

#line 443
    float3 _S290 = kernelContext_7->push_0->sun_0.xyz;

#line 443
    float _S291 = sunThroughClouds_0(_S288, kernelContext_7);

#line 443
    float3 _S292 = _S290 * float3(_S291) ;
    float _S293 = saturate(dot(normal_6, - kernelContext_7->push_0->light_0.xyz));


    float3 _S294 = kernelContext_7->push_0->ambient_0.xyz + _S292 * float3(saturate(- kernelContext_7->push_0->light_0.y)) ;

#line 447
    float4 _S295 = input_2->clip_0;

#line 453
    int2 _S296 = int2(input_2->clip_0.xy);
    int3 _S297 = int3(_S296, int(0));

#line 454
    float _S298 = ((kernelContext_7->water_0->refractionDepth_0).read(vec<uint,2>(((_S297)).xy), uint(((_S297)).z)).x);
    bool _S299 = _S298 > 0.0;

)cy_msl",
    R"cy_msl(#line 455
    float2 _S300 = float2(0.5) ;

#line 455
    float3 _S301 = worldAt_0(_S286, int(0), float2(_S296) + _S300, _S298);

#line 455
    float shore_2;

    if(_S299)
    {

#line 457
        shore_2 = max(_S288.y - _S301.y, 0.0);

#line 457
    }
    else
    {

#line 457
        shore_2 = 10000.0;

#line 457
    }

    float2 _S302 = _S301.xz;

#line 459
    float _S303 = max(length(dfdx(_S302)), length(dfdy(_S302)));

#line 464
    float2 _S304 = normal_6.xz;

#line 464
    float4 _S305 = _S287->viewport_0;

#line 464
    int2 _S306 = clampPixel_0(_S286, int(0), _S296 + int2(round(_S304 * float2(_S287->viewport_0.z)  * float2(saturate(shore_2 * 0.5)) )));



    int3 _S307 = int3(_S306, int(0));

#line 468
    float bentDepth_4 = ((kernelContext_7->water_0->refractionDepth_0).read(vec<uint,2>(((_S307)).xy), uint(((_S307)).z)).x);

#line 468
    bool _S308;
    if(bentDepth_4 > (_S295.z))
    {

#line 469
        _S308 = true;

#line 469
    }
    else
    {

#line 469
        if(_S299)
        {

#line 469
            _S308 = bentDepth_4 <= 0.0;

#line 469
        }
        else
        {

#line 469
            _S308 = false;

#line 469
        }

#line 469
    }

#line 469
    float bentDepth_5;

#line 469
    int2 bentPixel_2;

#line 469
    if(_S308)
    {

#line 469
        bentPixel_2 = _S296;

#line 469
        bentDepth_5 = _S298;

#line 469
    }
    else
    {

#line 469
        bentPixel_2 = _S306;

#line 469
        bentDepth_5 = bentDepth_4;

#line 469
    }

#line 469
    float3 _S309 = worldAt_0(_S286, int(0), float2(bentPixel_2) + _S300, bentDepth_5);

#line 475
    bool _S310 = bentDepth_5 > 0.0;

#line 475
    if(_S310)
    {

#line 475
        bentDepth_5 = length(_S309 - _S288);

#line 475
    }
    else
    {

#line 475
        bentDepth_5 = 10000.0;

#line 475
    }

#line 475
    float4 _S311 = _S287->extinction_0;



    float3 _S312 = exp(- _S287->extinction_0.xyz * float3(bentDepth_5) );

#line 489
    int3 _S313 = int3(bentPixel_2, int(0));

#line 489
    float3 bedRadiance_4 = untonemap_0(((kernelContext_7->water_0->refraction_0).read(vec<uint,2>(((_S313)).xy), uint(((_S313)).z))).xyz);

#line 489
    float3 bedRadiance_5;

#line 496
    if(_S310)
    {

#line 496
        float3 _S314 = bedBeforeAir_0(table_words_7, bedRadiance_4, _S309, kernelContext_7);

#line 496
        bedRadiance_5 = _S314;

#line 496
    }
    else
    {

#line 496
        bedRadiance_5 = bedRadiance_4;

#line 496
    }

#line 496
    float4 _S315 = _S287->surface_0;



    float _S316 = _S287->surface_0.z;

#line 500
    if(_S316 > 0.0)
    {

#line 500
        _S308 = _S310;

#line 500
    }
    else
    {

#line 500
        _S308 = false;

#line 500
    }

#line 500
    if(_S308)
    {


        float _S317 = max(_S315.x - _S309.y, 0.0);
        float3 _S318 = _S292 * float3(saturate(- kernelContext_7->push_0->light_0.y)) ;
        float3 _S319 = float3(1.0) ;

#line 506
        float _S320 = dot(_S318, _S319) / max(dot(_S318 + kernelContext_7->push_0->ambient_0.xyz, _S319), 9.99999997475242708e-07);
        float _S321 = exp(- _S311.y * _S317);

#line 507
        float _S322 = causticFocus_0(_S286, int(0), _S309.xz, _S317, _S303);

#line 507
        bedRadiance_5 = bedRadiance_5 * float3((1.0 + _S316 * _S320 * _S321 * (_S322 - 1.0))) ;

#line 500
    }

#line 500
    float4 _S323 = _S287->inScatter_0;

#line 523
    float3 refracted_5 = bedRadiance_5 * _S312 + (float3(1.0)  - _S312) * _S287->inScatter_0.xyz * _S294;

#line 523
    int2 _S324 = clampPixel_0(_S286, int(0), _S296 + int2(round(_S304 * float2(_S305.w) )));

#line 558
    int3 _S325 = int3(_S324, int(0));

#line 558
    float3 _S326 = untonemap_0(((kernelContext_7->water_0->reflection_0).read(vec<uint,2>(((_S325)).xy), uint(((_S325)).z))).xyz);

    float _S327 = _S323.w;

#line 569
    float _S328 = _S327 + (1.0 - _S327) * pow(1.0 - saturate(dot(normal_6, _S289)), 5.0);

#line 587
    float3 _S329 = _S292 * float3(pow(saturate(dot(normal_6, normalize(- kernelContext_7->push_0->light_0.xyz + _S289))), 120.0))  * float3(kernelContext_7->push_0->sun_0.w) ;

#line 593
    float _S330 = _S311.w;

#line 593
    if(_S330 > 0.0)
    {

#line 593
        _S308 = _S299;

#line 593
    }
    else
    {

#line 593
        _S308 = false;

#line 593
    }

#line 593
    if(_S308)
    {

#line 593
        shore_2 = saturate(1.0 - shore_2 / _S330) * foamBreakup_0(_S288.xz, _S315.y);

#line 593
    }
    else
    {

#line 593
        shore_2 = 0.0;

#line 593
    }

#line 598
    float open_2 = saturate((input_2->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 598
    float3 _S331 = seenThroughAir_0(table_words_7, _S288, refracted_5, _S326, _S328, _S329, float3(0.89999997615814209)  * (kernelContext_7->push_0->ambient_0.xyz + _S292 * float3(_S293) ), max(max(shore_2, open_2), 0.0), kernelContext_7);

#line 650
    return float4(tonemap_0(_S331), 1.0);
}


#line 428
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_8)
{

#line 428
    WaterParams_0 device* _S332 = kernelContext_8->water_0->params_0;

#line 428
    WaterParams_0 device* _S333 = kernelContext_8->water_0->params_0+int(0);

)cy_msl",
    R"cy_msl(#line 433
    float3 normal_7 = normalize(input_3->normal_0);

#line 433
    float3 _S334 = input_3->world_0;
    float3 _S335 = normalize(kernelContext_8->push_0->eye_0.xyz - input_3->world_0);

#line 434
    float3 normal_8;
    if((dot(normal_7, _S335)) < 0.0)
    {

#line 435
        normal_8 = - normal_7;

#line 435
    }
    else
    {

#line 435
        normal_8 = normal_7;

#line 435
    }

#line 442
    float2 _S336 = _S334.xz;

#line 442
    float3 _S337 = microWaterNormal_0(_S332, int(0), normal_8, _S336);
    float3 _S338 = kernelContext_8->push_0->sun_0.xyz;

#line 443
    float _S339 = sunThroughClouds_0(_S334, kernelContext_8);

#line 443
    float3 _S340 = _S338 * float3(_S339) ;
    float _S341 = saturate(dot(normal_8, - kernelContext_8->push_0->light_0.xyz));


    float3 _S342 = kernelContext_8->push_0->ambient_0.xyz + _S340 * float3(saturate(- kernelContext_8->push_0->light_0.y)) ;

#line 447
    float4 _S343 = input_3->clip_0;

#line 453
    int2 _S344 = int2(input_3->clip_0.xy);
    int3 _S345 = int3(_S344, int(0));

#line 454
    float _S346 = ((kernelContext_8->water_0->refractionDepth_0).read(vec<uint,2>(((_S345)).xy), uint(((_S345)).z)).x);
    bool _S347 = _S346 > 0.0;
    float2 _S348 = float2(_S344);

#line 456
    float2 _S349 = float2(0.5) ;

#line 456
    float3 _S350 = worldAt_0(_S332, int(0), _S348 + _S349, _S346);

#line 456
    float coverage_1;
    if(_S347)
    {

#line 457
        coverage_1 = max(_S334.y - _S350.y, 0.0);

#line 457
    }
    else
    {

#line 457
        coverage_1 = 10000.0;

#line 457
    }

    float2 _S351 = _S350.xz;

#line 459
    float _S352 = max(length(dfdx(_S351)), length(dfdy(_S351)));

#line 459
    float shore_3;


    if(_S347)
    {

#line 462
        shore_3 = _S333->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, coverage_1));

#line 462
    }
    else
    {

#line 462
        shore_3 = 0.0;

#line 462
    }

    float2 _S353 = normal_8.xz;

#line 464
    float4 _S354 = _S333->viewport_0;

#line 464
    float _S355 = _S333->viewport_0.z;

#line 464
    float2 _S356 = _S353 * float2(_S355)  * float2(saturate(coverage_1 * 0.5)) ;
    float2 _S357 = _S337.xz - _S353;

#line 465
    float2 _S358 = _S357 * float2((shore_3 * 0.25999999046325684 * _S355)) ;
    float2 _S359 = _S356 + _S358;

#line 466
    int2 _S360 = clampPixel_0(_S332, int(0), _S344 + int2(round(_S359)));

    int3 _S361 = int3(_S360, int(0));

#line 468
    float bentDepth_6 = ((kernelContext_8->water_0->refractionDepth_0).read(vec<uint,2>(((_S361)).xy), uint(((_S361)).z)).x);
    float _S362 = _S343.z;

#line 469
    bool _S363;

#line 469
    if(bentDepth_6 > _S362)
    {

#line 469
        _S363 = true;

#line 469
    }
    else
    {

#line 469
        if(_S347)
        {

#line 469
            _S363 = bentDepth_6 <= 0.0;

#line 469
        }
        else
        {

#line 469
            _S363 = false;

#line 469
        }

#line 469
    }

#line 469
    float bentDepth_7;

#line 469
    int2 bentPixel_3;

#line 469
    if(_S363)
    {

#line 469
        bentPixel_3 = _S344;

#line 469
        bentDepth_7 = _S346;

#line 469
    }
    else
    {

#line 469
        bentPixel_3 = _S360;

#line 469
        bentDepth_7 = bentDepth_6;

#line 469
    }

#line 469
    float3 _S364 = worldAt_0(_S332, int(0), float2(bentPixel_3) + _S349, bentDepth_7);

#line 475
    bool _S365 = bentDepth_7 > 0.0;

#line 475
    if(_S365)
    {

#line 475
        bentDepth_7 = length(_S364 - _S334);

#line 475
    }
    else
    {

#line 475
        bentDepth_7 = 10000.0;

#line 475
    }

#line 475
    float4 _S366 = _S333->extinction_0;



    float3 _S367 = _S333->extinction_0.xyz;

#line 479
    float3 _S368 = exp(- _S367 * float3(bentDepth_7) );
    bool _S369 = shore_3 > 0.0;

#line 480
    float3 transmittance_2;

#line 480
    if(_S369)
    {

#line 480
        transmittance_2 = exp(- (_S367 * (float3(1.0)  - float3(shore_3)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_7) );

#line 480
    }
    else
    {

#line 480
        transmittance_2 = _S368;

#line 480
    }

#line 489
    int3 _S370 = int3(bentPixel_3, int(0));

#line 489
    float3 bedRadiance_6 = untonemap_0(((kernelContext_8->water_0->refraction_0).read(vec<uint,2>(((_S370)).xy), uint(((_S370)).z))).xyz);
    if(_S369)
    {

#line 490
        _S363 = _S365;

#line 490
    }
    else
    {

#line 490
        _S363 = false;

#line 490
    }

#line 490
    float3 bedRadiance_7;

#line 490
    if(_S363)
    {

#line 490
        float3 _S371 = shallowBedFilter_0(_S332, int(0), _S348 + _S359, _S362, _S364.y, _S352, bedRadiance_6, kernelContext_8);

#line 490
        bedRadiance_7 = mix(bedRadiance_6, _S371, float3(shore_3) );

#line 490
    }
    else
    {

#line 490
        bedRadiance_7 = bedRadiance_6;

#line 490
    }

#line 496
    if(_S365)
    {

)cy_msl",
    R"cy_msl(#line 496
        float3 _S372 = bedBeforeAir_0(table_words_8, bedRadiance_7, _S364, kernelContext_8);

#line 496
        bedRadiance_7 = _S372;

#line 496
    }

#line 496
    float4 _S373 = _S333->surface_0;



    float _S374 = _S333->surface_0.z;

#line 500
    if(_S374 > 0.0)
    {

#line 500
        _S363 = _S365;

#line 500
    }
    else
    {

#line 500
        _S363 = false;

#line 500
    }

#line 500
    float trailCoverage_1;

#line 500
    if(_S363)
    {


        float _S375 = max(_S373.x - _S364.y, 0.0);
        float3 _S376 = _S340 * float3(saturate(- kernelContext_8->push_0->light_0.y)) ;
        float3 _S377 = float3(1.0) ;

#line 506
        float _S378 = dot(_S376, _S377) / max(dot(_S376 + kernelContext_8->push_0->ambient_0.xyz, _S377), 9.99999997475242708e-07);
        float _S379 = exp(- _S366.y * _S375);



        if(_S369)
        {

#line 511
            trailCoverage_1 = mix(_S352, max(_S352, 0.34999999403953552 + 0.15999999642372131 * _S375), shore_3);

#line 511
        }
        else
        {

#line 511
            trailCoverage_1 = _S352;

#line 511
        }

#line 511
        float _S380 = causticFocus_0(_S332, int(0), _S364.xz, _S375, trailCoverage_1);

#line 516
        if(_S369)
        {

#line 516
            shore_3 = 1.0 + (_S380 - 1.0) * (1.0 - 0.46000000834465027 * shore_3);

#line 516
        }
        else
        {

#line 516
            shore_3 = _S380;

#line 516
        }

#line 516
        bedRadiance_7 = bedRadiance_7 * float3((1.0 + _S374 * _S378 * _S379 * (shore_3 - 1.0))) ;

#line 500
    }

#line 500
    float4 _S381 = _S333->inScatter_0;

#line 523
    float3 refracted_6 = bedRadiance_7 * transmittance_2 + (float3(1.0)  - transmittance_2) * _S333->inScatter_0.xyz * _S342;

#line 528
    float _S382 = _S334.y - _S373.x;
    float _S383 = length(_S353);

#line 529
    float4 _S384 = _S333->caustic_0;

    float _S385 = _S333->caustic_0.z;
    float3 refracted_7 = refracted_6 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S340 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S382) * smoothstep(0.02500000037252903, 0.31999999284744263, _S383) * pow(saturate(dot(_S335, kernelContext_8->push_0->light_0.xyz)), 3.0) * _S385)) ;
    float _S386 = _S333->opticalDetail_0.x;

#line 533
    float3 refracted_8;

#line 533
    if(_S386 > 0.0)
    {

#line 533
        refracted_8 = refracted_7 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S340 * float3((0.31000000238418579 * _S386 * smoothstep(0.07999999821186066, 0.72000002861022949, _S382) * smoothstep(0.01499999966472387, 0.23999999463558197, _S383) * pow(saturate(dot(_S335, kernelContext_8->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_8->push_0->light_0.y))) ;

#line 533
    }
    else
    {

#line 533
        refracted_8 = refracted_7;

#line 533
    }

#line 553
    float _S387 = _S384.w;

#line 553
    float3 _S388 = filteredWaterReflection_0(_S332, int(0), _S348 + (_S353 + _S357 * float2(0.46000000834465027) ) * float2(_S354.w) , 1.0 - saturate(dot(normal_8, _S335)), _S387, kernelContext_8);

#line 560
    float _S389 = _S381.w;
    float _S390 = 1.0 - saturate(dot(_S337, _S335));

#line 569
    float _S391 = _S389 + (1.0 - _S389) * (pow(_S390, 5.0) / (1.0 + 2.59999990463256836 * _S385 * _S387 * _S390 * _S390));



    float3 _S392 = normalize(- kernelContext_8->push_0->light_0.xyz + _S335);

#line 578
    float _S393 = saturate(dot(_S337, _S392));

#line 587
    float3 _S394 = _S340 * float3(mix(pow(saturate(dot(normal_8, _S392)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S393, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S393, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_8->push_0->light_0.y), _S385))  * float3(kernelContext_8->push_0->sun_0.w) ;

#line 593
    float _S395 = _S366.w;

#line 593
    bool _S396 = _S395 > 0.0;

#line 593
    if(_S396)
    {

#line 593
        _S363 = _S347;

#line 593
    }
    else
    {

#line 593
        _S363 = false;

#line 593
    }

#line 593
    if(_S363)
    {

#line 593
        shore_3 = saturate(1.0 - coverage_1 / _S395) * foamBreakup_0(_S336, _S373.y);

#line 593
    }
    else
    {

#line 593
        shore_3 = 0.0;

#line 593
    }

#line 593
    float3 _S397 = input_3->color_0;

#line 598
    float open_3 = saturate((input_3->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 604
    float _S398 = _S373.y;

#line 604
    float _S399 = foamBreakup_0(_S336 * float2(1.70000004768371582)  + float2(2.0) , _S398);
    float _S400 = smoothstep(0.05999999865889549, 0.43999999761581421, open_3) * (0.55000001192092896 + 0.44999998807907104 * _S399);


    float _S401 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S397.y));
    float _S402 = max(length(dfdx(_S336)), length(dfdy(_S336)));
    if(_S401 > 0.0)
    {



        float _S403 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S336 * float2(1.89999997615814209) , _S398 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S402));
        float _S404 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S399 - 0.5) * 2.0);
        if(_S347)
        {

#line 617
            bentDepth_7 = smoothstep(0.34999999403953552, 2.29999995231628418, coverage_1);

#line 617
        }
        else
        {

#line 617
            bentDepth_7 = 1.0;

#line 617
        }

#line 617
        trailCoverage_1 = _S385 * _S401 * (0.07000000029802322 + 0.87999999523162842 * _S403 * _S404) * bentDepth_7;

#line 610
    }
    else
    {

#line 610
        trailCoverage_1 = 0.0;

#line 610
    }

#line 620
    float _S405 = mix(open_3, _S400, _S385);
    if(_S347)
    {

#line 621
        _S363 = _S396;

#line 621
    }
    else
    {

#line 621
        _S363 = false;

#line 621
    }

#line 621
    if(_S363)
    {

        float _S406 = 1.0 - smoothstep(0.11999999731779099, 1.12000000476837158, coverage_1 / _S395);
        float _S407 = smoothstep(0.15000000596046448, 0.85000002384185791, (_S399 - 0.5) * 2.0 + _S406 * 0.43000000715255737);
        float _S408 = _S397.z;
        if(_S408 >= 0.99989998340606689)
        {

#line 627
            bentDepth_7 = saturate(_S408 - 1.0) * (0.36000001430511475 + 0.63999998569488525 * _S407);

#line 627
        }
        else
        {

#line 627
            bentDepth_7 = _S406 * _S407;

#line 627
        }

#line 627
        shore_3 = mix(shore_3, bentDepth_7, _S385);

#line 621
    }

)cy_msl",
    R"cy_msl(#line 632
    float _S409 = max(shore_3, _S405);
    float _S410 = max(_S409, trailCoverage_1);

    if((kernelContext_8->push_0->light_0.w) > 0.5)
    {

#line 635
        _S363 = _S347;

#line 635
    }
    else
    {

#line 635
        _S363 = false;

#line 635
    }

#line 635
    if(_S363)
    {

#line 635
        _S363 = (_S335.y) > 0.0;

#line 635
    }
    else
    {

#line 635
        _S363 = false;

#line 635
    }

#line 635
    if(_S363)
    {

#line 635
        coverage_1 = swashCoverage_0(coverage_1, saturate(_S410));

#line 635
    }
    else
    {

#line 635
        coverage_1 = 1.0;

#line 635
    }



    float3 foamRadiance_2 = float3(0.89999997615814209)  * (kernelContext_8->push_0->ambient_0.xyz + _S340 * float3(_S341) );

#line 639
    float3 _S411 = seenThroughAir_0(table_words_8, _S334, refracted_8, _S388, _S391, _S394, mix(foamRadiance_2, mix(foamRadiance_2, float3(dot(foamRadiance_2, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S410 - _S409) / max(_S410, 0.00009999999747379))) ), _S410, kernelContext_8);

#line 650
    return float4(tonemap_0(_S411), coverage_1);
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


#line 660 "water.slang"
[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S412 [[stage_in]], float4 clip_1 [[position]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]])
{

#line 660
    thread KernelContext_0 kernelContext_9;

#line 660
    (&kernelContext_9)->cloudShadow_0 = cloudShadow_1;

#line 660
    (&kernelContext_9)->water_0 = water_1;

#line 660
    (&kernelContext_9)->push_0 = push_1;

#line 660
    float4 device* table_words_10 = cloudShadow_1->aerial_0;

#line 665
    bool _S413 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 665
    float4 _S414;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S413)
        {

#line 668
            thread VertexOutput_0 _S415;

#line 668
            (&_S415)->clip_0 = clip_1;

#line 668
            (&_S415)->world_0 = _S412.world_3;

#line 668
            (&_S415)->normal_0 = _S412.normal_9;

#line 668
            (&_S415)->color_0 = _S412.color_1;

#line 668
            float4 _S416 = shadeWater_3(&_S415, table_words_10, &kernelContext_9);

#line 668
            _S414 = _S416;

#line 668
        }
        else
        {

#line 668
            thread VertexOutput_0 _S417;

#line 668
            (&_S417)->clip_0 = clip_1;

#line 668
            (&_S417)->world_0 = _S412.world_3;

#line 668
            (&_S417)->normal_0 = _S412.normal_9;

#line 668
            (&_S417)->color_0 = _S412.color_1;

#line 668
            float4 _S418 = shadeWater_2(&_S417, table_words_10, &kernelContext_9);

#line 668
            _S414 = _S418;

#line 668
        }

#line 668
        pixelOutput_0 _S419 = { _S414 };

#line 668
        return _S419;
    }
    if(_S413)
    {

#line 670
        thread VertexOutput_0 _S420;

#line 670
        (&_S420)->clip_0 = clip_1;

#line 670
        (&_S420)->world_0 = _S412.world_3;

#line 670
        (&_S420)->normal_0 = _S412.normal_9;

#line 670
        (&_S420)->color_0 = _S412.color_1;

#line 670
        float4 _S421 = shadeWater_1(&_S420, table_words_10, &kernelContext_9);

#line 670
        _S414 = _S421;

#line 670
    }
    else
    {

#line 670
        thread VertexOutput_0 _S422;

#line 670
        (&_S422)->clip_0 = clip_1;

#line 670
        (&_S422)->world_0 = _S412.world_3;

#line 670
        (&_S422)->normal_0 = _S412.normal_9;

#line 670
        (&_S422)->color_0 = _S412.color_1;

#line 670
        float4 _S423 = shadeWater_0(&_S422, table_words_10, &kernelContext_9);

#line 670
        _S414 = _S423;

#line 670
    }

#line 670
    pixelOutput_0 _S424 = { _S414 };

#line 670
    return _S424;
}

)cy_msl");

}  // namespace cy::sample::world
