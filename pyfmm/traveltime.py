"""
    :file:     traveltime.py  
    :author:   Zhu Dengda (zhudengda@mail.iggcas.ac.cn)  
    :date:     2023-04

"""


import os 
import warnings
import numpy as np
import numpy.ctypeslib as npct
from ctypes import byref, c_int, c_size_t
from scipy import interpolate
from typing import Union

from . import c_interfaces
from .logger import myLogger

FSM_nsweep = 0

def get_FSM_nsweep():
    r'''
        返回使用FSM计算走时场时，sweep的次数
    '''
    global FSM_nsweep 
    return FSM_nsweep

def travel_time_source(
    srcloc:list, 
    xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray, slw:np.ndarray,
    maxodr:int=2, sphcoord:bool=False, rfgfac:int=0, rfgn:int=0, printbar:bool=False,
    useFSM:bool=False, FSMeps:float=0.0, FSMmaxLoops:int=1, FSMparallel:bool=False):
    r'''
        给定源点坐标，计算全局走时场

        .. note::  最大差分阶数maxodr不建议取3，会有数值不稳定导致结果偏差的情况。默认取2。

        .. warning::  源点附近加密网格的方法不稳定，效果时好时坏，不建议使用。

        :param     srcloc:    源点坐标，直角坐标系 :math:`(x,y,z)` 或球坐标系 :math:`(r,\theta,\phi)` 
        :param       xarr:    :math:`x` 或 :math:`r` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`y` 或 :math:`\theta` 节点坐标数组，要求等距升序排列 
        :param       zarr:    :math:`z` 或 :math:`\phi` 节点坐标数组，要求等距升序排列 
        :param        slw:    形状为(nx, ny, nz)的三维慢度场
        :param     maxodr:    使用的最大差分阶数, 1 or 2 or 3
        :param   sphcoord:    是否为球坐标系
        :param     rfgfac:    对于源点附近的格点间加密倍数，>1
        :param       rfgn:    对于源点附近的格点间加密处理的辐射半径，>=1
        :param   printbar:    是否打印进度条
        :param     useFSM:    是否改用Fast Sweeping Method计算全局走时场
        :param     FSMeps:    Fast Sweeping Method收敛条件，衡量Sweep后的最大更新量
        :param  FSMmaxLoops:  Fast Sweeping Method整体迭代次数（对于3D模型，向8个方向各Sweep一次为迭代一次）  
        :param  FSMparallel:  是否使用并行Fast Sweeping Method

        :return:   三维走时场
    '''
    global FSM_nsweep 

    check_xyz_arr(xarr, yarr, zarr, sphcoord)
    check_slowness(xarr, yarr, zarr, slw)

    # 对于并行情况，至少迭代两次
    if FSMparallel:
        if FSMmaxLoops <= 1:
            myLogger.warning("For parallel FSM, maxLoops must set at least 2 (already changed).")
            FSMmaxLoops = 2

    maxodr = int(maxodr)
    rfgfac = int(rfgfac)
    rfgn = int(rfgn)

    xx, yy, zz = np.array(srcloc).astype(c_interfaces.REAL)

    if xx < xarr[0] or xx > xarr[-1]:
        raise ValueError("xx out of bound.")
    if yy < yarr[0] or yy > yarr[-1]:
        raise ValueError("yy out of bound.")
    if zz < zarr[0] or zz > zarr[-1]:
        raise ValueError("zz out of bound.")
    
    # 对于在边界上的点，提出warning
    if xx == xarr[0] or xx == xarr[-1] or \
       yy == yarr[0] or yy == yarr[-1] or \
       zz == zarr[0] or zz == zarr[-1]:
        myLogger.warning(f"Source ({str(srcloc)}) is on the boundary.")

    c_xarr = npct.as_ctypes(xarr.astype(c_interfaces.REAL))
    c_yarr = npct.as_ctypes(yarr.astype(c_interfaces.REAL))
    c_zarr = npct.as_ctypes(zarr.astype(c_interfaces.REAL))
    slw_ravel = slw.ravel().astype(c_interfaces.REAL)
    c_slw = npct.as_ctypes(slw_ravel)

    TT = np.zeros_like(slw).astype(c_interfaces.REAL)
    TT_ravel = TT.ravel()
    c_TT = npct.as_ctypes(TT_ravel)

    FastFunc = c_interfaces.C_FastMarching if not useFSM else c_interfaces.C_FastSweeping
    parse_args = [
        c_xarr, len(xarr),
        c_yarr, len(yarr),
        c_zarr, len(zarr),
        xx, yy, zz,
        maxodr, c_slw, 
        c_TT, sphcoord,
        rfgfac, rfgn, printbar
    ]
    if useFSM:
        parse_args.extend([FSMeps, FSMmaxLoops, FSMparallel])

    FSM_nsweep = FastFunc(*parse_args)

    return TT


