/**
 * @file   diff.h
 * @author Zhu Dengda (zhudengda@mail.iggcas.ac.cn)
 * @date   2023-03
 * 
*/

#pragma once

#include <stdio.h>
#include <stdlib.h>

#include "fmm/const.h"

/**
 * 计算选定阶数的单侧差分，零阶表示该方向无可用上游节点
 *
 * @param odr     (in)差分阶数，范围为0到3
 * @param pt      (in)当前节点及上游节点的走时
 * @param h       (in)差分间隔
 * @param acoef   (out)差分中当前走时的系数，可为NULL
 * @param bcoef   (out)差分中上游走时的组合，可为NULL
 * @param diff    (out)差分值 a*T-b，可为NULL
 */
static inline void get_diff_odr_inline(size_t odr, const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff)
{
    real_t a, b;
    switch(odr){
        case 0:
            a = b = 0.0;
            break;
        case 1:
            a = 1.0/h;
            b = pt[1]/h;
            break;
        case 2:
            a = 3.0/(2.0*h);
            b = (4.0*pt[1] - pt[2])/(2.0*h);
            break;
        case 3:
            a = 11.0/(6.0*h);
            b = (18.0*pt[1] - 9.0*pt[2] + 2.0*pt[3])/(6.0*h);
            break;
        default:
            fprintf(stderr, "WRONG DIFFERENCE ORDER (%zu)\n", odr);
            exit(EXIT_FAILURE);
    }
    if(acoef != NULL){
        *acoef = a;
    }
    if(bcoef != NULL){
        *bcoef = b;
    }
    if(diff != NULL){
        *diff = odr == 0 ? 0.0 : a*pt[0] - b;
    }
}


/**
 * 一阶差分,  \f$ \frac{T-T_{i-1}}{h} \f$ , 形成 \f$ aT-b \f$ 的形式 
 * 
 * @param    pt      (in)数组
 * @param    h       (in)差分间隔
 * @param    acoef   (out)系数结果a
 * @param    bcoef   (out)系数结果b
 * @param    diff    (out) \f$ aT-b \f$ 值
 */
void get_diff_odr1(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff);


/**
 * 二阶差分, \f$ \frac{3T - 4T_{i-1} + T_{i-2}}{2h} \f$ , 形成 \f$ aT-b \f$ 的形式 
 * 
 * @param    pt      (in)数组
 * @param    h       (in)差分间隔
 * @param    acoef   (out)系数结果a
 * @param    bcoef   (out)系数结果b
 * @param    diff    (out) \f$ aT-b \f$ 值
 */
void get_diff_odr2(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff);


/**
 * 三阶差分, \f$ \frac{11T - 18T_{i-1} + 9T_{i-2} - 2T_{i-3}}{6h} \f$ , 形成 \f$ aT-b \f$ 的形式 
 * 
 * @param    pt      (in)数组
 * @param    h       (in)差分间隔
 * @param    acoef   (out)系数结果a
 * @param    bcoef   (out)系数结果b
 * @param    diff    (out) \f$ aT-b \f$ 值
 */
void get_diff_odr3(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff);


/**
 * 计算一 or 二 or 三阶差分 , 形成 \f$ aT-b \f$ 的形式 
 * 
 * @param    odr     (in)阶数，1or2or3
 * @param    pt      (in)数组
 * @param    h       (in)差分间隔
 * @param    acoef   (out)系数结果a
 * @param    bcoef   (out)系数结果b
 * @param    diff    (out) \f$ aT-b \f$ 值
 */
void get_diff_odr123(size_t odr, const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff);
