/**
 * @file   fmm.c
 * @author Zhu Dengda (zhudengda@mail.iggcas.ac.cn)
 * @date   2023-03
 * 
*/

#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <omp.h>

#include "fmm/const.h"
#include "fmm/interp.h"
#include "fmm/query.h"
#include "fmm/coord.h"
#include "fmm/mallocfree.h"
#include "fmm/diff.h"
#include "fmm/heapsort.h"
#include "fmm/index.h"
#include "fmm/progressbar.h"
#include "fmm/fmm.h"


/**
 * 格式化正演或伴随耗时，短阶段以毫秒显示
 *
 * @param started    (in)阶段起始时刻
 * @param duration   (out)含单位的耗时文本
 */
static const char *format_elapsed(double started, char duration[32])
{
    double elapsed = omp_get_wtime() - started;
    if(elapsed < 1.0){
        snprintf(duration, 32, "%.3g ms", elapsed * 1000.0);
    } else {
        snprintf(duration, 32, "%.2f s", elapsed);
    }
    return duration;
}


/**
 * 求解局部程函方程，并对实际采用的差分模板求导
 *
 * @copydetails get_neighbour_travt
 * @param stencil   (out)非NULL时返回上游走时导数及当前慢度导数
 */
static real_t get_neighbour_travt_record(
    size_t nr, size_t nt, size_t np, size_t ntp,
    size_t ir, size_t it, size_t ip, size_t idx,
    size_t maxodr, real_t *TT,
    char *FMM_stat,  real_t s,
    real_t dr, real_t dt, real_t dp,
    char *stat, FMM_STENCIL *stencil)
{   
    if(stat!=NULL) *stat = 0;

    real_t Acoef, Bcoef, Ccoef;
    Acoef = Bcoef = 0.0;
    Ccoef = - s*s;

    real_t tarr[5], tarrR[5], tarrT[5], tarrP[5]; // max(maxodr) = 3
    tarr[0] = tarrR[0] = tarrT[0] = tarrP[0] = TT[idx];
    size_t odr, odrR, odrT, odrP;
    odr = odrR = odrT = odrP = 0;

    size_t jdx;
    size_t i;

    char sgn_r, sgn_t, sgn_p;
    sgn_r = sgn_t = sgn_p = 0;
    real_t dif, pos_dif, neg_dif;
    real_t acoef, bcoef;
    real_t pos_acoef, neg_acoef, pos_bcoef, neg_bcoef;
    real_t axis_a[3], axis_b[3];
    //------------------------------------------- R ---------------------------------------
    // --------------------------------------- negative -----------------------------------
    for(odr=0; odr<maxodr; ++odr){
        if(odr>=ir) break;
        jdx = idx - (odr+1)*ntp;
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarr[odr+1] = TT[jdx];
        if(tarr[odr+1] >= TT[jdx+ntp]) break;
    }
    get_diff_odr_inline(odr, tarr, dr, &neg_acoef, &neg_bcoef, &neg_dif);
    // --------------------------------------- positive -----------------------------------
    for(odrR=0; odrR<maxodr; ++odrR){
        if(odrR>=nr-ir-1) break;
        jdx = idx + (odrR+1)*ntp;
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarrR[odrR+1] = TT[jdx];
        if(tarrR[odrR+1] >= TT[jdx-ntp]) break;
    }
    get_diff_odr_inline(odrR, tarrR, dr, &pos_acoef, &pos_bcoef, &pos_dif);
    // compare positive and negative 
    if(neg_dif < pos_dif){
        dif = pos_dif;
        acoef = pos_acoef; // ignore *(-1)
        bcoef = pos_bcoef; // ignore *(-1)
        sgn_r = -1;
    } else {
        dif = neg_dif;
        acoef = neg_acoef;
        bcoef = neg_bcoef;
        sgn_r = 1;
        odrR = odr;
        for(i=0; i<=odrR; tarrR[i]=tarr[i], ++i);
    }
    if(dif < 0.0) acoef = bcoef = 0.0;
    axis_a[0] = acoef;
    axis_b[0] = bcoef;
    Acoef += acoef*acoef;
    Bcoef += 2*acoef*bcoef;
    Ccoef += bcoef*bcoef;

    
    //------------------------------------------- T ---------------------------------------
    // --------------------------------------- negative -----------------------------------
    for(odr=0; odr<maxodr; ++odr){
        if(odr>=it) break;
        jdx = idx - (odr+1)*np;
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarr[odr+1] = TT[jdx];
        if(tarr[odr+1] >= TT[jdx+np]) break;
    }
    get_diff_odr_inline(odr, tarr, dt, &neg_acoef, &neg_bcoef, &neg_dif);
    // --------------------------------------- positive -----------------------------------
    for(odrT=0; odrT<maxodr; ++odrT){
        if(odrT>=nt-it-1) break;
        jdx = idx + (odrT+1)*np;
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarrT[odrT+1] = TT[jdx];
        if(tarrT[odrT+1] >= TT[jdx-np]) break;
    }
    get_diff_odr_inline(odrT, tarrT, dt, &pos_acoef, &pos_bcoef, &pos_dif);
    // compare positive and negative 
    if(neg_dif < pos_dif){
        dif = pos_dif;
        acoef = pos_acoef; // ignore *(-1)
        bcoef = pos_bcoef; // ignore *(-1)
        sgn_t = -1;
    } else {
        dif = neg_dif;
        acoef = neg_acoef;
        bcoef = neg_bcoef;
        sgn_t = 1;
        odrT = odr;
        for(i=0; i<=odrT; tarrT[i]=tarr[i], ++i);
    }
    if(dif < 0.0){
        acoef = bcoef = 0.0;
    }
    axis_a[1] = acoef;
    axis_b[1] = bcoef;
    Acoef += acoef*acoef;
    Bcoef += 2*acoef*bcoef;
    Ccoef += bcoef*bcoef;


    //------------------------------------------- P ---------------------------------------
    // --------------------------------------- negative -----------------------------------
    for(odr=0; odr<maxodr; ++odr){
        if(odr>=ip) break;
        jdx = idx - (odr+1);
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarr[odr+1] = TT[jdx];
        if(tarr[odr+1] >= TT[jdx+1]) break;
    }
    get_diff_odr_inline(odr, tarr, dp, &neg_acoef, &neg_bcoef, &neg_dif);
    // --------------------------------------- positive -----------------------------------
    for(odrP=0; odrP<maxodr; ++odrP){
        if(odrP>=np-ip-1) break;
        jdx = idx + (odrP+1);
        if(FMM_stat[jdx]!=FMM_ALV) break;
        tarrP[odrP+1] = TT[jdx];
        if(tarrP[odrP+1] >= TT[jdx-1]) break;
    }
    get_diff_odr_inline(odrP, tarrP, dp, &pos_acoef, &pos_bcoef, &pos_dif);
    // compare positive and negative 
    if(neg_dif < pos_dif){
        dif = pos_dif;
        acoef = pos_acoef; // ignore *(-1)
        bcoef = pos_bcoef; // ignore *(-1)
        sgn_p = -1;
    } else {
        dif = neg_dif;
        acoef = neg_acoef;
        bcoef = neg_bcoef;
        sgn_p = 1;
        odrP = odr;
        for(i=0; i<=odrP; tarrP[i]=tarr[i], ++i);
    }
    if(dif < 0.0){
        acoef = bcoef = 0.0;
    }
    axis_a[2] = acoef;
    axis_b[2] = bcoef;
    Acoef += acoef*acoef;
    Bcoef += 2*acoef*bcoef;
    Ccoef += bcoef*bcoef;
    



    //--------------------------------------------------
    // solve second-order equation with one unknown
    // (A*T^2 - B*T + C = 0)
    real_t jdg = Bcoef*Bcoef - 4*Acoef*Ccoef;
    if(jdg <= 0.0) jdg = 0.0;
    if(fabs(Acoef)<1e-10 || fabs(Bcoef)<1e-10){
        if(stat!=NULL) *stat = -1;
#if _PRINT_ODR_BUG_ == 1
        printf("Acoef, Bcoef, Ccoef = %f, %f, %f\n", Acoef, Bcoef, Ccoef);
        printf("jdg=%f <= 0.0\n", jdg);
        getchar();
#endif      
        return -1.0;
    }
        

    bool clipped = jdg == 0.0;
    jdg = sqrt(jdg);
#if _PRINT_ODR_BUG_ == 1
    {
    printf("Acoef, Bcoef, Ccoef = %f, %f, %f\n", Acoef, Bcoef, Ccoef);
    printf("res=%f\n", (Bcoef + jdg)/(2*Acoef));
    // getchar();
    }
#endif
    real_t result = (Bcoef + jdg)/(2.0*Acoef);
    if(stencil != NULL){
        // 对选定的差分模板作隐式求导，判别式截断分支单独求导
        const size_t orders[3] = {odrR, odrT, odrP};
        const size_t strides[3] = {ntp, np, 1};
        const int signs[3] = {sgn_r, sgn_t, sgn_p};
        const real_t steps[3] = {dr, dt, dp};
        const real_t bweights[3][3] = {{1.0, 0.0, 0.0}, {2.0, -0.5, 0.0}, {3.0, -1.5, 1.0/3.0}};
        real_t denom = Acoef*result - Bcoef/2.0;
        stencil->count = 0;
        stencil->slw_weight = clipped ? 0.0 : s/denom;
        for(size_t axis=0; axis<3; ++axis){
            if(axis_a[axis] == 0.0){
                continue;
            }
            real_t factor = clipped ? axis_a[axis]/Acoef : (axis_a[axis]*result-axis_b[axis])/denom;
            for(size_t k=0; k<orders[axis]; ++k){
                size_t offset = (k+1)*strides[axis];
                size_t parent = signs[axis] > 0 ? idx-offset : idx+offset;
                size_t n = stencil->count++;
                stencil->parents[n].index = parent;
                stencil->parents[n].weight = factor*bweights[orders[axis]-1][k]/steps[axis];
            }
        }
    }
    return result;

}