def travel_time_iniTT(
    iniTT:np.ndarray,
    xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray, slw:np.ndarray,
    maxodr:int=2, sphcoord:bool=False, printbar:bool=False,
    useFSM:bool=False, FSMeps:float=0.0, FSMmaxLoops:int=1, FSMparallel:bool=False):
    r'''
        给定走时场初始状态，计算全局走时场

        .. note::  最大差分阶数maxodr不建议取3，会有数值不稳定导致结果偏差的情况。默认取2。

        :param      iniTT:    走时场初始状态
        :param       xarr:    :math:`x` 或 :math:`r` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`y` 或 :math:`\theta` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`z` 或 :math:`\phi` 节点坐标数组，要求等距升序排列 
        :param        slw:    形状为(nx, ny, nz)的三维慢度场
        :param     maxodr:    使用的最大差分阶数, 1 or 2 or 3
        :param   sphcoord:    是否为球坐标系
        :param   printbar:    是否打印进度条 
        :param     useFSM:    是否改用Fast Sweeping Method计算全局走时场
        :param     FSMeps:    Fast Sweeping Method收敛条件，衡量Sweep后的最大更新量
        :param  FSMmaxLoops:  Fast Sweeping Method整体迭代次数（对于3D模型，向8个方向各Sweep一次为迭代一次）  
        :param  FSMparallel:  是否使用并行Fast Sweeping Method

        :return:   三维走时场
    '''
    global FSM_nsweep

    check_xyz_arr(xarr, yarr, zarr, sphcoord)
    check_slowness(xarr, yarr, zarr, slw)

    # 对于并行情况，至少迭代两次
    if FSMparallel:
        if FSMmaxLoops <= 1:
            myLogger.warning("For parallel FSM, maxLoops must set at least 2 (already changed).")
            FSMmaxLoops = 2

    maxodr = int(maxodr)

    c_xarr = npct.as_ctypes(xarr.astype(c_interfaces.REAL))
    c_yarr = npct.as_ctypes(yarr.astype(c_interfaces.REAL))
    c_zarr = npct.as_ctypes(zarr.astype(c_interfaces.REAL))
    slw_ravel = slw.ravel().astype(c_interfaces.REAL)
    c_slw = npct.as_ctypes(slw_ravel)

    TT_ravel = iniTT.ravel().astype(c_interfaces.REAL)
    c_TT = npct.as_ctypes(TT_ravel)

    FastFunc = c_interfaces.C_FastMarching if not useFSM else c_interfaces.C_FastSweeping
    parse_args = [
        c_xarr, len(xarr),
        c_yarr, len(yarr),
        c_zarr, len(zarr),
        0.0, 0.0, 0.0,
        maxodr, c_slw, 
        c_TT, sphcoord,
        0, 0, printbar
    ]
    if useFSM:
        parse_args.extend([FSMeps, FSMmaxLoops, FSMparallel])

    FSM_nsweep = FastFunc(*parse_args)
    

    return TT_ravel.reshape(iniTT.shape)



