#pragma once
// SPDX-License-Identifier: MIT
// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.

#include <cy/core/base/types.h>

#include <array>

namespace cy::sample::world {

#ifndef CY_SAMPLE_WORLD_JOIN_MSL
#define CY_SAMPLE_WORLD_JOIN_MSL
template <usize... Sizes>
constexpr auto join_msl(const char (&...parts)[Sizes]) {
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

/// vertex.metal, 1561 bytes.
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


#line 193
struct VertexOutput_0
{
    float4 clip_1;
    float3 world_1;
    float3 normal_2;
    float3 color_2;
};


#line 193
[[vertex]] waterVertex_Result_0 waterVertex(vertexInput_0 _S1 [[stage_in]], WorldPush_0 constant* push_0 [[buffer(2)]])
{

#line 204
    float4 _S2 = float4(_S1.position_0, 1.0);
    thread VertexOutput_0 output_0;
    (&output_0)->clip_1 = float4(dot(push_0->row0_0, _S2), dot(push_0->row1_0, _S2), dot(push_0->row2_0, _S2), dot(push_0->row3_0, _S2));

    (&output_0)->world_1 = _S1.position_0;
    (&output_0)->normal_2 = _S1.normal_1;
    (&output_0)->color_2 = _S1.color_1;

#line 210
    thread waterVertex_Result_0 _S3;

#line 210
    (&_S3)->clip_0 = output_0.clip_1;

#line 210
    (&_S3)->world_0 = output_0.world_1;

#line 210
    (&_S3)->normal_0 = output_0.normal_2;

#line 210
    (&_S3)->color_0 = output_0.color_2;

#line 210
    return _S3;
}

)cy_msl";

/// fragment.metal, 83678 bytes.
inline const auto kWaterFragmentMsl = join_msl(
    R"cy_msl(#include <metal_stdlib>
#include <metal_math>
#include <metal_texture>
using namespace metal;

#line 193 "water.slang"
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
    float4 probeHorizon_0;
    float4 probeZenith_0;
    float4 probeGround_0;
    array<float4, int(16)> trains_0;
    array<float4, int(4)> phases_0;
    array<float4, int(7)> ripples_0;
};


#line 707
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


#line 229 "water.slang"
float sunThroughClouds_0(float3 world_1, KernelContext_0 thread* kernelContext_0)
{
    float4 placement_1 = kernelContext_0->cloudShadow_0->placement_0[int(0)];
    if((placement_1.z) < 0.5)
    {
        return 1.0;
    }

#line 234
    float _S53 = cyCloudShadowAtImage_0(kernelContext_0->cloudShadow_0->field_0, world_1.x + placement_1.x, world_1.y, world_1.z + placement_1.y);



    return _S53;
}


#line 10027 "hlsl.meta.slang"
float3 worldAt_0(WaterParams_0 device* _S54, int _S55, float2 _S56, float _S57)
{

#line 10027
    WaterParams_0 device* _S58 = _S54+_S55;

#line 266 "water.slang"
    float4 _S59 = float4(_S56.x * 2.0 / _S58->viewport_0.x - 1.0, 1.0 - _S56.y * 2.0 / _S58->viewport_0.y, _S57, 1.0);



    return float3(dot(_S58->inverse0_0, _S59), dot(_S58->inverse1_0, _S59), dot(_S58->inverse2_0, _S59)) / float3(dot(_S58->inverse3_0, _S59)) ;
}


#line 9043 "hlsl.meta.slang"
int2 clampPixel_0(WaterParams_0 device* _S60, int _S61, int2 _S62)
{

#line 275 "water.slang"
    return clamp(_S62, int2(int(0), int(0)), int2((_S60+_S61)->viewport_0.xy) - int2(int(1), int(1)));
}


#line 223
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

#line 325 "water.slang"
    uint _S71 = min(uint(_S69->caustic_0.x), 16U);

#line 325
    uint index_5 = 0U;

#line 325
    float laplacian_0 = 0.0;
    for(;;)
    {

#line 326
        if(index_5 < _S71)
        {
        }
        else
        {

#line 326
            break;
        }


        float _S72 = _S69->trains_0[index_5].z;

        float laplacian_1 = laplacian_0 - saturate(2.0 - _S72 * _S68 * 0.63661974668502808) * _S69->trains_0[index_5].w * _S72 * _S72 * cos(dot(_S69->trains_0[index_5].xy, _S66) * _S72 + _S69->phases_0[index_5 / 4U][index_5 % 4U]);

#line 326
        index_5 = index_5 + 1U;

#line 326
        laplacian_0 = laplacian_1;

#line 326
    }

#line 335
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


#line 340 "water.slang"
float foamBreakup_0(float2 xz_0, float seconds_0)
{


    return 0.5 + 0.5 * saturate(valueNoise_0(float3(xz_0 * float2(0.34999999403953552) , seconds_0 * 0.15000000596046448)) * 0.64999997615814209 + valueNoise_0(float3(xz_0 * float2(1.29999995231628418)  + float2(17.0) , seconds_0 * 0.40000000596046448)) * 0.34999999403953552);
}


#line 215
float3 tonemap_0(float3 radiance_0)
{

    return pow(saturate(radiance_0 / (float3(1.0)  + radiance_0)), float3(0.45454543828964233) );
}


#line 450
float4 shadeWater_0(const VertexOutput_0 thread* input_0, float4 device* table_words_0, KernelContext_0 thread* kernelContext_1)
{

#line 450
    WaterParams_0 device* _S81 = kernelContext_1->water_0->params_0;

#line 450
    WaterParams_0 device* _S82 = kernelContext_1->water_0->params_0+int(0);

#line 455
    float3 normal_1 = normalize(input_0->normal_0);

#line 455
    float3 _S83 = input_0->world_0;
    float3 _S84 = normalize(kernelContext_1->push_0->eye_0.xyz - input_0->world_0);

#line 456
    float3 normal_2;
    if((dot(normal_1, _S84)) < 0.0)
    {

#line 457
        normal_2 = - normal_1;

#line 457
    }
    else
    {

#line 457
        normal_2 = normal_1;

#line 457
    }

#line 465
    float3 _S85 = kernelContext_1->push_0->sun_0.xyz;

#line 465
    float _S86 = sunThroughClouds_0(_S83, kernelContext_1);

#line 465
    float3 _S87 = _S85 * float3(_S86) ;
    float _S88 = saturate(dot(normal_2, - kernelContext_1->push_0->light_0.xyz));


    float3 _S89 = kernelContext_1->push_0->ambient_0.xyz + _S87 * float3(saturate(- kernelContext_1->push_0->light_0.y)) ;

#line 469
    float4 _S90 = input_0->clip_0;

#line 475
    int2 _S91 = int2(input_0->clip_0.xy);
    int3 _S92 = int3(_S91, int(0));

#line 476
    float _S93 = ((kernelContext_1->water_0->refractionDepth_0).read(vec<uint,2>(((_S92)).xy), uint(((_S92)).z)).x);
    bool _S94 = _S93 > 0.0;

#line 477
    float2 _S95 = float2(0.5) ;

#line 477
    float3 _S96 = worldAt_0(_S81, int(0), float2(_S91) + _S95, _S93);

#line 477
    float shore_0;

    if(_S94)
    {

#line 479
        shore_0 = max(_S83.y - _S96.y, 0.0);

#line 479
    }
    else
    {

#line 479
        shore_0 = 10000.0;

#line 479
    }

    float2 _S97 = _S96.xz;

#line 481
    float _S98 = max(length(dfdx(_S97)), length(dfdy(_S97)));

#line 486
    float2 _S99 = normal_2.xz;

#line 486
    float4 _S100 = _S82->viewport_0;

#line 486
    int2 _S101 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S82->viewport_0.z)  * float2(saturate(shore_0 * 0.5)) )));



    int3 _S102 = int3(_S101, int(0));

#line 490
    float bentDepth_0 = ((kernelContext_1->water_0->refractionDepth_0).read(vec<uint,2>(((_S102)).xy), uint(((_S102)).z)).x);

#line 490
    bool _S103;
    if(bentDepth_0 > (_S90.z))
    {

#line 491
        _S103 = true;

#line 491
    }
    else
    {

#line 491
        if(_S94)
        {

#line 491
            _S103 = bentDepth_0 <= 0.0;

#line 491
        }
        else
        {

#line 491
            _S103 = false;

#line 491
        }

#line 491
    }

#line 491
    float bentDepth_1;

#line 491
    int2 bentPixel_0;

#line 491
    if(_S103)
    {

#line 491
        bentPixel_0 = _S91;

#line 491
        bentDepth_1 = _S93;

#line 491
    }
    else
    {

#line 491
        bentPixel_0 = _S101;

#line 491
        bentDepth_1 = bentDepth_0;

#line 491
    }

#line 491
    float3 _S104 = worldAt_0(_S81, int(0), float2(bentPixel_0) + _S95, bentDepth_1);

#line 497
    bool _S105 = bentDepth_1 > 0.0;

