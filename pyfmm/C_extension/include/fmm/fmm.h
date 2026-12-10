/**
 * @file   fmm.h
 * @author Zhu Dengda (zhudengda@mail.iggcas.ac.cn)
 * @date   2023-03
 * 
*/

#pragma once

#include "fmm/const.h"
#include "fmm/heapsort.h"

#define _PRINT_ODR_BUG_ 0

#define FMM_FAR -1   ///< 波前还未触及的区域
#define FMM_CLS 0    ///< 波前面
#define FMM_ALV 1    ///< 波前已完全扫过的区域，走时已确定



/**
 * 使用Fast Marching Method计算全局走时场
 * 
 * @param     rs     (in)维度1坐标数组
 * @param     nr     (in)rs长度
 * @param     ts     (in)维度2坐标数组
 * @param     nt     (in)ts长度
 * @param     ps     (in)维度2坐标数组
 * @param     np     (in)ps长度
 * @param     rr     (in)源点维度1坐标
 * @param     tt     (in)源点维度2坐标
 * @param     pp     (in)源点维度3坐标
 * @param     maxodr (in)使用的最大差分阶数
 * @param     Slw    (in)展平的三维慢度场
 * @param     TT     (inout)展平的三维走时场，如果初始值有非零值，会被直接加入堆中，此时源点不再使用
 * @param     sphcoord  (in)是否使用球坐标
 * @param     rfgfac    (in)对于源点附近的格点间加密倍数，>1
 * @param     rfgn      (in)对于源点附近的格点间加密处理的辐射半径，>=1
 * @param     printbar  (in)是否打印进度条
 * 
 * 
 */
void FastMarching(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr,  real_t tt, real_t pp,
    size_t maxodr,  const real_t *Slw,
    real_t *TT, bool sphcoord,
    size_t rfgfac, size_t rfgn, bool printbar);


/**
 * 在有初始走时的情况下使用Fast Marching Method计算全局走时场
 * 
 * @param     rs     (in)维度1坐标数组
 * @param     nr     (in)rs长度
 * @param     ts     (in)维度2坐标数组
 * @param     nt     (in)ts长度
 * @param     ps     (in)维度2坐标数组
 * @param     np     (in)ps长度
 * @param     maxodr (in)使用的最大差分阶数
 * @param     Slw    (in)展平的三维慢度场
 * @param     TT     (inout)展平的三维走时场
 * @param     FMM_stat  (out)记录每个节点的状态(alive, close, far)
 * @param     sphcoord  (in)是否使用球坐标
 * @param     edgeStop  (in)是否在波前传播到6个边界面时提前结束计算
 * @param     printbar  (in)是否打印进度条
 * @param     FMM_data  (inout)堆首指针
 * @param     psize     (inout)堆大小，会被调整大小
 * @param     pcap      (inout)堆最大容量，视情况会被调整大小
 * @param     NroIdx    (out)一维指针，用于在节点索引位置处填上堆中的索引值
 * @param     pNdots    (inout)记录还剩下多少节点的走时未计算
 * 
 */
HEAP_DATA * FastMarching_with_initial(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    size_t maxodr,  const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord, bool *edgeStop, bool printbar,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots);



/**
 * 计算源点附近的走时
 * 
 * @param     rs     (in)维度1坐标数组
 * @param     nr     (in)rs长度
 * @param     ts     (in)维度2坐标数组
 * @param     nt     (in)ts长度
 * @param     ps     (in)维度2坐标数组
 * @param     np     (in)ps长度
 * @param     rr     (in)源点维度1坐标
 * @param     tt     (in)源点维度2坐标
 * @param     pp     (in)源点维度3坐标
 * @param     Slw    (in)展平的三维慢度场
 * @param     TT     (inout)展平的三维走时场
 * @param     FMM_stat  (out)记录每个节点的状态(alive, close, far)
 * @param     sphcoord  (in)是否使用球坐标
 * @param     FMM_data  (inout)堆首指针
 * @param     psize     (inout)堆大小，会被调整大小
 * @param     pcap      (inout)堆最大容量，视情况会被调整大小
 * @param     NroIdx    (out)一维指针，用于在节点索引位置处填上堆中的索引值
 * @param     pNdots    (inout)记录还剩下多少节点的走时未计算
 * 
 * 
 * @return    堆首指针
 */