def raytracing(
    TT:np.ndarray, srcloc:list, rcvloc:list,
    xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray,
    seglen:float, slw:Union[np.ndarray, None] = None, segfac:int=3, sphcoord:bool=False, maxdots:int=10000, return_status:bool=False):
    r'''
        根据给定源点坐标计算的走时场，使用梯度下降法做射线追踪

        :param         TT:    走时场
        :param     srcloc:    源点坐标，直角坐标系 :math:`(x,y,z)` 或球坐标系 :math:`(r,\theta,\phi)` 
        :param     rcvloc:    接收点坐标，直角坐标系 :math:`(x,y,z)` 或球坐标系 :math:`(r,\theta,\phi)` 
        :param       xarr:    :math:`x` 或 :math:`r` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`y` 或 :math:`\theta` 节点坐标数组，要求等距升序排列 
        :param       zarr:    :math:`z` 或 :math:`\phi` 节点坐标数组，要求等距升序排列 
        :param     seglen:    名义追踪步长，与xyz的长度量纲保持一致，走时积分使用实际端点距离
        :param        slw:    形状为(nx, ny, nz)的慢度场，若非None则按实际线段长度作中点积分，球坐标使用三维弦长，否则从走时场插值
        :param     segfac:    t < segfac*seglen/v，当射线追踪到在源点附近时，射线直接连接源点
        :param   sphcoord:    是否使用球坐标
        :param    maxdots:    射线最大点数
        :param return_status:    是否在返回值末尾附加追踪状态，0为正常返回，-1为回退后走时仍无法下降或梯度无效

        :return:  (接收点走时，形状为(ndots, 3)的射线坐标)，return_status=True时另返回状态码

        .. warning::  追踪失败时打印警告并立即返回，走时为nan，射线仅包含失败前的有效路径，不追加源点
                      很可能是强非均匀介质导致走时场非常崎岖
    '''

    if isinstance(slw, np.ndarray):
        check_slowness(xarr, yarr, zarr, slw)

    sx, sy, sz = np.array(srcloc).astype(c_interfaces.REAL)
    rx, ry, rz = np.array(rcvloc).astype(c_interfaces.REAL)

    # 检查点的范围
    if sx < xarr[0] or sx > xarr[-1] or \
       sy < yarr[0] or sy > yarr[-1] or \
       sz < zarr[0] or sz > zarr[-1]:
        raise ValueError(f"Source ({str(srcloc)}) is out of bound.")
    if rx < xarr[0] or rx > xarr[-1] or \
       ry < yarr[0] or ry > yarr[-1] or \
       rz < zarr[0] or rz > zarr[-1]:
        raise ValueError(f"Receiver ({str(rcvloc)}) is out of bound.")
    
    if sx == xarr[0] or sx == xarr[-1] or \
       sy == yarr[0] or sy == yarr[-1] or \
       sz == zarr[0] or sz == zarr[-1]:
        myLogger.warning(f"Source ({str(srcloc)}) is on the boundary.")

    if rx == xarr[0] or rx == xarr[-1] or \
       ry == yarr[0] or ry == yarr[-1] or \
       rz == zarr[0] or rz == zarr[-1]:
        myLogger.warning(f"Receiver ({str(rcvloc)}) is on the boundary.")


    TT_ravel = TT.ravel().astype(c_interfaces.REAL)
    c_TT = npct.as_ctypes(TT_ravel)
    c_slw = None 
    if slw is not None:
        slw_ravel = slw.ravel().astype(c_interfaces.REAL)
        c_slw = npct.as_ctypes(slw_ravel)

    c_xarr = npct.as_ctypes(xarr.astype(c_interfaces.REAL))
    c_yarr = npct.as_ctypes(yarr.astype(c_interfaces.REAL))
    c_zarr = npct.as_ctypes(zarr.astype(c_interfaces.REAL))

    rays = np.empty((maxdots*3,), dtype=c_interfaces.REAL)
    c_rays = npct.as_ctypes(rays)
    c_ndots = c_size_t(maxdots)
    c_stat = c_int(0)

    travt = c_interfaces.C_FMM_raytracing(
        c_xarr, len(xarr),
        c_yarr, len(yarr),
        c_zarr, len(zarr),
        sx, sy, sz,
        rx, ry, rz, float(seglen), int(segfac),
        c_slw, c_TT, sphcoord, 
        c_rays, byref(c_ndots), byref(c_stat)
    )

    # 对射线结果做检查
    if c_ndots.value >= maxdots:
        myLogger.warning(f"The number of dots exceed {maxdots}, and has been truncated. "
                          "You may need to set larger seglen or set more maxdots.")

    traced_rays = rays.reshape((-1,3))[:c_ndots.value, ]
    if c_stat.value != 0:
        # 释放未使用的大缓冲区，仅保留失败前的有效路径
        traced_rays = traced_rays.copy()
    if return_status:
        return travt, traced_rays, c_stat.value
    return travt, traced_rays