#line 497
    if(_S105)
    {

#line 497
        bentDepth_1 = length(_S104 - _S83);

#line 497
    }
    else
    {

#line 497
        bentDepth_1 = 10000.0;

#line 497
    }

#line 497
    float4 _S106 = _S82->extinction_0;



    float3 _S107 = exp(- _S82->extinction_0.xyz * float3(bentDepth_1) );

#line 511
    int3 _S108 = int3(bentPixel_0, int(0));

#line 511
    float3 bedRadiance_0 = untonemap_0(((kernelContext_1->water_0->refraction_0).read(vec<uint,2>(((_S108)).xy), uint(((_S108)).z))).xyz);

#line 511
    float4 _S109 = _S82->surface_0;

#line 522
    float _S110 = _S82->surface_0.z;

#line 522
    if(_S110 > 0.0)
    {

#line 522
        _S103 = _S105;

#line 522
    }
    else
    {

#line 522
        _S103 = false;

#line 522
    }

#line 522
    float3 bedRadiance_1;

#line 522
    if(_S103)
    {

)cy_msl",
    R"cy_msl(
        float _S111 = max(_S109.x - _S104.y, 0.0);
        float3 _S112 = _S87 * float3(saturate(- kernelContext_1->push_0->light_0.y)) ;
        float3 _S113 = float3(1.0) ;

#line 528
        float _S114 = dot(_S112, _S113) / max(dot(_S112 + kernelContext_1->push_0->ambient_0.xyz, _S113), 9.99999997475242708e-07);
        float _S115 = exp(- _S106.y * _S111);

#line 529
        float _S116 = causticFocus_0(_S81, int(0), _S104.xz, _S111, _S98);

#line 529
        bedRadiance_1 = bedRadiance_0 * float3((1.0 + _S110 * _S114 * _S115 * (_S116 - 1.0))) ;

#line 522
    }
    else
    {

#line 522
        bedRadiance_1 = bedRadiance_0;

#line 522
    }

#line 522
    float4 _S117 = _S82->inScatter_0;

#line 545
    float3 refracted_0 = bedRadiance_1 * _S107 + (float3(1.0)  - _S107) * _S82->inScatter_0.xyz * _S89;

#line 545
    int2 _S118 = clampPixel_0(_S81, int(0), _S91 + int2(round(_S99 * float2(_S100.w) )));

#line 608
    int3 _S119 = int3(_S118, int(0));

    float _S120 = _S117.w;

#line 638
    float3 lit_0 = mix(refracted_0, untonemap_0(((kernelContext_1->water_0->reflection_0).read(vec<uint,2>(((_S119)).xy), uint(((_S119)).z))).xyz), float3((_S120 + (1.0 - _S120) * pow(1.0 - saturate(dot(normal_2, _S84)), 5.0))) ) + _S87 * float3(pow(saturate(dot(normal_2, normalize(- kernelContext_1->push_0->light_0.xyz + _S84))), 120.0))  * float3(kernelContext_1->push_0->sun_0.w) ;

#line 643
    float _S121 = _S106.w;

#line 643
    if(_S121 > 0.0)
    {

#line 643
        _S103 = _S94;

#line 643
    }
    else
    {

#line 643
        _S103 = false;

#line 643
    }

#line 643
    if(_S103)
    {

#line 643
        shore_0 = saturate(1.0 - shore_0 / _S121) * foamBreakup_0(_S83.xz, _S109.y);

#line 643
    }
    else
    {

#line 643
        shore_0 = 0.0;

#line 643
    }

#line 648
    float open_0 = saturate((input_0->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 698
    return float4(tonemap_0(mix(lit_0, float3(0.89999997615814209)  * (kernelContext_1->push_0->ambient_0.xyz + _S87 * float3(_S88) ), float3(max(max(shore_0, open_0), 0.0)) )), 1.0);
}


#line 13885 "hlsl.meta.slang"
float3 microWaterNormal_0(WaterParams_0 device* _S122, int _S123, float3 _S124, float2 _S125)
{

#line 13885
    WaterParams_0 device* _S126 = _S122+_S123;

#line 351 "water.slang"
    float2 _S127 = dfdx(_S125);
    float2 _S128 = dfdy(_S125);
    float2 _S129 = float2(0.0) ;

#line 353
    uint i_0 = 0U;

#line 353
    float2 slope_0 = _S129;
    for(;;)
    {

#line 354
        if(i_0 < 7U)
        {
        }
        else
        {

#line 354
            break;
        }

        float2 _S130 = _S126->ripples_0[i_0].xy;


        float2 slope_1 = slope_0 + normalize(_S130) * float2((cos(dot(_S130, _S125) + _S126->ripples_0[i_0].z) * _S126->ripples_0[i_0].w * (1.0 - smoothstep(0.85000002384185791, 2.79999995231628418, max(abs(dot(_S130, _S127)), abs(dot(_S130, _S128))))))) ;

#line 354
        i_0 = i_0 + 1U;

#line 354
        slope_0 = slope_1;

#line 354
    }

#line 354
    float _S131;

#line 363
    if((_S124.y) < 0.0)
    {

#line 363
        _S131 = -1.0;

#line 363
    }
    else
    {

#line 363
        _S131 = 1.0;

#line 363
    }
    return normalize(_S124 - float3(slope_0.x, 0.0, slope_0.y) * float3((_S131 * _S126->caustic_0.z)) );
}


#line 9081 "hlsl.meta.slang"
float3 shallowBedFilter_0(WaterParams_0 device* _S132, int _S133, float2 _S134, float _S135, float _S136, float _S137, float3 _S138, KernelContext_0 thread* kernelContext_2)
{

#line 9081
    WaterParams_0 device* _S139 = _S132+_S133;

#line 284 "water.slang"
    float2 _S140 = clamp(_S134, float2(0.0) , _S139->viewport_0.xy - float2(1.0) );
    int2 _S141 = int2(floor(_S140));
    float2 _S142 = fract(_S140);
    float _S143 = clamp(0.34999999403953552 + _S137, 0.34999999403953552, 1.29999995231628418);
    float3 _S144 = float3(0.0) ;

#line 288
    int y_4 = int(0);

#line 288
    float3 sum_0 = _S144;

#line 288
    float total_0 = 0.0;

    for(;;)
    {

#line 290
        if(y_4 < int(2))
        {
        }
        else
        {

#line 290
            break;
        }

#line 290
        int x_5 = int(0);

#line 290
        float3 sum_1 = sum_0;

#line 290
        float total_1 = total_0;

        for(;;)
        {

#line 292
            if(x_5 < int(2))
            {
            }
            else
            {

#line 292
                break;
            }

#line 292
            int2 _S145 = clampPixel_0(_S132, _S133, _S141 + int2(x_5, y_4));


            int3 _S146 = int3(_S145, int(0));

#line 295
            float _S147 = ((kernelContext_2->water_0->refractionDepth_0).read(vec<uint,2>(((_S146)).xy), uint(((_S146)).z)).x);

#line 295
            bool _S148;
            if(_S147 <= 0.0)
            {

#line 296
                _S148 = true;

#line 296
            }
            else
            {

#line 296
                _S148 = _S147 > _S135;

#line 296
            }

#line 296
            if(_S148)
            {

#line 297
                x_5 = x_5 + int(1);

#line 292
                continue;
            }

#line 292
            float3 _S149 = worldAt_0(_S132, _S133, float2(_S145) + float2(0.5) , _S147);

#line 298
            float _S150 = _S149.y;
            if(_S150 > (_S139->surface_0.x + 0.05999999865889549))
            {

#line 300
                x_5 = x_5 + int(1);

#line 292
                continue;
            }

#line 301
            float _S151 = 1.0 - smoothstep(0.10000000149011612, _S143, abs(_S150 - _S136));

#line 301
            float _S152;
            if(x_5 == int(0))
            {

#line 302
                _S152 = 1.0 - _S142.x;

#line 302
            }
            else
            {

#line 302
                _S152 = _S142.x;

#line 302
            }

#line 302
            float _S153;

#line 302
            if(y_4 == int(0))
            {

)cy_msl",
    R"cy_msl(#line 302
                _S153 = 1.0 - _S142.y;

#line 302
            }
            else
            {

#line 302
                _S153 = _S142.y;

#line 302
            }

#line 302
            float _S154 = _S152 * _S153 * _S151;

            float total_2 = total_1 + _S154;

#line 304
            sum_1 = sum_1 + float3(_S154)  * untonemap_0(((kernelContext_2->water_0->refraction_0).read(vec<uint,2>(((_S146)).xy), uint(((_S146)).z))).xyz);

#line 304
            total_1 = total_2;

#line 292
            x_5 = x_5 + int(1);

#line 292
        }

#line 290
        y_4 = y_4 + int(1);

#line 290
        sum_0 = sum_1;

#line 290
        total_0 = total_1;

#line 290
    }

#line 307
    if(total_0 > 0.00999999977648258)
    {

#line 307
        sum_0 = sum_0 / float3(total_0) ;

#line 307
    }
    else
    {

#line 307
        sum_0 = _S138;

#line 307
    }

#line 307
    return sum_0;
}