/**
 * 推进 FMM 波前，可选记录局部导数与接受顺序，并在指定节点定值后停止
 *
 * @copydetails FastMarching_with_initial
 * @param record   (inout)更新关系、接受顺序和提前停止所需的节点
 */
static HEAP_DATA * FastMarching_with_initial_record(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    size_t maxodr,  const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord, bool *edgeStop, bool printbar,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots, FMM_RECORD *record)
{
    real_t dr = (nr>1)? rs[1] - rs[0] : 0.0;
    real_t dt = (nt>1)? ts[1] - ts[0] : 0.0;
    real_t dp = (np>1)? ps[1] - ps[0] : 0.0;

    // DON'T CHANGE.
    static const int xr[6] = {-1, 1,  0, 0,  0, 0};
    static const int xt[6] = { 0, 0, -1, 1,  0, 0};
    static const int xp[6] = { 0, 0,  0, 0, -1, 1};

    // convenient arrays
    real_t sin_ts[nt];
    if(sphcoord){
        for(size_t it=0; it<nt; ++it){
            sin_ts[it] = fabs(sin(ts[it]));
            if(sin_ts[it] < 1e-12) sin_ts[it] += 1e-12;
        }
    }

    size_t ntp=nt*np;

    HEAP_DATA popdata, newdata;
    size_t ir0, it0, ip0, ir, it, ip;
    size_t idx, idx0;
    real_t s;
    real_t travt_bak, travt, travt0, travt1;
    real_t h;

    real_t *pt;
    char *pstat;

    // 接收点提前停止时按待定值的目标节点计数，完整场按已定值网格节点计数
    bool live_bar = printbar && isatty(STDOUT_FILENO);
    size_t targets = record != NULL ? record->pending : 0;
    size_t grid_size = nr*ntp;
    size_t last_percent = 0;

    // printf("loop start, size=%d\n", *psize );
    char travt_stat;
    real_t maxtravt=-999;
    size_t maxidx = 0;
    // 候选模板在整次推进中复用，仅在走时改善时写入记录
    FMM_STENCIL *stencil = record != NULL ? malloc1d(1, record->stencil_bytes) : NULL;
    while(*psize > 0){

        // get the minimum one 
        popdata = HeapPop(FMM_data, psize, NroIdx, TT);
        idx0 = popdata;
        FMM_stat[idx0] = FMM_ALV;
        if(record != NULL && record->rank[idx0] != 1){
            record->order[record->count] = idx0;
            record->rank[idx0] = record->count++ + 2;
        }
        // 最后一个目标节点也要记入回传顺序，可跳过它对下游节点的更新
        if(record != NULL && record->targets != NULL && record->targets[idx0]){
            if(--record->pending == 0){
                break;
            }
        }

        unravel_index(idx0, ntp, np, &ir0, &it0, &ip0);
        travt0 = TT[idx0];

        // break loop in advance when reach the boundary
        if( edgeStop!=NULL && (
            (edgeStop[0]&&ir0==0) || (edgeStop[1]&&ir0==nr-1) || 
            (edgeStop[2]&&it0==0) || (edgeStop[3]&&it0==nt-1) || 
            (edgeStop[4]&&ip0==0) || (edgeStop[5]&&ip0==np-1)))  break;

        

        if(travt0 > maxtravt){
            maxtravt = travt0;
            maxidx = idx0;
        }
        else if(travt0 < maxtravt){
            // 当在源点附近使用加密网格时，由于需要使用一般方法初始化源点附近的走时，
            printf("pNdots=%zu, WRONG! travt0(%f) < maxtravt(%f) \n", *pNdots, travt0, maxtravt);
            print_HEAP(FMM_data, *psize, nr, nt, np, NroIdx, TT, NULL, NULL, NULL);
            printf("Tiny bug here, please let author know.\n");
        } 

        // get neighbours (max 6)
        for(size_t k=0; k<6; ++k){
            
            if(!neighbour_index(ir0, nr, xr[k], &ir)) continue;
            if(!neighbour_index(it0, nt, xt[k], &it)) continue;
            if(!neighbour_index(ip0, np, xp[k], &ip)) continue;
            
            ravel_index(&idx, ntp, np, ir, it, ip);
            // idx6_bak[k] = idx;

            pstat = FMM_stat+idx;
            // skip alive point 
            if(*pstat == FMM_ALV) continue;

            if(k<2){
                h = dr;
            } else if(k<4){
                h = dt;
                if(sphcoord) h *= rs[ir];
            } else if(k<6){
                h = dp;
                if(sphcoord) h *= rs[ir]*sin_ts[it];
            } else {
                fprintf(stderr, "BAD interval h\n");
                exit(EXIT_FAILURE);
            }

            s = Slw[idx];
            
            travt1 = travt0 + h*s;
            // compute traveltime
            pt = TT+idx;
            travt_bak = *pt;
            if(travt1 < travt_bak)  *pt = travt1;

            if(sphcoord){
                travt = get_neighbour_travt_record(
                    nr, nt, np, ntp,
                    ir, it, ip, idx,
                    maxodr, TT,
                    FMM_stat, s, dr, dt*rs[ir], dp*rs[ir]*sin_ts[it], 
                    &travt_stat, stencil);
            } else {
                travt = get_neighbour_travt_record(
                    nr, nt, np, ntp,
                    ir, it, ip, idx,
                    maxodr, TT,
                    FMM_stat, s, dr, dt, dp, 
                    &travt_stat, stencil);
            }
            
            // printf("k, travt, travt_bak = %d, %f, %f\n", k, travt, travt_bak);
            *pt = travt_bak;
            if(travt_stat<0 || travt<0) {
                // printf("get_neighbour_travt failed, use the lazy one.\n");
                travt = travt1;
                if(record != NULL){
                    stencil->count = 1;
                    stencil->slw_weight = h;
                    stencil->parents[0] = (FMM_PARENT){.index = idx0, .weight = 1.0};
                }
            }

            // Forced Causality
            if(travt < maxtravt){
                travt = maxtravt;
                if(record != NULL){
                    stencil->count = 1;
                    stencil->slw_weight = 0.0;
                    stencil->parents[0] = (FMM_PARENT){.index = maxidx, .weight = 1.0};
                }
            }

            if(travt < TT[idx]){
                // printf("get, travt, TT[idx] = %f, %f\n", travt, TT[idx]);
                TT[idx] = travt;
                if(record != NULL){
                    memcpy(fmm_record_stencil(record, idx), stencil, sizeof(*stencil) + stencil->count*sizeof(FMM_PARENT));
                }

                if(*pstat == FMM_CLS){ // CLOSE
                    MinHeap_AdjustUp(FMM_data, NroIdx[idx], NroIdx, TT);
                }
                else if(*pstat == FMM_FAR){ // FAR
                    newdata= idx;
                    FMM_data = HeapPush(FMM_data, psize, pcap, newdata, NroIdx, TT);
                    *pstat = FMM_CLS;
                    (*pNdots)--;
                }
                
            }
            // print_FMM_HEAP(FMM_data, *psize, nr, nt, np, NroIdx, TT, gTr, gTt, gTp);

        } 


        if(live_bar){
            size_t accepted = record != NULL ? record->count + record->nsource : grid_size - *pNdots - *psize;
            size_t percent = targets ? (size_t)(100.0*(targets - record->pending)/targets) : (size_t)(100.0*accepted/grid_size);
            if(percent != last_percent && percent < 100){
                printprogressBar(targets ? "Receiver target nodes " : "Accepted grid nodes ", percent);
                last_percent = percent;
            }
        }
    }
    if(live_bar && last_percent){
        fputs("\r\033[K", stdout);
    }

    free(stencil);
    return FMM_data;
}


