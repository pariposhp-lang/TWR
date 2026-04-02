/*****************************************************************************
**+------------------------------------------------------------------------+**
**|                                                                        |**
**|                Copyright 2014 Mistral Solutions Pvt Ltd.               |**
**|                          ALL RIGHTS RESERVED.                          |**
**|                                                                        |**
**| This software is protected by copyright law, international agreement   |**
**| and other intellectual property rights. This software may be used only |**
**| in accordance with the terms of such license and with the inclusion of |**
**| the above copyright notice.                                            |**
**|                                                                        |**
**| This software or any other copies thereof are not be provided or       |**
**| otherwise made available to any other person. No title to and/or       |**
**| ownership of the software is hereby transferred.                       |**
**|                                                                        |**
**+------------------------------------------------------------------------+**
*****************************************************************************/

/**
 * \file spInline.cuh
 *
 * \brief SP inline header file.
 *
 * \author  Lokesh Bankuru
 *
 * \version 01a, 27 June,2025,lb Created
 *
 */
#pragma once 

#ifndef SP_INLINE_H_
#define SP_INLINE_H_

#ifdef __CUDACC__

#define LIGHT_SPEED_GMPS    30

#include "spTypedef.h"

/*
 *  @param    Coordinates p,q.
 *  @return   The time taken for light to travel the distance in nano seconds.
 */
__device__ __host__ inline float getTimeDelay(Coordinates p, Coordinates q)
{
    float dx, dy, dz;

    dx = abs(p.x - q.x);
    dy = abs(p.y - q.y);
    dz = abs(p.z - q.z);
    
    return sqrtf(dx*dx + dy*dy + dz*dz)/LIGHT_SPEED_GMPS;
}

/*
 *  @brief    Complex Addition.
 */
__device__ __host__ inline Complex cAdd(Complex a, Complex b)
{
    Complex c;
    c.x = a.x + b.x;
    c.y = a.y + b.y;
    return c;
}

/*
 *  @brief    Complex multiplication.
 */
__device__ __host__ inline Complex cMul(Complex a, Complex b)
{
    Complex c;
    c.x = fmaf(a.x, b.x, -a.y * b.y);
    c.y = fmaf(a.x, b.y, +a.y * b.x);
    return c;
}

/*
 *  @brief    Complex multiplication and Addition.
 *            d = a * b + c;
 */
__device__ __host__ inline Complex cmaf(Complex a, Complex b, Complex c)
{
    Complex d;
    d.x = fmaf(a.x, b.x, c.x) - fmaf(a.y, b.y, 0.0f);
    d.y = fmaf(a.x, b.y, c.y) + fmaf(a.y, b.x, 0.0f);
    return d;
}

#endif /* #ifdef __CUDACC__ */

#endif
/* End of file spInline.cuh */