#line 370
float2 boundedReflectionOffset_0(float2 pixel_0, float2 extent_0, float2 offset_1)
{

    float2 _S155 = min(float2(1.0) , float2(0.5)  * select(extent_0 - float2(1.0)  - pixel_0, pixel_0, offset_1 < (float2(0.0) )) / max(abs(offset_1), float2(0.00000999999974738) ));
    return offset_1 * (_S155 * (float2(2.0)  - _S155));
}


#line 409
float3 filteredWaterReflection_0(WaterParams_0 device* _S156, int _S157, float2 _S158, float _S159, float _S160, KernelContext_0 thread* kernelContext_3)
{

#line 409
    WaterParams_0 device* _S161 = _S156+_S157;

#line 409
    float4 _S162 = _S161->viewport_0;

#line 409
    float2 _S163 = float2(1.0) ;

#line 385
    float2 _S164 = clamp(_S158, float2(0.0) , _S161->viewport_0.xy - _S163);
    int2 _S165 = int2(floor(_S164 + float2(0.5) ));
    float _S166 = _S161->caustic_0.z;

#line 387
    float2 _S167 = _S163 / (_S163 + float2((_S166 * _S159))  * float2(0.5, 0.41999998688697815));
    float2 _S168 = _S164 - float2(_S165);
    float3 _S169 = float3(0.0) ;

#line 389
    int y_5 = int(-1);

#line 389
    float3 radiance_1 = _S169;

#line 389
    float total_3 = 0.0;

    for(;;)
    {

#line 391
        if(y_5 <= int(1))
        {
        }
        else
        {

#line 391
            break;
        }

#line 391
        int x_6 = int(-1);

        for(;;)
        {

#line 393
            if(x_6 <= int(1))
            {
            }
            else
            {

#line 393
                break;
            }
            int2 _S170 = int2(x_6, y_5);
            float2 _S171 = saturate(_S163 - abs(float2(_S170) - _S168) * _S167);
            float _S172 = _S171.x * _S171.y;

#line 397
            int2 _S173 = clampPixel_0(_S156, _S157, _S165 + _S170);

            int3 _S174 = int3(_S173, int(0));

#line 399
            float3 radiance_2 = radiance_1 + float3(_S172)  * untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S174)).xy), uint(((_S174)).z))).xyz);
            float total_4 = total_3 + _S172;

#line 393
            x_6 = x_6 + int(1);

#line 393
            radiance_1 = radiance_2;

#line 393
            total_3 = total_4;

#line 393
        }

#line 391
        y_5 = y_5 + int(1);

#line 391
    }

#line 403
    float3 _S175 = radiance_1 / float3(max(total_3, 0.00009999999747379)) ;

#line 408
    float2 _S176 = float2(((3.0 + 39.0 * _S160) * (0.34999999403953552 + 0.64999997615814209 * _S159) * (_S162.y / 720.0)))  * float2(1.08000004291534424, 0.69999998807907104);
    array<float2, int(4)> _S177 = { float2(0.20000000298023224, 0.92000001668930054), float2(-0.80000001192092896, 0.55000001192092896), float2(0.98000001907348633, 0.15000000596046448), float2(0.62000000476837158, -0.69999998807907104) };

#line 409
    uint i_1 = 0U;

#line 409
    float3 farRadiance_0 = _S169;


    for(;;)
    {

#line 412
        if(i_1 < 4U)
        {
        }
        else
        {

#line 412
            break;
        }
        float2 _S178 = _S177[i_1] * _S176;

#line 414
        int2 _S179 = clampPixel_0(_S156, _S157, int2(round(_S164 + _S178)));

#line 414
        int2 _S180 = clampPixel_0(_S156, _S157, int2(round(_S164 - _S178)));


        int3 _S181 = int3(_S179, int(0));
        int3 _S182 = int3(_S180, int(0));

#line 418
        float3 farRadiance_1 = farRadiance_0 + untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S181)).xy), uint(((_S181)).z))).xyz) + untonemap_0(((kernelContext_3->water_0->reflection_0).read(vec<uint,2>(((_S182)).xy), uint(((_S182)).z))).xyz);

#line 412
        i_1 = i_1 + 1U;

#line 412
        farRadiance_0 = farRadiance_1;

#line 412
    }

#line 421
    return mix(_S175, farRadiance_0 * float3(0.125) , float3((_S166 * smoothstep(0.05000000074505806, 0.43000000715255737, _S160) * (0.51999998092651367 + 0.43000000715255737 * _S159))) );
}


#line 15029 "hlsl.meta.slang"
float3 oceanSkyProbe_0(WaterParams_0 device* _S183, int _S184, float3 _S185, float _S186)
{

#line 15029
    WaterParams_0 device* _S187 = _S183+_S184;

#line 428 "water.slang"
    float _S188 = mix(clamp(_S185.y, -1.0, 1.0), 0.27000001072883606, _S186 * _S186);


    return mix(mix(_S187->probeHorizon_0.xyz, _S187->probeZenith_0.xyz, float3(sqrt(max(0.0, _S188))) ), _S187->probeGround_0.xyz, float3(saturate(- _S188)) );
}



float boundedWaterHighlight_0(float normalDotHalf_0, float roughness_0)
{
    float _S189 = roughness_0 * roughness_0;

    float _S190 = _S189 / max(_S189, 1.0 - (1.0 - _S189) * normalDotHalf_0 * normalDotHalf_0);
    return _S190 * _S190;
}


#line 450
float4 shadeWater_1(const VertexOutput_0 thread* input_1, float4 device* table_words_1, KernelContext_0 thread* kernelContext_4)
{

#line 450
    WaterParams_0 device* _S191 = kernelContext_4->water_0->params_0;

#line 450
    WaterParams_0 device* _S192 = kernelContext_4->water_0->params_0+int(0);

#line 455
    float3 normal_3 = normalize(input_1->normal_0);

#line 455
    float3 _S193 = input_1->world_0;
    float3 _S194 = normalize(kernelContext_4->push_0->eye_0.xyz - input_1->world_0);

#line 456
    float3 normal_4;
    if((dot(normal_3, _S194)) < 0.0)
    {

#line 457
        normal_4 = - normal_3;

#line 457
    }
    else
    {

#line 457
        normal_4 = normal_3;

#line 457
    }

#line 464
    float2 _S195 = _S193.xz;

#line 464
    float3 _S196 = microWaterNormal_0(_S191, int(0), normal_4, _S195);
    float3 _S197 = kernelContext_4->push_0->sun_0.xyz;

#line 465
    float _S198 = sunThroughClouds_0(_S193, kernelContext_4);

#line 465
    float3 _S199 = _S197 * float3(_S198) ;
    float _S200 = saturate(dot(normal_4, - kernelContext_4->push_0->light_0.xyz));


    float3 _S201 = kernelContext_4->push_0->ambient_0.xyz + _S199 * float3(saturate(- kernelContext_4->push_0->light_0.y)) ;

)cy_msl",
    R"cy_msl(#line 469
    float4 _S202 = input_1->clip_0;

#line 475
    int2 _S203 = int2(input_1->clip_0.xy);
    int3 _S204 = int3(_S203, int(0));

#line 476
    float _S205 = ((kernelContext_4->water_0->refractionDepth_0).read(vec<uint,2>(((_S204)).xy), uint(((_S204)).z)).x);
    bool _S206 = _S205 > 0.0;
    float2 _S207 = float2(_S203);

#line 478
    float2 _S208 = float2(0.5) ;

#line 478
    float3 _S209 = worldAt_0(_S191, int(0), _S207 + _S208, _S205);

#line 478
    float _S210;
    if(_S206)
    {

#line 479
        _S210 = max(_S193.y - _S209.y, 0.0);

#line 479
    }
    else
    {

#line 479
        _S210 = 10000.0;

#line 479
    }

    float2 _S211 = _S209.xz;

#line 481
    float _S212 = max(length(dfdx(_S211)), length(dfdy(_S211)));

#line 481
    float shore_1;


    if(_S206)
    {

#line 484
        shore_1 = _S192->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, _S210));

#line 484
    }
    else
    {

#line 484
        shore_1 = 0.0;

#line 484
    }

    float2 _S213 = normal_4.xz;

#line 486
    float4 _S214 = _S192->viewport_0;

#line 486
    float _S215 = _S192->viewport_0.z;

#line 486
    float2 _S216 = _S213 * float2(_S215)  * float2(saturate(_S210 * 0.5)) ;
    float2 _S217 = _S196.xz - _S213;

#line 487
    float2 _S218 = _S217 * float2((shore_1 * 0.25999999046325684 * _S215)) ;
    float2 _S219 = _S216 + _S218;

#line 488
    int2 _S220 = clampPixel_0(_S191, int(0), _S203 + int2(round(_S219)));

    int3 _S221 = int3(_S220, int(0));

#line 490
    float bentDepth_2 = ((kernelContext_4->water_0->refractionDepth_0).read(vec<uint,2>(((_S221)).xy), uint(((_S221)).z)).x);
    float _S222 = _S202.z;

#line 491
    bool _S223;