def get_traveltime(
    TT:np.ndarray, rcvloc:list,
    xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray):
    r'''
        基于线性插值，从走时场中获取任一点的走时

        :param         TT:    走时场
        :param     rcvloc:    接收点坐标，直角坐标系 :math:`(x,y,z)` 或球坐标系 :math:`(r,\theta,\phi)` 
        :param       xarr:    :math:`x` 或 :math:`r` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`y` 或 :math:`\theta` 节点坐标数组，要求等距升序排列 
        :param       yarr:    :math:`z` 或 :math:`\phi` 节点坐标数组，要求等距升序排列 

        :return:     接收点走时
    
    '''

    return float(interpolate.interpn((xarr, yarr, zarr), TT, np.array(rcvloc)))


def check_xyz_arr(
    xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray, sphcoord:bool):
    r'''
        检查三个维度的数组是否符合基本要求
    '''

    # 检查类型
    if not isinstance(xarr, np.ndarray):
        raise ValueError("xarr should be an instance of numpy.ndarray.")
    if not isinstance(yarr, np.ndarray):
        raise ValueError("yarr should be an instance of numpy.ndarray.")
    if not isinstance(zarr, np.ndarray):
        raise ValueError("zarr should be an instance of numpy.ndarray.")

    # 检查维数
    if len(xarr)==0:
        raise ValueError("xarr is empty.")
    if len(yarr)==0:
        raise ValueError("yarr is empty.")
    if len(zarr)==0:
        raise ValueError("zarr is empty.")

    # 检查是否升序排列
    if not np.all(xarr[1:] >= xarr[:-1]):
        raise ValueError("xarr should be in ascending order.")
    if not np.all(yarr[1:] >= yarr[:-1]):
        raise ValueError("yarr should be in ascending order.")
    if not np.all(zarr[1:] >= zarr[:-1]):
        raise ValueError("zarr should be in ascending order.")
    
    # 检查特殊点 
    # if(sphcoord):
    #     if np.any(xarr < 0.0):
    #         raise ValueError("negative values in radius are not allowed.")
        
    #     if np.any(xarr == 0.0):
    #         print("WARNING! 0.0 in radius array, a slight offset (1e-5) is added.")
    #         xarr[...] += 1e-5

    #     if np.any(yarr < 0.0) or np.any(yarr > np.pi):
    #         raise ValueError(f"Theta array is out of bound.")



def check_slowness(xarr:np.ndarray, yarr:np.ndarray, zarr:np.ndarray, slw:np.ndarray):
    r'''
        对慢度数组进行检查
    '''
    if not isinstance(slw, np.ndarray):
        raise ValueError("slw should be an instance of numpy.ndarray.")

    if np.any(slw <= 0.0):
        raise ValueError("Slowness should be positive.")
    
    shapexyz = (len(xarr), len(yarr), len(zarr))
    if slw.shape != shapexyz:
        raise ValueError(f"Shape of slowness should be {shapexyz}, but {slw.shape}.")