HEAP_DATA * init_source_TT(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp,
    const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots);



/**
 * 以加密网格的方式计算源点附近的走时
 * 
 * @param     rs     (in)维度1坐标数组
 * @param     nr     (in)rs长度
 * @param     ts     (in)维度2坐标数组
 * @param     nt     (in)ts长度
 * @param     ps     (in)维度2坐标数组
 * @param     np     (in)ps长度
 * @param     rr     (in)源点维度1坐标
 * @param     tt     (in)源点维度2坐标
 * @param     pp     (in)源点维度3坐标
 * @param     maxodr (in)使用的最大差分阶数
 * @param     Slw    (in)展平的三维慢度场
 * @param     TT     (inout)展平的三维走时场
 * @param     FMM_stat  (out)记录每个节点的状态(alive, close, far)
 * @param     sphcoord  (in)是否使用球坐标
 * @param     rfgfac    (in)对于源点附近的格点间加密倍数，>1
 * @param     rfgn      (in)对于源点附近的格点间加密处理的辐射半径，>=1
 * @param     printbar  (in)是否打印进度条
 * @param     FMM_data  (inout)堆首指针
 * @param     psize     (inout)堆大小，会被调整大小
 * @param     pcap      (inout)堆最大容量，视情况会被调整大小
 * @param     NroIdx    (out)一维指针，用于在节点索引位置处填上堆中的索引值
 * @param     pNdots    (inout)记录还剩下多少节点的走时未计算
 * 
 * @return    堆首指针
 */
HEAP_DATA * init_source_TT_refinegrid(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp,
    size_t maxodr,  const real_t *Slw, real_t *TT,
    char *FMM_stat, bool sphcoord,
    size_t rfgfac, size_t rfgn, // refine grid factor and number of grids
    bool printbar,
    HEAP_DATA *FMM_data, size_t *psize, size_t *pcap, size_t *NroIdx, size_t *pNdots);



/**
 * 依据邻近的节点走时，以解一元二次方程的形式求解某点的走时
 * 
 * @param      nr      (in)维度1长度
 * @param      nt      (in)维度2长度
 * @param      np      (in)维度3长度
 * @param      ntp     (in)nt*np
 * @param      ir      (in)某点的维度1索引
 * @param      it      (in)某点的维度2索引
 * @param      ip      (in)某点的维度3索引
 * @param      idx     (in)某点的三维展开索引
 * @param      maxodr  (in)使用的最大差分阶数
 * @param      TT      (inout)展平的三维走时场
 * @param      FMM_stat  (out)记录每个节点的状态(alive, close, far)
 * @param      s         (in)某点的慢度
 * @param      dr        (in)维度1坐标间隔
 * @param      dt        (in)维度2坐标间隔
 * @param      dp        (in)维度3坐标间隔
 * @param      stat      (out)求解情况，-1表示求解出现问题，0为正常求解
 * 
 * @return     走时结果
 * 
 */
real_t get_neighbour_travt(
    size_t nr, size_t nt, size_t np, size_t ntp,
    size_t ir, size_t it, size_t ip, size_t idx,
    size_t maxodr, real_t *TT,
    char *FMM_stat,  real_t s,
    real_t dr, real_t dt, real_t dp,
    char *stat);