#line 491
    if(bentDepth_2 > _S222)
    {

#line 491
        _S223 = true;

#line 491
    }
    else
    {

#line 491
        if(_S206)
        {

#line 491
            _S223 = bentDepth_2 <= 0.0;

#line 491
        }
        else
        {

#line 491
            _S223 = false;

#line 491
        }

#line 491
    }

#line 491
    float bentDepth_3;

#line 491
    int2 bentPixel_1;

#line 491
    if(_S223)
    {

#line 491
        bentPixel_1 = _S203;

#line 491
        bentDepth_3 = _S205;

#line 491
    }
    else
    {

#line 491
        bentPixel_1 = _S220;

#line 491
        bentDepth_3 = bentDepth_2;

#line 491
    }

#line 491
    float3 _S224 = worldAt_0(_S191, int(0), float2(bentPixel_1) + _S208, bentDepth_3);

#line 497
    bool _S225 = bentDepth_3 > 0.0;

#line 497
    if(_S225)
    {

#line 497
        bentDepth_3 = length(_S224 - _S193);

#line 497
    }
    else
    {

#line 497
        bentDepth_3 = 10000.0;

#line 497
    }

#line 497
    float4 _S226 = _S192->extinction_0;



    float3 _S227 = _S192->extinction_0.xyz;

#line 501
    float3 _S228 = exp(- _S227 * float3(bentDepth_3) );
    bool _S229 = shore_1 > 0.0;

#line 502
    float3 transmittance_0;

#line 502
    if(_S229)
    {

#line 502
        transmittance_0 = exp(- (_S227 * (float3(1.0)  - float3(shore_1)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_3) );

#line 502
    }
    else
    {

#line 502
        transmittance_0 = _S228;

#line 502
    }

#line 511
    int3 _S230 = int3(bentPixel_1, int(0));

#line 511
    float3 bedRadiance_2 = untonemap_0(((kernelContext_4->water_0->refraction_0).read(vec<uint,2>(((_S230)).xy), uint(((_S230)).z))).xyz);
    if(_S229)
    {

#line 512
        _S223 = _S225;

#line 512
    }
    else
    {

#line 512
        _S223 = false;

#line 512
    }

#line 512
    float3 bedRadiance_3;

#line 512
    if(_S223)
    {

#line 512
        float3 _S231 = shallowBedFilter_0(_S191, int(0), _S207 + _S219, _S222, _S224.y, _S212, bedRadiance_2, kernelContext_4);

#line 512
        bedRadiance_3 = mix(bedRadiance_2, _S231, float3(shore_1) );

#line 512
    }
    else
    {

#line 512
        bedRadiance_3 = bedRadiance_2;

#line 512
    }

#line 512
    float4 _S232 = _S192->surface_0;

#line 522
    float _S233 = _S192->surface_0.z;

#line 522
    if(_S233 > 0.0)
    {

#line 522
        _S223 = _S225;

#line 522
    }
    else
    {

#line 522
        _S223 = false;

#line 522
    }

#line 522
    float trailCoverage_0;

#line 522
    if(_S223)
    {


        float _S234 = max(_S232.x - _S224.y, 0.0);
        float3 _S235 = _S199 * float3(saturate(- kernelContext_4->push_0->light_0.y)) ;
        float3 _S236 = float3(1.0) ;

#line 528
        float _S237 = dot(_S235, _S236) / max(dot(_S235 + kernelContext_4->push_0->ambient_0.xyz, _S236), 9.99999997475242708e-07);
        float _S238 = exp(- _S226.y * _S234);



        if(_S229)
        {

)cy_msl",
    R"cy_msl(#line 533
            trailCoverage_0 = mix(_S212, max(_S212, 0.34999999403953552 + 0.15999999642372131 * _S234), shore_1);

#line 533
        }
        else
        {

#line 533
            trailCoverage_0 = _S212;

#line 533
        }

#line 533
        float _S239 = causticFocus_0(_S191, int(0), _S224.xz, _S234, trailCoverage_0);

#line 538
        if(_S229)
        {

#line 538
            shore_1 = 1.0 + (_S239 - 1.0) * (1.0 - 0.46000000834465027 * shore_1);

#line 538
        }
        else
        {

#line 538
            shore_1 = _S239;

#line 538
        }

#line 538
        bedRadiance_3 = bedRadiance_3 * float3((1.0 + _S233 * _S237 * _S238 * (shore_1 - 1.0))) ;

#line 522
    }

#line 522
    float4 _S240 = _S192->inScatter_0;

#line 545
    float3 refracted_1 = bedRadiance_3 * transmittance_0 + (float3(1.0)  - transmittance_0) * _S192->inScatter_0.xyz * _S201;

#line 550
    float _S241 = _S193.y - _S232.x;
    float _S242 = length(_S213);

#line 551
    float4 _S243 = _S192->caustic_0;

    float _S244 = _S192->caustic_0.z;
    float3 refracted_2 = refracted_1 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S199 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S241) * smoothstep(0.02500000037252903, 0.31999999284744263, _S242) * pow(saturate(dot(_S194, kernelContext_4->push_0->light_0.xyz)), 3.0) * _S244)) ;
    float _S245 = _S192->opticalDetail_0.x;

#line 555
    float3 refracted_3;

#line 555
    if(_S245 > 0.0)
    {

#line 555
        refracted_3 = refracted_2 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S199 * float3((0.31000000238418579 * _S245 * smoothstep(0.07999999821186066, 0.72000002861022949, _S241) * smoothstep(0.01499999966472387, 0.23999999463558197, _S242) * pow(saturate(dot(_S194, kernelContext_4->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_4->push_0->light_0.y))) ;

#line 555
    }
    else
    {

#line 555
        refracted_3 = refracted_2;

#line 555
    }

#line 572
    float _S246 = 1.0 - saturate(dot(normal_4, _S194));

#line 577
    float _S247 = _S243.w;

#line 577
    float2 _S248 = _S217 * float2((6.0 * _S247 * _S246)) ;



    float2 _S249 = normalize(kernelContext_4->push_0->row0_0.xz);
    float2 _S250 = _S213 + (_S217 * float2(0.46000000834465027)  + _S248 * float2(rsqrt(1.0 + 49.0 * dot(_S248, _S248))) );
    float2 _S251 = float2(dot(_S250, _S249), dot(_S250, float2(- _S249.y, _S249.x))) * float2(_S214.w) ;

    float2 _S252 = _S214.xy;

#line 585
    float3 _S253 = filteredWaterReflection_0(_S191, int(0), _S207 + boundedReflectionOffset_0(_S207, _S252, _S251), _S246, _S247, kernelContext_4);

#line 585
    float3 reflected_0;


    if((_S192->probeHorizon_0.w) > 0.5)
    {



        float2 _S254 = _S207 + _S251;
        float2 _S255 = min(_S254, _S252 - float2(1.0)  - _S254);

#line 600
        float _S256 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S255.x, _S255.y) / _S214.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_4->push_0->eye_0.xyz - _S193)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S247)));

#line 600
        float3 _S257 = oceanSkyProbe_0(_S191, int(0), reflect(- _S194, _S196), _S247);

#line 600
        reflected_0 = mix(_S253, _S257, float3((_S256 * _S244)) );

#line 588
    }
    else
    {

#line 588
        reflected_0 = _S253;

#line 588
    }

#line 610
    float _S258 = _S240.w;
    float _S259 = 1.0 - saturate(dot(_S196, _S194));

#line 623
    float3 _S260 = normalize(- kernelContext_4->push_0->light_0.xyz + _S194);

#line 628
    float _S261 = saturate(dot(_S196, _S260));

#line 638
    float3 lit_1 = mix(refracted_3, reflected_0, float3((_S258 + (1.0 - _S258) * (pow(_S259, 5.0) / (1.0 + 2.59999990463256836 * _S244 * _S247 * _S259 * _S259)))) ) + _S199 * float3(mix(pow(saturate(dot(normal_4, _S260)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S261, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S261, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_4->push_0->light_0.y), _S244))  * float3(kernelContext_4->push_0->sun_0.w) ;

#line 643
    float _S262 = _S226.w;

#line 643
    bool _S263 = _S262 > 0.0;

#line 643
    if(_S263)
    {

#line 643
        _S223 = _S206;

#line 643
    }
    else
    {

#line 643
        _S223 = false;

#line 643
    }

#line 643
    if(_S223)
    {

#line 643
        shore_1 = saturate(1.0 - _S210 / _S262) * foamBreakup_0(_S195, _S232.y);

#line 643
    }
    else
    {

#line 643
        shore_1 = 0.0;

#line 643
    }

#line 643
    float3 _S264 = input_1->color_0;

#line 648
    float open_1 = saturate((input_1->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 654
    float _S265 = _S232.y;

#line 654
    float _S266 = foamBreakup_0(_S195 * float2(1.70000004768371582)  + float2(2.0) , _S265);
    float _S267 = smoothstep(0.05999999865889549, 0.43999999761581421, open_1) * (0.55000001192092896 + 0.44999998807907104 * _S266);


    float _S268 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S264.y));
    float _S269 = max(length(dfdx(_S195)), length(dfdy(_S195)));
    if(_S268 > 0.0)
    {



        float _S270 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S195 * float2(1.89999997615814209) , _S265 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S269));
        float _S271 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S266 - 0.5) * 2.0);
        if(_S206)
        {

#line 667
            bentDepth_3 = smoothstep(0.34999999403953552, 2.29999995231628418, _S210);

#line 667
        }
        else
        {

#line 667
            bentDepth_3 = 1.0;

#line 667
        }