def travel_time_source_adjoint(
    srcloc: list,
    xarr: np.ndarray, yarr: np.ndarray, zarr: np.ndarray, slw: np.ndarray,
    rcvlocs: np.ndarray, observed_tt: np.ndarray,
    maxodr: int = 2, sphcoord: bool = False,
    weights: np.ndarray = None, printbar: bool = False, earlystopping: bool = False):
    r'''
        使用 FMM 计算走时场及加权走时平方误差对慢度的梯度

        误差函数为 J = 0.5 * sum(weights * (predicted_tt - observed_tt)**2)

        :param        srcloc:    源点三个坐标，球坐标为半径、余纬和经度，角度单位为弧度
        :param          xarr:    维度1坐标数组，等距升序，允许单节点
        :param          yarr:    维度2坐标数组，等距升序，允许单节点
        :param          zarr:    维度3坐标数组，等距升序，允许单节点
        :param           slw:    形状为(nx, ny, nz)的慢度场
        :param       rcvlocs:    形状为(nrec, 3)的接收点坐标
        :param   observed_tt:    形状为(nrec,)的观测走时
        :param        maxodr:    最大差分阶数，取1、2或3
        :param      sphcoord:    是否使用球坐标系
        :param       weights:    非负观测权重，默认全部为1
        :param      printbar:    是否报告正演范围、定值节点数及伴随耗时，在终端中同时显示传播进度
        :param earlystopping:    是否在所有接收点的插值节点定值后停止正向传播，默认为 False
                                  没有接收点时始终计算完整走时场
        :return:    (走时场, 慢度梯度)，形状均与 slw 相同，未定值节点的走时为 NaN
    '''
    axes = [np.ascontiguousarray(axis, dtype=np.float64) for axis in (xarr, yarr, zarr)]
    for name, axis in zip(('xarr', 'yarr', 'zarr'), axes):
        if axis.ndim != 1 or axis.size == 0 or not np.all(np.isfinite(axis)):
            raise ValueError(f"{name} must be a nonempty finite one-dimensional array.")
        if axis.size > 1:
            spacing = np.diff(axis)
            if np.any(spacing <= 0.0) or not np.allclose(spacing, spacing[0], rtol=1e-8, atol=1e-12):
                raise ValueError(f"{name} must be strictly increasing and uniformly spaced.")

    slow = np.ascontiguousarray(slw, dtype=np.float64)
    if slow.shape != tuple(axis.size for axis in axes) or not np.all(np.isfinite(slow)) or np.any(slow <= 0.0):
        raise ValueError("slw must match the grid shape and contain only finite positive values.")
    source = np.asarray(srcloc, dtype=np.float64)
    receivers = np.ascontiguousarray(rcvlocs, dtype=np.float64)
    observed = np.ascontiguousarray(observed_tt, dtype=np.float64)
    if source.shape != (3,) or not np.all(np.isfinite(source)):
        raise ValueError("srcloc must contain three finite coordinates.")
    if receivers.ndim != 2 or receivers.shape[1] != 3 or not np.all(np.isfinite(receivers)):
        raise ValueError("rcvlocs must have shape (nrec, 3) and contain finite coordinates.")
    if observed.shape != (receivers.shape[0],) or not np.all(np.isfinite(observed)):
        raise ValueError("observed_tt must have shape (nrec,) and contain finite values.")
    for dim, axis in enumerate(axes):
        if source[dim] < axis[0] or source[dim] > axis[-1]:
            raise ValueError("Source coordinates are outside the grid.")
        if np.any(receivers[:, dim] < axis[0]) or np.any(receivers[:, dim] > axis[-1]):
            raise ValueError("Receiver coordinates are outside the grid.")
    if maxodr not in (1, 2, 3):
        raise ValueError("maxodr must be 1, 2 or 3.")
    if sphcoord and (np.any(axes[0] <= 0.0) or np.any(axes[1] <= 0.0) or np.any(axes[1] >= np.pi)):
        raise ValueError("Spherical grids require positive radii and colatitudes strictly between 0 and pi.")

    if weights is None:
        obs_weights = np.ones(observed.shape, dtype=np.float64)
    else:
        obs_weights = np.ascontiguousarray(weights, dtype=np.float64)
        if obs_weights.shape != observed.shape or not np.all(np.isfinite(obs_weights)) or np.any(obs_weights < 0.0):
            raise ValueError("weights must have shape (nrec,) and contain finite nonnegative values.")

    traveltime = np.empty_like(slow)
    adjoint = np.empty_like(slow)
    pointer = lambda array: array.ctypes.data_as(c_interfaces.PREAL)
    status = c_interfaces.C_FastMarching_adjoint(
        pointer(axes[0]), axes[0].size,
        pointer(axes[1]), axes[1].size,
        pointer(axes[2]), axes[2].size,
        *source, int(maxodr), pointer(slow),
        pointer(receivers), pointer(observed), pointer(obs_weights), observed.size,
        pointer(traveltime), pointer(adjoint), bool(sphcoord), bool(printbar), bool(earlystopping))
    if status < 0:
        raise RuntimeError("Receiver interpolation nodes were not reached by the recorded wavefront.")
    if status == 1:
        warnings.warn("The analytical source region touches the grid boundary; using the source nodes inside the domain.",
                      RuntimeWarning, stacklevel=2)
    return traveltime, adjoint