void FastMarching(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr,  real_t tt, real_t pp,
    size_t maxodr,  const real_t *Slw,
    real_t *TT, bool sphcoord,
    size_t rfgfac, size_t rfgn, bool printbar)
{
    double started = printbar ? omp_get_wtime() : 0.0;
    if(printbar){
        printf("FMM forward: full traveltime field (%zu grid nodes)\n", nr*nt*np);
        fflush(stdout);
    }

    size_t ntp=nt*np;
    size_t nrtp=nr*ntp;
    size_t Ndots=nrtp;

    char *FMM_stat = (char *)malloc1d(nrtp, sizeof(char)); // 1 alive, 0 close, -1 far

    size_t heapsize=0, heapcapcity=nr*nt + ntp + nr*np;
    size_t *psize, *pcap;
    psize = &heapsize;
    pcap = &heapcapcity;
    HEAP_DATA *FMM_data = (HEAP_DATA *)malloc1d(heapcapcity, sizeof(HEAP_DATA));
    size_t *NroIdx = (size_t *)malloc1d(nrtp, sizeof(size_t));

    // All non-zero value of TT will be treated as efficient value,
    // and set FMM_CLS
    bool allzeroTT = true; 
    for(size_t i=0; i<nrtp; ++i){
        if(TT[i] == 0.0){
            TT[i] = 9.9e30;// init FAR Traveltime
            FMM_stat[i] = FMM_FAR;
        } else {
            FMM_data = HeapPush(FMM_data, psize, pcap, i, NroIdx, TT);
            FMM_stat[i] = FMM_CLS;

            Ndots--;
            allzeroTT = false;
        }
    }


    // if all zero in TT, then use rr, tt, pp
    if(allzeroTT){
        if(rfgfac>1 && rfgn>=1){
            FMM_data = init_source_TT_refinegrid(
                rs, nr, ts, nt, ps, np,
                rr, tt, pp,
                maxodr, Slw, TT, 
                FMM_stat, sphcoord,
                rfgfac, rfgn, printbar,
                FMM_data, psize, pcap, NroIdx, &Ndots);
        } else {
            FMM_data = init_source_TT(
            rs, nr, ts, nt, ps, np, 
            rr, tt, pp,
            Slw, TT, 
            FMM_stat, sphcoord,
            FMM_data, psize, pcap, NroIdx, &Ndots); 
        }
    }
     
    // print_FMM_HEAP(FMM_data, *psize, nr, nt, np, NroIdx, TT, NULL, NULL, NULL);

    FMM_data = FastMarching_with_initial(
        rs, nr, 
        ts, nt, 
        ps, np,
        maxodr, Slw, TT,
        FMM_stat, sphcoord, NULL, printbar,
        FMM_data, psize, pcap, NroIdx, &Ndots);

    // printf("done, Ndots=%d, size=%d\n", Ndots, *psize);
    free(FMM_data);
    free(FMM_stat);
    free(NroIdx);


    if(printbar){
        char duration[32];
        printf("FMM forward finished in %s\n", format_elapsed(started, duration));
        fflush(stdout);
    }
}