#line 667
        trailCoverage_0 = _S244 * _S268 * (0.07000000029802322 + 0.87999999523162842 * _S270 * _S271) * bentDepth_3;

#line 660
    }
    else
    {

#line 660
        trailCoverage_0 = 0.0;

#line 660
    }

#line 670
    float _S272 = mix(open_1, _S267, _S244);
    if(_S206)
    {

#line 671
        _S223 = _S263;

#line 671
    }
    else
    {

#line 671
        _S223 = false;

#line 671
    }

#line 671
    if(_S223)
    {

        float _S273 = 1.0 - smoothstep(0.11999999731779099, 1.12000000476837158, _S210 / _S262);

#line 674
        shore_1 = mix(shore_1, _S273 * smoothstep(0.15000000596046448, 0.85000002384185791, (_S266 - 0.5) * 2.0 + _S273 * 0.43000000715255737), _S244);

#line 671
    }

#line 679
    float _S274 = max(shore_1, _S272);
    float _S275 = max(_S274, trailCoverage_0);
    float3 foamRadiance_0 = float3(0.89999997615814209)  * (kernelContext_4->push_0->ambient_0.xyz + _S199 * float3(_S200) );

#line 698
    return float4(tonemap_0(mix(lit_1, mix(foamRadiance_0, mix(foamRadiance_0, float3(dot(foamRadiance_0, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S275 - _S274) / max(_S275, 0.00009999999747379))) ), float3(_S275) )), 1.0);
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
    float _S276 = shape_0.z;
    return mix(planes_0.x, planes_0.y, pow(min(slice_0 + 1.0, _S276) / _S276, max(shape_0.w, 1.0)));
}

float3 cyAerialFetch_0(float4 device* table_words_2, float4 shape_1, uint slice_1, uint x_7, uint y_6, uint which_0)
{

    uint width_0 = uint(shape_1.x);

)cy_msl",
    R"cy_msl(
    return table_words_2[5U + (slice_1 * uint(shape_1.y) * width_0 + y_6 * width_0 + x_7) * 2U + which_0].xyz;
}

float3 cyAerialPlane_0(float4 device* table_words_3, float4 shape_2, uint slice_2, float2 texel_0, uint which_1)
{

    float _S277 = shape_2.x;
    float _S278 = shape_2.y;
    float2 clamped_0 = clamp(texel_0, float2(0.0) , float2(_S277 - 1.0, _S278 - 1.0));
    float _S279 = clamped_0.x;

#line 84
    uint x0_0 = uint(_S279);
    float _S280 = clamped_0.y;

#line 85
    uint y0_0 = uint(_S280);
    uint _S281 = min(x0_0 + 1U, uint(_S277) - 1U);
    uint _S282 = min(y0_0 + 1U, uint(_S278) - 1U);



    float3 _S283 = float3((_S279 - float(x0_0))) ;


    return mix(mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, y0_0, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S281, y0_0, which_1), _S283), mix(cyAerialFetch_0(table_words_3, shape_2, slice_2, x0_0, _S282, which_1), cyAerialFetch_0(table_words_3, shape_2, slice_2, _S281, _S282, which_1), _S283), float3((_S280 - float(y0_0))) );
}



CyAerialPerspective_0 cyAerialPerspectiveAt_0(float4 device* table_words_4, float3 offset_2)
{
    thread CyAerialPerspective_0 result_3;
    float3 _S284 = float3(1.0) ;

#line 102
    (&result_3)->transmittance_1 = _S284;
    float3 _S285 = float3(0.0) ;

#line 103
    (&result_3)->inScattering_0 = _S285;

    float4 forward_0 = table_words_4[int(0)];
    float4 right_0 = table_words_4[int(1)];
    float4 up_0 = table_words_4[int(2)];
    float4 shape_3 = table_words_4[int(3)];
    float4 planes_1 = table_words_4[int(4)];
    float depth_0 = dot(offset_2, forward_0.xyz);

#line 110
    bool _S286;
    if((forward_0.w) < 0.5)
    {

#line 111
        _S286 = true;

#line 111
    }
    else
    {

#line 111
        _S286 = depth_0 <= 0.0;

#line 111
    }

#line 111
    if(_S286)
    {
        return result_3;
    }



    float2 texel_1 = float2((dot(offset_2, right_0.xyz) / (depth_0 * right_0.w) * 0.5 + 0.5) * shape_3.x - 0.5, (dot(offset_2, up_0.xyz) / (depth_0 * up_0.w) * 0.5 + 0.5) * shape_3.y - 0.5);



    float _S287 = shape_3.z;

#line 122
    uint last_0 = uint(_S287) - 1U;
    float first_0 = cyAerialSliceDepth_0(shape_3, planes_1, 0.0);



    float _S288 = saturate(depth_0 / max(first_0, 9.99999997475242708e-07));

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
        float _S289 = planes_1.x;


        uint _S290 = min(uint(max(pow(saturate((depth_0 - _S289) / max(planes_1.y - _S289, 9.99999997475242708e-07)), 1.0 / max(shape_3.w, 1.0)) * _S287 - 1.0, 0.0)), last_0);

#line 133
        float3 _S291 = cyAerialPlane_0(table_words_4, shape_3, _S290, texel_1, 0U);

#line 133
        float3 _S292 = cyAerialPlane_0(table_words_4, shape_3, _S290, texel_1, 1U);


        uint _S293 = _S290 + 1U;

#line 136
        uint _S294 = min(_S293, last_0);
        float nearEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S290));
        float farEdge_0 = cyAerialSliceDepth_0(shape_3, planes_1, float(_S293));
        if(_S290 == last_0)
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
        farSlice_0 = _S294;

#line 139
        nearT_0 = _S291;

#line 139
        nearS_0 = _S292;

#line 128
    }
    else
    {

#line 128
        farSlice_0 = 0U;

#line 128
        nearT_0 = _S284;

#line 128
        fraction_0 = _S288;

#line 128
        nearS_0 = _S285;

#line 128
    }

#line 128
    float3 _S295 = cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 1U);

#line 143
    float3 _S296 = float3(fraction_0) ;

#line 143
    (&result_3)->transmittance_1 = mix(nearT_0, cyAerialPlane_0(table_words_4, shape_3, farSlice_0, texel_1, 0U), _S296);
    (&result_3)->inScattering_0 = mix(nearS_0, _S295, _S296);
    return result_3;
}


#line 243 "water.slang"
float3 bedBeforeAir_0(float4 device* table_words_5, float3 stored_0, float3 bed_0, KernelContext_0 thread* kernelContext_5)
{

#line 243
    CyAerialPerspective_0 _S297 = cyAerialPerspectiveAt_0(table_words_5, bed_0 - kernelContext_5->push_0->eye_0.xyz);


    return max(stored_0 - _S297.inScattering_0, float3(0.0) ) / max(_S297.transmittance_1, float3(0.00009999999747379) );
}



float3 seenThroughAir_0(float4 device* table_words_6, float3 world_2, float3 refracted_4, float3 reflected_1, float fresnel_0, float3 glitter_0, float3 foamRadiance_1, float foam_0, KernelContext_0 thread* kernelContext_6)
{
    CyAerialPerspective_0 _S298 = cyAerialPerspectiveAt_0(table_words_6, world_2 - kernelContext_6->push_0->eye_0.xyz);

#line 253
    float3 _S299 = float3((1.0 - fresnel_0)) ;

#line 260
    return mix(float3(fresnel_0)  * reflected_1 + (_S299 * refracted_4 + glitter_0) * _S298.transmittance_1 + _S299 * _S298.inScattering_0, foamRadiance_1 * _S298.transmittance_1 + _S298.inScattering_0, float3(foam_0) );
}