/**
 * 根据梯度下降，从走时场中提取初至射线
 *
 * @param     rs     (in)维度1坐标数组
 * @param     nr     (in)rs长度
 * @param     ts     (in)维度2坐标数组
 * @param     nt     (in)ts长度
 * @param     ps     (in)维度2坐标数组
 * @param     np     (in)ps长度
 * @param     r0     (in)源点维度1坐标
 * @param     t0     (in)源点维度2坐标
 * @param     p0     (in)源点维度3坐标
 * @param     rr     (in)接收点维度1坐标
 * @param     tt     (in)接收点维度2坐标
 * @param     pp     (in)接收点维度3坐标
 * @param     seglen (in)名义追踪步长，走时积分使用实际端点距离
 * @param     segfac (in)t < segfac*seglen/v，当射线追踪到在源点附近时，射线直接连接源点
 * @param     Slw    (in)展平的三维慢度场，若非NULL则按实际线段长度作中点积分，球坐标使用三维弦长，否则从走时场插值
 * @param     TT     (in)展平的三维走时场
 * @param     sphcoord  (in)是否使用球坐标
 * @param     rays      (out)输出展平的三维射线
 * @param     N         (inout)输入射线缓冲区容量，输出实际射线点数
 * @param     stat      (out)追踪状态，0为正常返回，-1为回退后走时仍无法下降或梯度无效，可传NULL
 *
 * @return    射线走时，失败时打印警告并返回NAN，rays和N仅包含失败前的有效路径，不追加源点
 *
 */
real_t FMM_raytracing(
    const real_t *rs, size_t nr,
    const real_t *ts, size_t nt,
    const real_t *ps, size_t np,
    real_t r0, real_t t0, real_t p0,
    real_t rr, real_t tt, real_t pp, real_t seglen, real_t segfac,
    const real_t *Slw, const real_t *TT, bool sphcoord,
    real_t *rays, size_t *N, int *stat);



// ============================================================================================
// ============================================================================================
// ============================================================================================

#define FMM_MAX_PARENTS 9  ///< 三维三阶差分最多使用的上游节点数

typedef struct {
    size_t index;                    ///< 上游走时节点的展平索引
    real_t weight;                   ///< 对该上游节点走时的局部导数
} FMM_PARENT;

typedef struct {
    real_t slw_weight;               ///< 慢度局部导数，解析初值节点对应源点慢度
    size_t count;                    ///< 有效上游节点数
    FMM_PARENT parents[];            ///< 按各轴的差分方向依次存储有效上游节点
} FMM_STENCIL;

typedef struct {
    const real_t *axes[3];           ///< 借用的网格坐标
    size_t shape[3];                 ///< 各维度长度
    size_t ntp;                      ///< 单个第一维切片的节点数
    size_t size;                     ///< 总节点数
    const real_t *times;             ///< 借用的走时场
    unsigned char *stencils;         ///< 各节点最终采用的更新关系，按 stencil_bytes 定位
    size_t *order;                   ///< 非源节点从前端按接受顺序记录，解析初值节点从后端记录
    size_t *rank;                    ///< 0 为未定值，1 为解析初值，2 起为接受序号
    size_t count;                    ///< 已定值的非源节点数
    size_t source_indices[6];        ///< 源点慢度的插值单元
    real_t source_weights[2][2][2];  ///< 源点慢度的插值权重
    size_t nsource;                  ///< 解析初值节点数
    bool *targets;                   ///< 正演提前停止的目标节点标记
    size_t pending;                  ///< 尚未定值的目标节点数
    real_t *time_adjoint;            ///< 复用的走时伴随工作数组
    size_t stencil_bytes;            ///< 单节点模板的字节数，由网格形状和最大差分阶数确定
} FMM_RECORD;

/**
 * 定位正演记录中指定网格节点的模板
 *
 * @param record   (in)正演记录
 * @param idx      (in)节点的展平索引
 * @return 节点模板的地址
 */
static inline FMM_STENCIL *fmm_record_stencil(const FMM_RECORD *record, size_t idx)
{
    return (FMM_STENCIL *)(record->stencils + idx*record->stencil_bytes);
}