HEAP_DATA * FastMarching_with_initial(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    size_t maxodr,  const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord, bool *edgeStop, bool printbar,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots)
{
    return FastMarching_with_initial_record(
        rs, nr, ts, nt, ps, np, maxodr, Slw, TT, FMM_stat, sphcoord, edgeStop, printbar,
        FMM_data, psize, pcap, NroIdx, pNdots, NULL);
}


HEAP_DATA * init_source_TT(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp,
    const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots)
{   
    size_t ir, it, ip;
    ir = dicho_find(rs, nr, rr);
    it = dicho_find(ts, nt, tt);
    ip = dicho_find(ps, np, pp);
    if(ir==nr-1 && ir>0)    ir--;
    if(it==nt-1 && it>0)    it--;
    if(ip==np-1 && ip>0)    ip--;
    

    real_t xx, yy, zz;
    if(sphcoord) rtp2xyz(rr, tt, pp, &xx, &yy, &zz);
    

    HEAP_DATA newdata;
    real_t travt, s;
    size_t jr, jt, jp;
    size_t jdx;
    real_t dist;
    real_t r2, t2, p2, dr, dt, dp;
    real_t x2, y2, z2;
    real_t dx, dy, dz;
    
    real_t mtravt=9.9e30;
    size_t mir, mit, mip;
    size_t midx=0;  // 最小走时节点的索引

    // Tiny 2x2x2 cube
    for(size_t kr=0; kr<2; ++kr){
        jr = ir+kr;
        if(jr > nr-1) continue;
        
        r2 = rs[jr];
        dr = r2 - rr;
        for(size_t kt=0; kt<2; ++kt){
            jt = it+kt;
            if(jt > nt-1) continue;

            t2 = ts[jt];
            dt = t2 - tt;
            for(size_t kp=0; kp<2; ++kp){
                jp = ip+kp;
                if(jp > np-1) continue;

                p2 = ps[jp];
                dp = p2 - pp;

                if(sphcoord) rtp2xyz(r2, t2, p2, &x2, &y2, &z2);

                ravel_index(&jdx, nt*np, np, jr, jt, jp);
                s = Slw[jdx];
                
                if(sphcoord){
                    dx = x2-xx;
                    dy = y2-yy;
                    dz = z2-zz;
                    dist = sqrt(dx*dx + dy*dy + dz*dz);
                } else {
                    dist = sqrt(dr*dr + dt*dt + dp*dp);
                }
                
                
                travt = dist * s;
                TT[jdx] = travt;
                if(mtravt > travt){
                    midx = jdx;
                    mtravt = travt;
                }

                if(FMM_data!=NULL){
                    newdata = jdx;
                    FMM_data = HeapPush(FMM_data, psize, pcap, newdata, NroIdx, TT);
                }
                
                if(FMM_stat!=NULL) FMM_stat[jdx] = FMM_CLS;
                // print_FMM_HEAP(FMM_data, *psize, nr, nt, np, NroIdx);
                
                if(pNdots!=NULL) (*pNdots)--;
                // return FMM_data;
            }
        }
    }

    // set the node with minimum traveltime `alive`
    if(FMM_data!=NULL){
        HEAP_DATA popdata;
        popdata = HeapPop(FMM_data, psize, NroIdx, TT);
        midx = popdata;
    }
    if(FMM_stat!=NULL) FMM_stat[midx] = FMM_ALV;


    unravel_index(midx, nt*np, np, &mir, &mit, &mip);
    // Full 3x3x3 cube 
    for(int kr=-1; kr<2; ++kr){
        if(!neighbour_index(mir, nr, kr, &jr)) continue;

        r2 = rs[jr];
        dr = r2 - rr;
        for(int kt=-1; kt<2; ++kt){
            if(!neighbour_index(mit, nt, kt, &jt)) continue;

            t2 = ts[jt];
            dt = t2 - tt;
            for(int kp=-1; kp<2; ++kp){
                if(!neighbour_index(mip, np, kp, &jp)) continue;
                
                p2 = ps[jp];
                dp = p2 - pp;

                if(sphcoord) rtp2xyz(r2, t2, p2, &x2, &y2, &z2);

                ravel_index(&jdx, nt*np, np, jr, jt, jp);

                if(FMM_stat!=NULL && FMM_stat[jdx] != FMM_FAR) continue;

                s = Slw[jdx];
                
                if(sphcoord){
                    dx = x2-xx;
                    dy = y2-yy;
                    dz = z2-zz;
                    dist = sqrt(dx*dx + dy*dy + dz*dz);
                } else {
                    dist = sqrt(dr*dr + dt*dt + dp*dp);
                }
                
                
                travt = dist * s;
                TT[jdx] = travt;
                
                if(FMM_data!=NULL){
                    newdata = jdx;
                    FMM_data = HeapPush(FMM_data, psize, pcap, newdata, NroIdx, TT);
                }
                
                if(FMM_stat!=NULL) FMM_stat[jdx] = FMM_CLS;
                // print_FMM_HEAP(FMM_data, *psize, nr, nt, np, NroIdx);
                
                if(pNdots!=NULL) (*pNdots)--;
            }
        }
    }

    // print_HEAP(FMM_data, *psize, nr, nt, np, NroIdx, TT, NULL, NULL, NULL);

    return FMM_data;
}