#line 450
float4 shadeWater_2(const VertexOutput_0 thread* input_2, float4 device* table_words_7, KernelContext_0 thread* kernelContext_7)
{

#line 450
    WaterParams_0 device* _S300 = kernelContext_7->water_0->params_0;

#line 450
    WaterParams_0 device* _S301 = kernelContext_7->water_0->params_0+int(0);

#line 455
    float3 normal_5 = normalize(input_2->normal_0);

#line 455
    float3 _S302 = input_2->world_0;
    float3 _S303 = normalize(kernelContext_7->push_0->eye_0.xyz - input_2->world_0);

#line 456
    float3 normal_6;
    if((dot(normal_5, _S303)) < 0.0)
    {

#line 457
        normal_6 = - normal_5;

#line 457
    }
    else
    {

#line 457
        normal_6 = normal_5;

#line 457
    }

#line 465
    float3 _S304 = kernelContext_7->push_0->sun_0.xyz;

#line 465
    float _S305 = sunThroughClouds_0(_S302, kernelContext_7);

#line 465
    float3 _S306 = _S304 * float3(_S305) ;
    float _S307 = saturate(dot(normal_6, - kernelContext_7->push_0->light_0.xyz));


    float3 _S308 = kernelContext_7->push_0->ambient_0.xyz + _S306 * float3(saturate(- kernelContext_7->push_0->light_0.y)) ;

#line 469
    float4 _S309 = input_2->clip_0;

#line 475
    int2 _S310 = int2(input_2->clip_0.xy);
    int3 _S311 = int3(_S310, int(0));

#line 476
    float _S312 = ((kernelContext_7->water_0->refractionDepth_0).read(vec<uint,2>(((_S311)).xy), uint(((_S311)).z)).x);
    bool _S313 = _S312 > 0.0;

#line 477
    float2 _S314 = float2(0.5) ;

#line 477
    float3 _S315 = worldAt_0(_S300, int(0), float2(_S310) + _S314, _S312);

#line 477
    float shore_2;

    if(_S313)
    {

#line 479
        shore_2 = max(_S302.y - _S315.y, 0.0);

#line 479
    }
    else
    {

#line 479
        shore_2 = 10000.0;

#line 479
    }

    float2 _S316 = _S315.xz;

#line 481
    float _S317 = max(length(dfdx(_S316)), length(dfdy(_S316)));

#line 486
    float2 _S318 = normal_6.xz;

#line 486
    float4 _S319 = _S301->viewport_0;

)cy_msl",
    R"cy_msl(#line 486
    int2 _S320 = clampPixel_0(_S300, int(0), _S310 + int2(round(_S318 * float2(_S301->viewport_0.z)  * float2(saturate(shore_2 * 0.5)) )));



    int3 _S321 = int3(_S320, int(0));

#line 490
    float bentDepth_4 = ((kernelContext_7->water_0->refractionDepth_0).read(vec<uint,2>(((_S321)).xy), uint(((_S321)).z)).x);

#line 490
    bool _S322;
    if(bentDepth_4 > (_S309.z))
    {

#line 491
        _S322 = true;

#line 491
    }
    else
    {

#line 491
        if(_S313)
        {

#line 491
            _S322 = bentDepth_4 <= 0.0;

#line 491
        }
        else
        {

#line 491
            _S322 = false;

#line 491
        }

#line 491
    }

#line 491
    float bentDepth_5;

#line 491
    int2 bentPixel_2;

#line 491
    if(_S322)
    {

#line 491
        bentPixel_2 = _S310;

#line 491
        bentDepth_5 = _S312;

#line 491
    }
    else
    {

#line 491
        bentPixel_2 = _S320;

#line 491
        bentDepth_5 = bentDepth_4;

#line 491
    }

#line 491
    float3 _S323 = worldAt_0(_S300, int(0), float2(bentPixel_2) + _S314, bentDepth_5);

#line 497
    bool _S324 = bentDepth_5 > 0.0;

#line 497
    if(_S324)
    {

#line 497
        bentDepth_5 = length(_S323 - _S302);

#line 497
    }
    else
    {

#line 497
        bentDepth_5 = 10000.0;

#line 497
    }

#line 497
    float4 _S325 = _S301->extinction_0;



    float3 _S326 = exp(- _S301->extinction_0.xyz * float3(bentDepth_5) );

#line 511
    int3 _S327 = int3(bentPixel_2, int(0));

#line 511
    float3 bedRadiance_4 = untonemap_0(((kernelContext_7->water_0->refraction_0).read(vec<uint,2>(((_S327)).xy), uint(((_S327)).z))).xyz);

#line 511
    float3 bedRadiance_5;

#line 518
    if(_S324)
    {

#line 518
        float3 _S328 = bedBeforeAir_0(table_words_7, bedRadiance_4, _S323, kernelContext_7);

#line 518
        bedRadiance_5 = _S328;

#line 518
    }
    else
    {

#line 518
        bedRadiance_5 = bedRadiance_4;

#line 518
    }

#line 518
    float4 _S329 = _S301->surface_0;



    float _S330 = _S301->surface_0.z;

#line 522
    if(_S330 > 0.0)
    {

#line 522
        _S322 = _S324;

#line 522
    }
    else
    {

#line 522
        _S322 = false;

#line 522
    }

#line 522
    if(_S322)
    {


        float _S331 = max(_S329.x - _S323.y, 0.0);
        float3 _S332 = _S306 * float3(saturate(- kernelContext_7->push_0->light_0.y)) ;
        float3 _S333 = float3(1.0) ;

#line 528
        float _S334 = dot(_S332, _S333) / max(dot(_S332 + kernelContext_7->push_0->ambient_0.xyz, _S333), 9.99999997475242708e-07);
        float _S335 = exp(- _S325.y * _S331);

#line 529
        float _S336 = causticFocus_0(_S300, int(0), _S323.xz, _S331, _S317);

#line 529
        bedRadiance_5 = bedRadiance_5 * float3((1.0 + _S330 * _S334 * _S335 * (_S336 - 1.0))) ;

#line 522
    }

#line 522
    float4 _S337 = _S301->inScatter_0;

#line 545
    float3 refracted_5 = bedRadiance_5 * _S326 + (float3(1.0)  - _S326) * _S301->inScatter_0.xyz * _S308;

#line 545
    int2 _S338 = clampPixel_0(_S300, int(0), _S310 + int2(round(_S318 * float2(_S319.w) )));

#line 608
    int3 _S339 = int3(_S338, int(0));

#line 608
    float3 _S340 = untonemap_0(((kernelContext_7->water_0->reflection_0).read(vec<uint,2>(((_S339)).xy), uint(((_S339)).z))).xyz);

    float _S341 = _S337.w;

#line 619
    float _S342 = _S341 + (1.0 - _S341) * pow(1.0 - saturate(dot(normal_6, _S303)), 5.0);

#line 637
    float3 _S343 = _S306 * float3(pow(saturate(dot(normal_6, normalize(- kernelContext_7->push_0->light_0.xyz + _S303))), 120.0))  * float3(kernelContext_7->push_0->sun_0.w) ;

#line 643
    float _S344 = _S325.w;

#line 643
    if(_S344 > 0.0)
    {

#line 643
        _S322 = _S313;

#line 643
    }
    else
    {

#line 643
        _S322 = false;

#line 643
    }

#line 643
    if(_S322)
    {

#line 643
        shore_2 = saturate(1.0 - shore_2 / _S344) * foamBreakup_0(_S302.xz, _S329.y);

#line 643
    }
    else
    {

#line 643
        shore_2 = 0.0;

#line 643
    }