/**
 * 正演一个源的走时场，并记录更新模板和节点接受顺序供伴随回传
 *
 * @param rs             (in)维度1等距坐标数组
 * @param nr             (in)维度1长度
 * @param ts             (in)维度2等距坐标数组
 * @param nt             (in)维度2长度
 * @param ps             (in)维度3等距坐标数组
 * @param np             (in)维度3长度
 * @param rr             (in)源点维度1坐标
 * @param tt             (in)源点维度2坐标
 * @param pp             (in)源点维度3坐标
 * @param maxodr         (in)最大差分阶数，取1、2或3
 * @param Slw            (in)展平的原网格慢度场
 * @param receivers      (in)用于提前停止的网格内接收点，按每点三个坐标连续存放
 * @param nrec           (in)接收点数量，0 表示计算完整走时场
 * @param TT             (out)展平的走时场，未定值的节点为 NaN
 * @param sphcoord       (in)是否使用球坐标
 * @param printbar       (in)是否打印进度条
 * @param earlystopping  (in)是否在全部接收点的插值节点定值后停止
 * @param result         (out)新建的记录，借用坐标和 TT，free 前这些数组需保持有效且内容不变
 * @return 正常返回0，初始化区域触及外边界时返回1
 */
int FastMarching_record(
    const real_t *rs, size_t nr, const real_t *ts, size_t nt, const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp, size_t maxodr, const real_t *Slw,
    const real_t *receivers, size_t nrec, real_t *TT, bool sphcoord, bool printbar, bool earlystopping, FMM_RECORD **result);


/**
 * 在已记录的走时场上回传接收点伴随量，可用同一记录依次计算不同观测
 *
 * @param record         (inout)正演记录及可复用工作区，同一记录不可并发调用
 * @param receivers      (in)网格内接收点，按每点三个坐标连续存放
 * @param observed       (in)观测走时，NULL 时直接注入给定权重
 * @param weights        (in)伴随权重，NULL 时每点取1
 * @param nrec           (in)接收点数量
 * @param predicted      (out)接收点预测走时，可为 NULL，仅成功后有效
 * @param Adj            (out)展平的慢度梯度，每次调用覆盖，失败时为零
 * @return 接收点插值节点均已定值时返回 true，否则返回 false
 */
bool FastMarching_adjoint_from_record(FMM_RECORD *record, const real_t *receivers, const real_t *observed,
    const real_t *weights, size_t nrec, real_t *predicted, real_t *Adj);


/**
 * 使用 FMM 计算走时场及加权走时平方误差对慢度的梯度
 *
 * 目标函数为加权走时残差的平方和除以2
 *
 * @param rs             (in)维度1坐标数组
 * @param nr             (in)维度1长度
 * @param ts             (in)维度2坐标数组
 * @param nt             (in)维度2长度
 * @param ps             (in)维度3坐标数组
 * @param np             (in)维度3长度
 * @param rr             (in)源点维度1坐标
 * @param tt             (in)源点维度2坐标
 * @param pp             (in)源点维度3坐标
 * @param maxodr         (in)最大差分阶数，取1、2或3
 * @param Slw            (in)展平的原网格慢度场
 * @param receivers      (in)接收点坐标，按每点三个坐标连续存放
 * @param observed       (in)接收点观测走时
 * @param weights        (in)观测权重，NULL表示均为1
 * @param nrec           (in)接收点数量
 * @param TT             (out)展平的走时场
 * @param Adj            (out)误差函数对各原网格慢度参数的梯度
 * @param sphcoord       (in)是否使用球坐标
 * @param printbar       (in)是否打印进度条
 * @param earlystopping  (in)为 true 且有接收点时，在接收点插值节点均已定值后停止正向传播，TT 中未定值的节点填为 NaN
 * @return 正常返回0，初始化区域触及外边界时返回1，接收点尚未定值时返回-1
 */
int FastMarching_adjoint(
    const real_t *rs, size_t nr, const real_t *ts, size_t nt, const real_t *ps, size_t np,
    real_t rr, real_t tt, real_t pp, size_t maxodr, const real_t *Slw,
    const real_t *receivers, const real_t *observed, const real_t *weights, size_t nrec,
    real_t *TT, real_t *Adj, bool sphcoord, bool printbar, bool earlystopping);