HEAP_DATA * init_source_TT_refinegrid(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp,
    size_t maxodr,  const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord,
    size_t rfgfac, size_t rfgn, // refine grid factor and number of grids
    bool printbar,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots)
{   
    real_t dr = (nr>1)? rs[1] - rs[0] : 0.0;
    real_t dt = (nt>1)? ts[1] - ts[0] : 0.0;
    real_t dp = (np>1)? ps[1] - ps[0] : 0.0;

    size_t ntp=nt*np;

    // find the closest point
    size_t ir, it, ip;
    ir = dicho_find(rs, nr, rr);
    it = dicho_find(ts, nt, tt);
    ip = dicho_find(ps, np, pp);
    if(ir<nr-1 && fabs(rs[ir+1]-rr) < fabs(rs[ir]-rr)) ir++;
    if(it<nt-1 && fabs(ts[it+1]-tt) < fabs(ts[it]-tt)) it++;
    if(ip<np-1 && fabs(ps[ip+1]-pp) < fabs(ps[ip]-pp)) ip++;

    real_t rfg_dr, rfg_dt, rfg_dp;
    rfg_dr = dr/rfgfac;
    rfg_dt = dt/rfgfac;
    rfg_dp = dp/rfgfac;
    
    size_t rfg_ir1, rfg_ir2;
    size_t rfg_it1, rfg_it2;
    size_t rfg_ip1, rfg_ip2;
    rfg_ir1 = rfg_ir2 = ir;
    rfg_it1 = rfg_it2 = it;
    rfg_ip1 = rfg_ip2 = ip;

    // 确定加密范围
    for(size_t i=0; i<rfgn; ++i){
        if(rfg_ir1>0)    rfg_ir1--;
        if(rfg_ir2<nr-1) rfg_ir2++;
        if(rfg_it1>0)    rfg_it1--;
        if(rfg_it2<nt-1) rfg_it2++;
        if(rfg_ip1>0)    rfg_ip1--;
        if(rfg_ip2<np-1) rfg_ip2++;
    }
    // printf("rfg_ir12: %d %d, rfg_it12: %d %d, rfg_ip12: %d %d\n ", 
    //         rfg_ir1, rfg_ir2, rfg_it1, rfg_it2, rfg_ip1, rfg_ip2);

    size_t rfg_nr, rfg_nt, rfg_np;
    size_t rfg_ntp;
    size_t rfg_nrtp;
    size_t rfg_Ndots;
    rfg_nr = (rfg_ir2 - rfg_ir1)*rfgfac + 1;
    rfg_nt = (rfg_it2 - rfg_it1)*rfgfac + 1;
    rfg_np = (rfg_ip2 - rfg_ip1)*rfgfac + 1;
    rfg_ntp = rfg_nt*rfg_np;
    rfg_nrtp = rfg_nr*rfg_ntp;
    rfg_Ndots = rfg_nrtp;

    real_t *rfg_rs = (real_t *)malloc1d(rfg_nr, sizeof(real_t));
    real_t *rfg_ts = (real_t *)malloc1d(rfg_nt, sizeof(real_t));
    real_t *rfg_ps = (real_t *)malloc1d(rfg_np, sizeof(real_t));
    
    for(size_t i=0; i<rfg_nr; ++i){
        rfg_rs[i] = rs[rfg_ir1] + rfg_dr*i;
    }
    for(size_t i=0; i<rfg_nt; ++i){
        rfg_ts[i] = ts[rfg_it1] + rfg_dt*i;
    }
    for(size_t i=0; i<rfg_np; ++i){
        rfg_ps[i] = ps[rfg_ip1] + rfg_dp*i;
    }

    real_t *rfg_TT = (real_t *)malloc1d(rfg_nrtp, sizeof(real_t));
    real_t *rfg_Slw = (real_t *)malloc1d(rfg_nrtp, sizeof(real_t));
    char *rfg_FMM_stat = (char *)malloc1d(rfg_nrtp, sizeof(char)); // 1 alive, 0 close, -1 far
    
    // 插值加密的慢度场
    for(size_t i=0; i<rfg_nrtp; ++i){
        rfg_TT[i] = 9.9e30;// init FAR Traveltime
        rfg_FMM_stat[i] = FMM_FAR;

        size_t ir0, it0, ip0;
        unravel_index(i, rfg_ntp, rfg_np, &ir0, &it0, &ip0);
        rfg_Slw[i] = trilinear_one_ravel(
            rs, nr, 
            ts, nt, 
            ps, np, ntp, Slw, 
            rfg_rs[ir0], rfg_ts[it0], rfg_ps[ip0], false,
            NULL, NULL, NULL, NULL, NULL);
    }

    size_t rfg_heapsize=0, rfg_heapcapcity=rfg_nr*rfg_nt + rfg_ntp + rfg_nr*rfg_np;
    size_t *prfg_size, *prfg_cap;
    prfg_size = &rfg_heapsize;
    prfg_cap = &rfg_heapcapcity;
    HEAP_DATA *rfg_FMM_data = (HEAP_DATA *)malloc1d(rfg_heapcapcity, sizeof(HEAP_DATA));
    size_t *rfg_NroIdx = (size_t *)malloc1d(rfg_nrtp, sizeof(size_t));

    rfg_FMM_data = init_source_TT(
        rfg_rs, rfg_nr, rfg_ts, rfg_nt, rfg_ps, rfg_np, 
        rr, tt, pp,
        rfg_Slw, rfg_TT, 
        rfg_FMM_stat, sphcoord,
        rfg_FMM_data, prfg_size, prfg_cap, rfg_NroIdx, &rfg_Ndots);   


    bool edgeStop[6] = {true, true, true, true, true, true};
    if(rfg_ir1==0)    edgeStop[0] = false;
    if(rfg_ir2==nr-1) edgeStop[1] = false;
    if(rfg_it1==0)    edgeStop[2] = false;
    if(rfg_it2==nt-1) edgeStop[3] = false;
    if(rfg_ip1==0)    edgeStop[4] = false;
    if(rfg_ip2==np-1) edgeStop[5] = false;
    rfg_FMM_data = FastMarching_with_initial(
        rfg_rs, rfg_nr, 
        rfg_ts, rfg_nt, 
        rfg_ps, rfg_np,
        maxodr, rfg_Slw, rfg_TT,
        rfg_FMM_stat, sphcoord, edgeStop, printbar, // break loop in advance
        rfg_FMM_data, prfg_size, prfg_cap, rfg_NroIdx, &rfg_Ndots);

    // record result to main TT 
    for(size_t jr=rfg_ir1, rfg_jr=0; jr<=rfg_ir2; ++jr, rfg_jr+=rfgfac){
    for(size_t jt=rfg_it1, rfg_jt=0; jt<=rfg_it2; ++jt, rfg_jt+=rfgfac){
        size_t jdx1=0, jdx2=0;
        bool has_point = false;
        for(size_t jp=rfg_ip1, rfg_jp=0; jp<=rfg_ip2; ++jp, rfg_jp+=rfgfac){
            size_t jdx, rfg_jdx;
            ravel_index(&jdx, ntp, np, jr, jt, jp);
            ravel_index(&rfg_jdx, rfg_ntp, rfg_np, rfg_jr, rfg_jt, rfg_jp);

            if(rfg_FMM_stat[rfg_jdx] == FMM_FAR) continue;

            // 将最外侧的节点加入堆
            if(!has_point) jdx1 = jdx;
            jdx2 = jdx;
            has_point = true;

            TT[jdx] = rfg_TT[rfg_jdx];
            // printf("rfg_TT = %f, jr, jt, jp %d, %d, %d\n", rfg_TT[rfg_jdx], jr, jt, jp);
            FMM_stat[jdx] = FMM_ALV;
            if(pNdots!=NULL) (*pNdots)--;
        }
        if(has_point){
            FMM_data = HeapPush(FMM_data, psize, pcap, jdx1, NroIdx, TT);
            FMM_stat[jdx1] = FMM_CLS;
        }
        if(has_point && jdx2!=jdx1){
            FMM_data = HeapPush(FMM_data, psize, pcap, jdx2, NroIdx, TT);
            FMM_stat[jdx2] = FMM_CLS;
        }

    }}

    free(rfg_TT);
    free(rfg_Slw);
    free(rfg_rs);
    free(rfg_ts);
    free(rfg_ps);

    free(rfg_FMM_data);
    free(rfg_NroIdx);


    return FMM_data;
}