#line 648
    float open_2 = saturate((input_2->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 648
    float3 _S345 = seenThroughAir_0(table_words_7, _S302, refracted_5, _S340, _S342, _S343, float3(0.89999997615814209)  * (kernelContext_7->push_0->ambient_0.xyz + _S306 * float3(_S307) ), max(max(shore_2, open_2), 0.0), kernelContext_7);

#line 692
    return float4(tonemap_0(_S345), 1.0);
}


#line 450
float4 shadeWater_3(const VertexOutput_0 thread* input_3, float4 device* table_words_8, KernelContext_0 thread* kernelContext_8)
{

#line 450
    WaterParams_0 device* _S346 = kernelContext_8->water_0->params_0;

#line 450
    WaterParams_0 device* _S347 = kernelContext_8->water_0->params_0+int(0);

#line 455
    float3 normal_7 = normalize(input_3->normal_0);

#line 455
    float3 _S348 = input_3->world_0;
    float3 _S349 = normalize(kernelContext_8->push_0->eye_0.xyz - input_3->world_0);

#line 456
    float3 normal_8;
    if((dot(normal_7, _S349)) < 0.0)
    {

#line 457
        normal_8 = - normal_7;

#line 457
    }
    else
    {

#line 457
        normal_8 = normal_7;

#line 457
    }

#line 464
    float2 _S350 = _S348.xz;

#line 464
    float3 _S351 = microWaterNormal_0(_S346, int(0), normal_8, _S350);
    float3 _S352 = kernelContext_8->push_0->sun_0.xyz;

#line 465
    float _S353 = sunThroughClouds_0(_S348, kernelContext_8);

)cy_msl",
    R"cy_msl(#line 465
    float3 _S354 = _S352 * float3(_S353) ;
    float _S355 = saturate(dot(normal_8, - kernelContext_8->push_0->light_0.xyz));


    float3 _S356 = kernelContext_8->push_0->ambient_0.xyz + _S354 * float3(saturate(- kernelContext_8->push_0->light_0.y)) ;

#line 469
    float4 _S357 = input_3->clip_0;

#line 475
    int2 _S358 = int2(input_3->clip_0.xy);
    int3 _S359 = int3(_S358, int(0));

#line 476
    float _S360 = ((kernelContext_8->water_0->refractionDepth_0).read(vec<uint,2>(((_S359)).xy), uint(((_S359)).z)).x);
    bool _S361 = _S360 > 0.0;
    float2 _S362 = float2(_S358);

#line 478
    float2 _S363 = float2(0.5) ;

#line 478
    float3 _S364 = worldAt_0(_S346, int(0), _S362 + _S363, _S360);

#line 478
    float _S365;
    if(_S361)
    {

#line 479
        _S365 = max(_S348.y - _S364.y, 0.0);

#line 479
    }
    else
    {

#line 479
        _S365 = 10000.0;

#line 479
    }

    float2 _S366 = _S364.xz;

#line 481
    float _S367 = max(length(dfdx(_S366)), length(dfdy(_S366)));

#line 481
    float shore_3;


    if(_S361)
    {

#line 484
        shore_3 = _S347->opticalDetail_0.x * (1.0 - smoothstep(2.59999990463256836, 7.0, _S365));

#line 484
    }
    else
    {

#line 484
        shore_3 = 0.0;

#line 484
    }

    float2 _S368 = normal_8.xz;

#line 486
    float4 _S369 = _S347->viewport_0;

#line 486
    float _S370 = _S347->viewport_0.z;

#line 486
    float2 _S371 = _S368 * float2(_S370)  * float2(saturate(_S365 * 0.5)) ;
    float2 _S372 = _S351.xz - _S368;

#line 487
    float2 _S373 = _S372 * float2((shore_3 * 0.25999999046325684 * _S370)) ;
    float2 _S374 = _S371 + _S373;

#line 488
    int2 _S375 = clampPixel_0(_S346, int(0), _S358 + int2(round(_S374)));

    int3 _S376 = int3(_S375, int(0));

#line 490
    float bentDepth_6 = ((kernelContext_8->water_0->refractionDepth_0).read(vec<uint,2>(((_S376)).xy), uint(((_S376)).z)).x);
    float _S377 = _S357.z;

#line 491
    bool _S378;

#line 491
    if(bentDepth_6 > _S377)
    {

#line 491
        _S378 = true;

#line 491
    }
    else
    {

#line 491
        if(_S361)
        {

#line 491
            _S378 = bentDepth_6 <= 0.0;

#line 491
        }
        else
        {

#line 491
            _S378 = false;

#line 491
        }

#line 491
    }

#line 491
    float bentDepth_7;

#line 491
    int2 bentPixel_3;

#line 491
    if(_S378)
    {

#line 491
        bentPixel_3 = _S358;

#line 491
        bentDepth_7 = _S360;

#line 491
    }
    else
    {

#line 491
        bentPixel_3 = _S375;

#line 491
        bentDepth_7 = bentDepth_6;

#line 491
    }

#line 491
    float3 _S379 = worldAt_0(_S346, int(0), float2(bentPixel_3) + _S363, bentDepth_7);

#line 497
    bool _S380 = bentDepth_7 > 0.0;

#line 497
    if(_S380)
    {

#line 497
        bentDepth_7 = length(_S379 - _S348);

#line 497
    }
    else
    {

#line 497
        bentDepth_7 = 10000.0;

#line 497
    }

#line 497
    float4 _S381 = _S347->extinction_0;



    float3 _S382 = _S347->extinction_0.xyz;

#line 501
    float3 _S383 = exp(- _S382 * float3(bentDepth_7) );
    bool _S384 = shore_3 > 0.0;

#line 502
    float3 transmittance_2;

#line 502
    if(_S384)
    {

#line 502
        transmittance_2 = exp(- (_S382 * (float3(1.0)  - float3(shore_3)  * float3(0.31999999284744263, 0.57999998331069946, 0.05000000074505806))) * float3(bentDepth_7) );

#line 502
    }
    else
    {

#line 502
        transmittance_2 = _S383;

#line 502
    }

#line 511
    int3 _S385 = int3(bentPixel_3, int(0));

#line 511
    float3 bedRadiance_6 = untonemap_0(((kernelContext_8->water_0->refraction_0).read(vec<uint,2>(((_S385)).xy), uint(((_S385)).z))).xyz);
    if(_S384)
    {

#line 512
        _S378 = _S380;

#line 512
    }
    else
    {

#line 512
        _S378 = false;

#line 512
    }

#line 512
    float3 bedRadiance_7;

#line 512
    if(_S378)
    {

#line 512
        float3 _S386 = shallowBedFilter_0(_S346, int(0), _S362 + _S374, _S377, _S379.y, _S367, bedRadiance_6, kernelContext_8);

#line 512
        bedRadiance_7 = mix(bedRadiance_6, _S386, float3(shore_3) );

#line 512
    }
    else
    {

#line 512
        bedRadiance_7 = bedRadiance_6;

#line 512
    }

#line 518
    if(_S380)
    {

#line 518
        float3 _S387 = bedBeforeAir_0(table_words_8, bedRadiance_7, _S379, kernelContext_8);

#line 518
        bedRadiance_7 = _S387;

#line 518
    }

#line 518
    float4 _S388 = _S347->surface_0;



    float _S389 = _S347->surface_0.z;

#line 522
    if(_S389 > 0.0)
    {

#line 522
        _S378 = _S380;

#line 522
    }
    else
    {

#line 522
        _S378 = false;

#line 522
    }

)cy_msl",
    R"cy_msl(#line 522
    float trailCoverage_1;

#line 522
    if(_S378)
    {


        float _S390 = max(_S388.x - _S379.y, 0.0);
        float3 _S391 = _S354 * float3(saturate(- kernelContext_8->push_0->light_0.y)) ;
        float3 _S392 = float3(1.0) ;

#line 528
        float _S393 = dot(_S391, _S392) / max(dot(_S391 + kernelContext_8->push_0->ambient_0.xyz, _S392), 9.99999997475242708e-07);
        float _S394 = exp(- _S381.y * _S390);



        if(_S384)
        {

#line 533
            trailCoverage_1 = mix(_S367, max(_S367, 0.34999999403953552 + 0.15999999642372131 * _S390), shore_3);

#line 533
        }
        else
        {

#line 533
            trailCoverage_1 = _S367;

#line 533
        }

#line 533
        float _S395 = causticFocus_0(_S346, int(0), _S379.xz, _S390, trailCoverage_1);

#line 538
        if(_S384)
        {

#line 538
            shore_3 = 1.0 + (_S395 - 1.0) * (1.0 - 0.46000000834465027 * shore_3);

#line 538
        }
        else
        {

#line 538
            shore_3 = _S395;

#line 538
        }

#line 538
        bedRadiance_7 = bedRadiance_7 * float3((1.0 + _S389 * _S393 * _S394 * (shore_3 - 1.0))) ;

#line 522
    }

#line 522
    float4 _S396 = _S347->inScatter_0;

#line 545
    float3 refracted_6 = bedRadiance_7 * transmittance_2 + (float3(1.0)  - transmittance_2) * _S347->inScatter_0.xyz * _S356;

#line 550
    float _S397 = _S348.y - _S388.x;
    float _S398 = length(_S368);

#line 551
    float4 _S399 = _S347->caustic_0;

    float _S400 = _S347->caustic_0.z;
    float3 refracted_7 = refracted_6 + float3(0.03999999910593033, 0.52999997138977051, 0.36000001430511475) * _S354 * float3((0.18000000715255737 * smoothstep(0.11999999731779099, 0.94999998807907104, _S397) * smoothstep(0.02500000037252903, 0.31999999284744263, _S398) * pow(saturate(dot(_S349, kernelContext_8->push_0->light_0.xyz)), 3.0) * _S400)) ;
    float _S401 = _S347->opticalDetail_0.x;

#line 555
    float3 refracted_8;

#line 555
    if(_S401 > 0.0)
    {

#line 555
        refracted_8 = refracted_7 + float3(0.04500000178813934, 0.57999998331069946, 0.40000000596046448) * _S354 * float3((0.31000000238418579 * _S401 * smoothstep(0.07999999821186066, 0.72000002861022949, _S397) * smoothstep(0.01499999966472387, 0.23999999463558197, _S398) * pow(saturate(dot(_S349, kernelContext_8->push_0->light_0.xyz)), 1.70000004768371582) * smoothstep(0.0, 0.11999999731779099, - kernelContext_8->push_0->light_0.y))) ;

#line 555
    }
    else
    {

#line 555
        refracted_8 = refracted_7;

#line 555
    }

#line 572
    float _S402 = 1.0 - saturate(dot(normal_8, _S349));

#line 577
    float _S403 = _S399.w;

#line 577
    float2 _S404 = _S372 * float2((6.0 * _S403 * _S402)) ;



    float2 _S405 = normalize(kernelContext_8->push_0->row0_0.xz);
    float2 _S406 = _S368 + (_S372 * float2(0.46000000834465027)  + _S404 * float2(rsqrt(1.0 + 49.0 * dot(_S404, _S404))) );
    float2 _S407 = float2(dot(_S406, _S405), dot(_S406, float2(- _S405.y, _S405.x))) * float2(_S369.w) ;

    float2 _S408 = _S369.xy;

#line 585
    float3 _S409 = filteredWaterReflection_0(_S346, int(0), _S362 + boundedReflectionOffset_0(_S362, _S408, _S407), _S402, _S403, kernelContext_8);

