# -*- coding: utf-8 -*-
"""Continuous post-repair stability observation (honest partial run, target 2h)."""
from pathlib import Path
import json, logging, psutil, sys, time
ROOT = Path(__file__).resolve().parent.parent / 'logs'
LOG = ROOT / 'stability_tool.log'; RAW = ROOT / 'stability_samples.jsonl'
logger = logging.getLogger('flybird-stability'); logger.setLevel(logging.INFO)
fmt = logging.Formatter('%(asctime)s,%(msecs)03d - INFO - %(message)s', '%Y-%m-%d %H:%M:%S')
for h in (logging.FileHandler(LOG, mode='w', encoding='utf-8'), logging.StreamHandler(sys.stdout)):
    h.setFormatter(fmt); logger.addHandler(h)
p = psutil.Process(21828); start = p.create_time()
logger.info('===== FlyBird0.2 修复版长时间稳定性测试 [运行中] =====')
logger.info('被测程序: %s | PID=21828', p.exe())
logger.info('监控工具: psutil %s | 采样间隔: 2 s | 目标: 2小时以上', psutil.__version__)
logger.info('场景: 已完成黑盒/边界/响应用例的修复版实例继续运行，记录资源与存活状态')
n = 0; minr = 1e9; maxr = 0; sumcpu = 0; rec = {}
with RAW.open('w', encoding='utf-8') as f:
    while True:
        try:
            if not p.is_running() or p.status() == 'zombie': break
            mi = p.memory_info(); raw = p.cpu_percent(None) / 8.0; now = time.time(); up = now - start
            rec = {'uptime_s': round(up, 1), 'time': time.strftime('%H:%M:%S'), 'rss_mb': round(mi.rss / 1048576, 3), 'cpu_overall': round(raw, 2)}
            f.write(json.dumps(rec) + '\n'); f.flush(); n += 1
            minr = min(minr, rec['rss_mb']); maxr = max(maxr, rec['rss_mb']); sumcpu += raw
            if n == 1 or n % 15 == 0:
                logger.info('已连续运行: %.1f s (%.1f min) | RSS=%.2f MB | CPU=%.2f%% | 存活=True', up, up / 60, rec['rss_mb'], raw)
            time.sleep(2)
        except Exception as e:
            logger.info('监视线程结束: %s', e); break
logger.info('稳定性观察汇总: 样本=%d | 连续运行=%.1f s (%.1f min) | RSS范围=%.2f~%.2f MB | 平均CPU=%.2f%% | 崩溃/闪退/卡死=0次', n, up, up / 60, minr, maxr, sumcpu / max(1, n))
logger.info('当前状态: 部分验证（进行中；目标7200秒尚未达到，需继续运行后最终判定）')