real_t get_neighbour_travt(
    size_t nr, size_t nt, size_t np, size_t ntp,
    size_t ir, size_t it, size_t ip, size_t idx,
    size_t maxodr, real_t *TT,
    char *FMM_stat,  real_t s,
    real_t dr, real_t dt, real_t dp,
    char *stat)
{
    return get_neighbour_travt_record(nr, nt, np, ntp, ir, it, ip, idx, maxodr, TT, FMM_stat, s, dr, dt, dp, stat, NULL);
}


/**
 * 计算坐标点到震源的距离，球坐标使用弦长
 *
 * @param r          (in)节点维度1坐标
 * @param t          (in)节点维度2坐标
 * @param p          (in)节点维度3坐标
 * @param rr         (in)震源维度1坐标
 * @param tt         (in)震源维度2坐标
 * @param pp         (in)震源维度3坐标
 * @param sphcoord   (in)是否使用球坐标
 * @return 节点与震源的距离
 */
static real_t source_distance(real_t r, real_t t, real_t p, real_t rr, real_t tt, real_t pp, bool sphcoord)
{
    if(r == rr && t == tt && p == pp){
        return 0.0;
    }
    if(sphcoord){
        rtp2xyz(r, t, p, &r, &t, &p);
        rtp2xyz(rr, tt, pp, &rr, &tt, &pp);
    }
    real_t dr = r-rr;
    real_t dt = t-tt;
    real_t dp = p-pp;
    return sqrt(dr*dr + dt*dt + dp*dp);
}

/**
 * 将插值结果的伴随量按相同权重累加回网格
 *
 * @param indices   (in)插值单元的三个维度索引
 * @param weights   (in)三次线性插值权重
 * @param ntp       (in)维度2长度与维度3长度的乘积
 * @param np        (in)维度3长度
 * @param value     (in)插值结果的伴随量
 * @param adjoint   (inout)网格伴随数组
 */
static void scatter_interpolation(
    const size_t indices[6], const real_t weights[2][2][2], size_t ntp, size_t np, real_t value, real_t *adjoint)
{
    for(size_t i=0; i<2; ++i){
        for(size_t j=0; j<2; ++j){
            for(size_t k=0; k<2; ++k){
                size_t idx = indices[i]*ntp + indices[2+j]*np + indices[4+k];
                adjoint[idx] += value*weights[i][j][k];
            }
        }
    }
}

int FastMarching_record(
    const real_t *rs, size_t nr, const real_t *ts, size_t nt, const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp, size_t maxodr, const real_t *Slw,
    const real_t *receivers, size_t nrec, real_t *TT, bool sphcoord, bool printbar, bool earlystopping, FMM_RECORD **result)
{
    double started = printbar ? omp_get_wtime() : 0.0;
    if(printbar){
        if(earlystopping && nrec){
            printf("FMM forward: stop when interpolation nodes for %zu receiver%s are accepted\n", nrec, nrec == 1 ? "" : "s");
        } else {
            printf("FMM forward: full traveltime field (%zu grid nodes)\n", nr*nt*np);
        }
        fflush(stdout);
    }

    size_t ntp = nt*np;
    size_t n = nr*ntp;
    size_t remaining = n;
    size_t heapsize = 0;
    size_t heapcapacity = nr*nt + ntp + nr*np;
    char *state = malloc1d(n, sizeof(char));
    size_t *heapindex = malloc1d(n, sizeof(size_t));
    HEAP_DATA *heap = malloc1d(heapcapacity, sizeof(HEAP_DATA));
    // 记录及数组位于同一块内存，节点模板和索引之后对齐走时伴随工作数组
    // 各轴最多有 min(maxodr, 轴长-1) 个上游节点，单节点轴不占模板空间
    size_t rparents = nr-1 < maxodr ? nr-1 : maxodr;
    size_t tparents = nt-1 < maxodr ? nt-1 : maxodr;
    size_t pparents = np-1 < maxodr ? np-1 : maxodr;
    size_t stencil_bytes = sizeof(FMM_STENCIL) + (rparents + tparents + pparents)*sizeof(FMM_PARENT);
    size_t index_end = sizeof(FMM_RECORD) + n * (stencil_bytes + 2 * sizeof(size_t));
    size_t alignment = __alignof__(real_t);
    size_t work_offset = ((index_end + alignment - 1) / alignment) * alignment;
    FMM_RECORD *record = malloc1d(1, work_offset + n * sizeof(real_t));
    unsigned char *stencils = (unsigned char *)(record + 1);
    size_t *order = (size_t *)(stencils + n*stencil_bytes);
    real_t *time_adjoint = (real_t *)((char *)record + work_offset);
    *record = (FMM_RECORD){
        .axes = {rs, ts, ps}, .shape = {nr, nt, np}, .ntp = ntp, .size = n, .times = TT,
        .stencils = stencils, .stencil_bytes = stencil_bytes, .order = order, .rank = order + n, .time_adjoint = time_adjoint,
        .targets = earlystopping && nrec > 0 ? malloc1d(n, sizeof(bool)) : NULL
    };
    memset(time_adjoint, 0, n * sizeof(*time_adjoint));

    real_t dr = nr > 1 ? rs[1]-rs[0] : 1.0;
    real_t dt = nt > 1 ? ts[1]-ts[0] : 1.0;
    real_t dp = np > 1 ? ps[1]-ps[0] : 1.0;
    int status = 0;

    // 插值源点慢度并初始化走时
    real_t source_slowness = trilinear_one_ravel(
        rs, nr, ts, nt, ps, np, ntp, Slw, rr, tt, pp, false,
        NULL, NULL, NULL, record->source_indices, record->source_weights);
    for(size_t i=0; i<n; ++i){
        size_t ir, it, ip;
        unravel_index(i, ntp, np, &ir, &it, &ip);
        bool fixed = (nr == 1 || fabs((rs[ir]-rr)/dr) <= 1.0+1e-12) &&
                     (nt == 1 || fabs((ts[it]-tt)/dt) <= 1.0+1e-12) &&
                     (np == 1 || fabs((ps[ip]-pp)/dp) <= 1.0+1e-12);
        record->rank[i] = fixed ? 1 : 0;
        state[i] = fixed ? FMM_ALV : FMM_FAR;
        TT[i] = 9.9e30;
        if(record->targets != NULL){
            record->targets[i] = false;
        }
        if(fixed){
            real_t distance = source_distance(rs[ir], ts[it], ps[ip], rr, tt, pp, sphcoord);
            // 初值节点无需参与接受顺序，距离直接记录为源点慢度偏导
            record->order[n - 1 - record->nsource++] = i;
            FMM_STENCIL *node = fmm_record_stencil(record, i);
            node->count = 0;
            node->slw_weight = distance;
            TT[i] = distance * source_slowness;
            if((nr > 1 && (ir == 0 || ir == nr-1)) ||
               (nt > 1 && (it == 0 || it == nt-1)) ||
               (np > 1 && (ip == 0 || ip == np-1))){
                status = 1;
            }
            heap = HeapPush(heap, &heapsize, &heapcapacity, i, heapindex, TT);
            --remaining;
        }
    }

    // 保留接收点所在单元的全部顶点，使零权重顶点也能参与常规走时插值
    if(record->targets != NULL){
        for(size_t i=0; i<nrec; ++i){
            size_t indices[6];
            // 接收点位于网格上边界时，使用边界内侧的单元
            trilinear_one_fac(rs, nr, ts, nt, ps, np, receivers[3*i], receivers[3*i+1], receivers[3*i+2], true, indices, NULL);
            for(size_t ir=0; ir<2; ++ir){
                for(size_t it=0; it<2; ++it){
                    for(size_t ip=0; ip<2; ++ip){
                        size_t idx = indices[ir]*ntp + indices[2+it]*np + indices[4+ip];
                        if(record->rank[idx] == 0 && !record->targets[idx]){
                            record->targets[idx] = true;
                            ++record->pending;
                        }
                    }
                }
            }
        }
    }

    if(record->targets == NULL || record->pending > 0){
        heap = FastMarching_with_initial_record(
            rs, nr, ts, nt, ps, np, maxodr, Slw, TT, state, sphcoord, NULL, printbar,
            heap, &heapsize, &heapcapacity, heapindex, &remaining, record);
    }

    if(record->targets != NULL){
        for(size_t i=0; i<n; ++i){
            if(record->rank[i] == 0){
                TT[i] = NAN;
            }
        }
    }
    if(printbar){
        char duration[32];
        printf("FMM forward finished in %s, %zu/%zu grid nodes accepted\n", format_elapsed(started, duration), record->count + record->nsource, n);
        fflush(stdout);
    }

    free(record->targets);
    record->targets = NULL;
    free(state);
    free(heapindex);
    free(heap);
    *result = record;
    return status;
}