#line 585
    float3 reflected_2;


    if((_S347->probeHorizon_0.w) > 0.5)
    {



        float2 _S410 = _S362 + _S407;
        float2 _S411 = min(_S410, _S408 - float2(1.0)  - _S410);

#line 600
        float _S412 = 1.0 - smoothstep(-0.02500000037252903, 0.03999999910593033, min(_S411.x, _S411.y) / _S369.y) * (1.0 - 0.64999997615814209 * (smoothstep(105.0, 620.0, length(kernelContext_8->push_0->eye_0.xyz - _S348)) * smoothstep(0.05000000074505806, 0.46000000834465027, _S403)));

#line 600
        float3 _S413 = oceanSkyProbe_0(_S346, int(0), reflect(- _S349, _S351), _S403);

#line 600
        reflected_2 = mix(_S409, _S413, float3((_S412 * _S400)) );

#line 588
    }
    else
    {

#line 588
        reflected_2 = _S409;

#line 588
    }

#line 610
    float _S414 = _S396.w;
    float _S415 = 1.0 - saturate(dot(_S351, _S349));

#line 619
    float _S416 = _S414 + (1.0 - _S414) * (pow(_S415, 5.0) / (1.0 + 2.59999990463256836 * _S400 * _S403 * _S415 * _S415));



    float3 _S417 = normalize(- kernelContext_8->push_0->light_0.xyz + _S349);

#line 628
    float _S418 = saturate(dot(_S351, _S417));

#line 637
    float3 _S419 = _S354 * float3(mix(pow(saturate(dot(normal_8, _S417)), 120.0), (0.93999999761581421 * boundedWaterHighlight_0(_S418, 0.09000000357627869) + 0.05999999865889549 * boundedWaterHighlight_0(_S418, 0.2199999988079071)) * smoothstep(0.0, 0.05999999865889549, - kernelContext_8->push_0->light_0.y), _S400))  * float3(kernelContext_8->push_0->sun_0.w) ;

#line 643
    float _S420 = _S381.w;

#line 643
    bool _S421 = _S420 > 0.0;

#line 643
    if(_S421)
    {

#line 643
        _S378 = _S361;

#line 643
    }
    else
    {

#line 643
        _S378 = false;

#line 643
    }

#line 643
    if(_S378)
    {

#line 643
        shore_3 = saturate(1.0 - _S365 / _S420) * foamBreakup_0(_S350, _S388.y);

#line 643
    }
    else
    {

#line 643
        shore_3 = 0.0;

#line 643
    }

#line 643
    float3 _S422 = input_3->color_0;

#line 648
    float open_3 = saturate((input_3->color_0.x - 0.01999999955296516) / 0.82999998331069946);

#line 654
    float _S423 = _S388.y;

#line 654
    float _S424 = foamBreakup_0(_S350 * float2(1.70000004768371582)  + float2(2.0) , _S423);
    float _S425 = smoothstep(0.05999999865889549, 0.43999999761581421, open_3) * (0.55000001192092896 + 0.44999998807907104 * _S424);


    float _S426 = smoothstep(0.07999999821186066, 0.64999997615814209, saturate(_S422.y));
    float _S427 = max(length(dfdx(_S350)), length(dfdy(_S350)));
    if(_S426 > 0.0)
    {



        float _S428 = mix(0.30000001192092896, 1.0 - smoothstep(0.04500000178813934, 0.18999999761581421, abs(valueNoise_0(float3(_S350 * float2(1.89999997615814209) , _S423 * 0.03999999910593033)) - 0.49000000953674316)), 1.0 - smoothstep(0.25, 1.20000004768371582, _S427));
        float _S429 = smoothstep(0.30000001192092896, 0.80000001192092896, (_S424 - 0.5) * 2.0);
        if(_S361)
        {

#line 667
            bentDepth_7 = smoothstep(0.34999999403953552, 2.29999995231628418, _S365);

#line 667
        }
        else
        {

#line 667
            bentDepth_7 = 1.0;

#line 667
        }

#line 667
        trailCoverage_1 = _S400 * _S426 * (0.07000000029802322 + 0.87999999523162842 * _S428 * _S429) * bentDepth_7;

#line 660
    }
    else
    {

#line 660
        trailCoverage_1 = 0.0;

#line 660
    }

#line 670
    float _S430 = mix(open_3, _S425, _S400);
    if(_S361)
    {

#line 671
        _S378 = _S421;

#line 671
    }
    else
    {

#line 671
        _S378 = false;

#line 671
    }

#line 671
    if(_S378)
    {

        float _S431 = 1.0 - smoothstep(0.11999999731779099, 1.12000000476837158, _S365 / _S420);

#line 674
        shore_3 = mix(shore_3, _S431 * smoothstep(0.15000000596046448, 0.85000002384185791, (_S424 - 0.5) * 2.0 + _S431 * 0.43000000715255737), _S400);

#line 671
    }

#line 679
    float _S432 = max(shore_3, _S430);
    float _S433 = max(_S432, trailCoverage_1);
    float3 foamRadiance_2 = float3(0.89999997615814209)  * (kernelContext_8->push_0->ambient_0.xyz + _S354 * float3(_S355) );

)cy_msl",
    R"cy_msl(#line 681
    float3 _S434 = seenThroughAir_0(table_words_8, _S348, refracted_8, reflected_2, _S416, _S419, mix(foamRadiance_2, mix(foamRadiance_2, float3(dot(foamRadiance_2, float3(0.2125999927520752, 0.71520000696182251, 0.07220000028610229))) , float3(0.62999999523162842) ) * float3(1.27999997138977051) , float3(saturate((_S433 - _S432) / max(_S433, 0.00009999999747379))) ), _S433, kernelContext_8);

#line 692
    return float4(tonemap_0(_S434), 1.0);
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


#line 702 "water.slang"
[[fragment]] pixelOutput_0 waterFragment(pixelInput_0 _S435 [[stage_in]], float4 clip_1 [[position]], WaterCloudShadow_default_0 constant* cloudShadow_1 [[buffer(0)]], WaterSurface_default_0 constant* water_1 [[buffer(1)]], WorldPush_0 constant* push_1 [[buffer(2)]])
{

#line 702
    thread KernelContext_0 kernelContext_9;

#line 702
    (&kernelContext_9)->cloudShadow_0 = cloudShadow_1;

#line 702
    (&kernelContext_9)->water_0 = water_1;

#line 702
    (&kernelContext_9)->push_0 = push_1;

#line 702
    float4 device* table_words_10 = cloudShadow_1->aerial_0;

#line 707
    bool _S436 = ((water_1->params_0+int(0))->caustic_0.z) > 0.0;

#line 707
    float4 _S437;
    if(cyAerialPerspectiveEnabled_0(table_words_10))
    {
        if(_S436)
        {

#line 710
            thread VertexOutput_0 _S438;

#line 710
            (&_S438)->clip_0 = clip_1;

#line 710
            (&_S438)->world_0 = _S435.world_3;

#line 710
            (&_S438)->normal_0 = _S435.normal_9;

#line 710
            (&_S438)->color_0 = _S435.color_1;

#line 710
            float4 _S439 = shadeWater_3(&_S438, table_words_10, &kernelContext_9);

#line 710
            _S437 = _S439;

#line 710
        }
        else
        {

#line 710
            thread VertexOutput_0 _S440;

#line 710
            (&_S440)->clip_0 = clip_1;

#line 710
            (&_S440)->world_0 = _S435.world_3;

#line 710
            (&_S440)->normal_0 = _S435.normal_9;

#line 710
            (&_S440)->color_0 = _S435.color_1;

#line 710
            float4 _S441 = shadeWater_2(&_S440, table_words_10, &kernelContext_9);

#line 710
            _S437 = _S441;

#line 710
        }

#line 710
        pixelOutput_0 _S442 = { _S437 };

#line 710
        return _S442;
    }
    if(_S436)
    {

#line 712
        thread VertexOutput_0 _S443;

#line 712
        (&_S443)->clip_0 = clip_1;

#line 712
        (&_S443)->world_0 = _S435.world_3;

#line 712
        (&_S443)->normal_0 = _S435.normal_9;

#line 712
        (&_S443)->color_0 = _S435.color_1;

#line 712
        float4 _S444 = shadeWater_1(&_S443, table_words_10, &kernelContext_9);

#line 712
        _S437 = _S444;

#line 712
    }
    else
    {

#line 712
        thread VertexOutput_0 _S445;

#line 712
        (&_S445)->clip_0 = clip_1;

#line 712
        (&_S445)->world_0 = _S435.world_3;

#line 712
        (&_S445)->normal_0 = _S435.normal_9;

#line 712
        (&_S445)->color_0 = _S435.color_1;

#line 712
        float4 _S446 = shadeWater_0(&_S445, table_words_10, &kernelContext_9);

#line 712
        _S437 = _S446;

#line 712
    }

#line 712
    pixelOutput_0 _S447 = { _S437 };

#line 712
    return _S447;
}

)cy_msl");

} // namespace cy::sample::world