bool FastMarching_adjoint_from_record(FMM_RECORD *record, const real_t *receivers, const real_t *observed,
    const real_t *weights, size_t nrec, real_t *predicted, real_t *Adj)
{
    memset(Adj, 0, record->size * sizeof(*Adj));
    if(nrec == 0){
        return true;
    }
    real_t *time_adjoint = record->time_adjoint;
    size_t last_rank = 1;

    // 求预测值及接收点注入，记录回传需要遍历的最后一个定值节点
    for(size_t i=0; i<nrec; ++i){
        size_t indices[6];
        real_t factors[2][2][2];
        trilinear_one_fac(record->axes[0], record->shape[0], record->axes[1], record->shape[1],
            record->axes[2], record->shape[2], receivers[3*i], receivers[3*i+1], receivers[3*i+2], false, indices, factors);

        for(size_t ir=0; ir<2; ++ir){
            for(size_t it=0; it<2; ++it){
                for(size_t ip=0; ip<2; ++ip){
                    size_t j = indices[ir]*record->ntp + indices[2+it]*record->shape[2] + indices[4+ip];
                    size_t rank = record->rank[j];
                    if(rank == 0){
                        memset(time_adjoint, 0, record->size * sizeof(*Adj));
                        return false;
                    }
                    if(factors[ir][it][ip] != 0.0 && rank > last_rank){
                        last_rank = rank;
                    }
                }
            }
        }
        real_t arrival = trilinear_one_Idx_ravel(indices, factors, record->times,
            record->shape[0], record->shape[1], record->shape[2], record->ntp, NULL, NULL, NULL);
        if(predicted != NULL){
            predicted[i] = arrival;
        }
        real_t injection = observed != NULL ? arrival - observed[i] : 1.0;
        if(weights != NULL){
            injection *= weights[i];
        }
        scatter_interpolation(indices, factors, record->ntp, record->shape[2], injection, time_adjoint);
    }

    // 上游节点已在正演中固定，按接受顺序回传，跳过无贡献的模板
    for(size_t k=last_rank-1; k>0; --k){
        size_t i = record->order[k-1];
        real_t value = time_adjoint[i];
        if(value == 0.0){
            continue;
        }
        time_adjoint[i] = 0.0;
        const FMM_STENCIL *node = fmm_record_stencil(record, i);
        Adj[i] = value*node->slw_weight;
        for(size_t j=0; j<node->count; ++j){
            time_adjoint[node->parents[j].index] += value*node->parents[j].weight;
        }
    }

    // 解析初值的走时依赖源点慢度，按源点插值权重回传
    real_t source_adjoint = 0.0;
    for(size_t j=0; j<record->nsource; ++j){
        size_t i = record->order[record->size - 1 - j];
        source_adjoint += time_adjoint[i]*fmm_record_stencil(record, i)->slw_weight;
        time_adjoint[i] = 0.0;
    }
    scatter_interpolation(record->source_indices, record->source_weights, record->ntp, record->shape[2], source_adjoint, Adj);
    return true;
}


int FastMarching_adjoint(
    const real_t *rs, size_t nr, const real_t *ts, size_t nt, const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp, size_t maxodr, const real_t *Slw,
    const real_t *receivers, const real_t *observed, const real_t *weights, size_t nrec,
    real_t *TT, real_t *Adj, bool sphcoord, bool printbar, bool earlystopping)
{
    FMM_RECORD *record;
    int status = FastMarching_record(rs, nr, ts, nt, ps, np, rr, tt, pp, maxodr, Slw,
        receivers, nrec, TT, sphcoord, printbar, earlystopping, &record);
    double started = printbar ? omp_get_wtime() : 0.0;
    if(printbar && nrec){
        printf("Adjoint: reusing the forward field for %zu receiver%s in one sweep\n", nrec, nrec == 1 ? "" : "s");
        fflush(stdout);
    }
    bool available = FastMarching_adjoint_from_record(record, receivers, observed, weights, nrec, NULL, Adj);
    if(printbar){
        if(!nrec){
            puts("No receivers: returning a zero gradient");
        } else if(available){
            char duration[32];
            printf("Adjoint finished in %s\n", format_elapsed(started, duration));
        } else {
            puts("Adjoint unavailable: receiver interpolation nodes were not reached");
        }
        fflush(stdout);
    }
    free(record);
    return available ? status : -1;
}


real_t FMM_raytracing(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t r0, real_t t0, real_t p0,
    real_t rr, real_t tt, real_t pp, real_t seglen, real_t segfac,
    const real_t *Slw, const real_t *TT, bool sphcoord,
    real_t *rays, size_t *N, int *stat)
{
    if(stat != NULL){
        *stat = 0;
    }

    size_t ntp = nt*np;
    size_t capacity = *N;
    size_t ndots = 0;
    real_t dr = nr>1 ? rs[1] - rs[0] : 1e-6;
    real_t dt = nt>1 ? ts[1] - ts[0] : 1e-6;
    real_t dp = np>1 ? ps[1] - ps[0] : 1e-6;

    // 用网格对角线和名义步长确定源点附近的连接范围
    real_t ht = sphcoord ? dt*rs[0] : dt;
    real_t hp = sphcoord ? dp*rs[0]*sin(ts[0]) : dp;
    real_t limitdist = fmax(sqrt(dr*dr + ht*ht + hp*hp), segfac*seglen);
    real_t gtr, gtt, gtp;

    // 源点梯度可能为零，使用相邻位置估计走时阈值
    trilinear_one_ravel(rs, nr, ts, nt, ps, np, ntp, TT, r0+dr, t0+dt, p0+dp, false, &gtr, &gtt, &gtp, NULL, NULL);
    gtr /= dr;
    gtt /= dt;
    gtp /= dp;
    if(sphcoord){
        gtt /= r0;
        gtp /= r0*sin(t0);
    }
    real_t norm = sqrt(gtr*gtr + gtt*gtt + gtp*gtp);
    real_t limit_time = limitdist*fmax(norm, 1e-2);

    real_t r1 = rr, t1 = tt, p1 = pp;
    real_t receiver_time = trilinear_one_ravel(
        rs, nr, ts, nt, ps, np, ntp, TT, r1, t1, p1, false, &gtr, &gtt, &gtp, NULL, NULL);
    real_t remaining_time = receiver_time;

    // 从接收点沿走时下降方向追踪，缓冲区最后一个位置留给源点
    while(ndots+1 < capacity){
        rays[3*ndots]   = r1;
        rays[3*ndots+1] = t1;
        rays[3*ndots+2] = p1;
        ++ndots;
        if(remaining_time <= limit_time){
            break;
        }

        // 将插值得到的梯度换算为物理分量，再归一化
        gtr /= dr;
        gtt /= dt;
        gtp /= dp;
        if(sphcoord){
            gtt /= r1;
            gtp /= r1*sin(t1);
        }
        norm = sqrt(gtr*gtr + gtt*gtt + gtp*gtp);
        if(norm > 0.0){
            gtr /= norm;
            gtt /= norm;
            gtp /= norm;
        }

        // 固定当前方向，最多试探5次，每次回退将步长减半
        real_t step = seglen;
        real_t rnext, tnext, pnext, next_time;
        real_t gtr_next, gtt_next, gtp_next;
        bool accepted = false;
        for(size_t trial=0; trial<5 && norm>0.0; ++trial){
            rnext = r1 - gtr*step;
            tnext = t1 - gtt*step/(sphcoord ? r1 : 1.0);
            pnext = p1 - gtp*step/(sphcoord ? r1*sin(t1) : 1.0);
            next_time = trilinear_one_ravel(
                rs, nr, ts, nt, ps, np, ntp, TT, rnext, tnext, pnext, false, &gtr_next, &gtt_next, &gtp_next, NULL, NULL);
            if(next_time < remaining_time){
                accepted = true;
                break;
            }
            step *= 0.5;
        }

        if(!accepted){
            // 源点附近仍允许直接连接，否则报告失败并保留已追踪的路径
            real_t x0 = r0, y0 = t0, z0 = p0;
            real_t x1 = r1, y1 = t1, z1 = p1;
            if(sphcoord){
                rtp2xyz(r0, t0, p0, &x0, &y0, &z0);
                rtp2xyz(r1, t1, p1, &x1, &y1, &z1);
            }
            real_t dx = x1-x0;
            real_t dy = y1-y0;
            real_t dz = z1-z0;
            if(sqrt(dx*dx + dy*dy + dz*dz) <= limitdist){
                break;
            }
            if(stat != NULL){
                *stat = -1;
            }
            *N = ndots;
            fprintf(stderr, "[WARNING] Ray tracing failed: no decreasing traveltime step was found after backtracking "
                            "or the gradient is invalid. Strongly heterogeneous media may have produced a very rugged traveltime field.\n");
            return NAN;
        }

        r1 = rnext;
        t1 = tnext;
        p1 = pnext;
        remaining_time = next_time;
        gtr = gtr_next;
        gtt = gtt_next;
        gtp = gtp_next;
    }

    rays[3*ndots]   = r0;
    rays[3*ndots+1] = t0;
    rays[3*ndots+2] = p0;
    *N = ndots+1;
    if(Slw == NULL){
        return receiver_time;
    }

    // 对输出路径统一作中点积分，球坐标下使用弦长，最后一段也使用相同算法
    real_t integrated_time = 0.0;
    real_t x0 = rays[0], y0 = rays[1], z0 = rays[2];
    if(sphcoord){
        rtp2xyz(rays[0], rays[1], rays[2], &x0, &y0, &z0);
    }
    for(size_t i=1; i<*N; ++i){
        const real_t *start = rays + 3*(i-1);
        const real_t *end = rays + 3*i;
        real_t rmid = (start[0] + end[0])/2.0;
        real_t tmid = (start[1] + end[1])/2.0;
        real_t pmid = (start[2] + end[2])/2.0;
        real_t x1 = end[0], y1 = end[1], z1 = end[2];
        if(sphcoord){
            rtp2xyz(end[0], end[1], end[2], &x1, &y1, &z1);
        }
        real_t dx = x1-x0;
        real_t dy = y1-y0;
        real_t dz = z1-z0;
        real_t segment_length = sqrt(dx*dx + dy*dy + dz*dz);
        real_t midpoint_slowness = trilinear_one_ravel(
            rs, nr, ts, nt, ps, np, ntp, Slw, rmid, tmid, pmid, false, NULL, NULL, NULL, NULL, NULL);
        integrated_time += midpoint_slowness*segment_length;
        x0 = x1;
        y0 = y1;
        z0 = z1;
    }
    return integrated_time;
}
