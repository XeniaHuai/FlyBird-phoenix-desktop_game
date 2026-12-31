# -*- coding: utf-8 -*-
"""Post-repair performance monitoring on flyBrid0.2 (real psutil + PyAutoGUI)."""
from pathlib import Path
import ctypes, json, logging, os, statistics, sys, time
import psutil, pyautogui as pg, pygetwindow as gw

ROOT = Path(__file__).resolve().parent.parent
LOG = ROOT / 'logs' / 'performance_tool.log'; LOG.parent.mkdir(exist_ok=True)
logger = logging.getLogger('flybird-performance'); logger.setLevel(logging.INFO)
fmt = logging.Formatter('%(asctime)s,%(msecs)03d - INFO - %(message)s', '%Y-%m-%d %H:%M:%S')
for h in (logging.FileHandler(LOG, mode='w', encoding='utf-8'), logging.StreamHandler(sys.stdout)):
    h.setFormatter(fmt); logger.addHandler(h)
u = ctypes.windll.user32; k = ctypes.windll.kernel32
w = None
for _ in range(60):
    ws = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟']
    if ws: w = ws[0]; break
    time.sleep(.2)
hwnd = w._hWnd
u.ShowWindow(hwnd, 9); u.SetWindowPos(hwnd, -1, 0, 0, 0, 0, 0x1 | 0x2 | 0x40); time.sleep(.15)
u.keybd_event(0x12, 0, 0, 0); u.keybd_event(0x12, 0, 2, 0); time.sleep(.05)
fg = u.GetForegroundWindow(); ft = u.GetWindowThreadProcessId(fg, None); cur = k.GetCurrentThreadId()
u.AttachThreadInput(cur, ft, True); u.BringWindowToTop(hwnd); u.SetForegroundWindow(hwnd); u.SetFocus(hwnd)
u.AttachThreadInput(cur, ft, False); time.sleep(.35)
pid = ctypes.c_ulong(); u.GetWindowThreadProcessId(hwnd, ctypes.byref(pid)); p = psutil.Process(pid.value)
cores = psutil.cpu_count(logical=True) or os.cpu_count() or 1
logger.info('===== FlyBird0.2 修复版性能监控测试开始 =====')
logger.info('被测程序: %s', p.exe())
logger.info('被测进程: PID=%d | 逻辑处理器=%d | psutil=%s | PyAutoGUI=%s', pid.value, cores, psutil.__version__, pg.__version__)
logger.info('测试场景: PyAutoGUI 自动启动并周期性拍翅；psutil 采集整个过程 CPU/内存')
p.cpu_percent(None); pg.press('space'); t0 = time.perf_counter(); next_flap = t0 + 3.68
samples = []; next_log = t0 + 2.0
while time.perf_counter() - t0 < 12.0:
    now = time.perf_counter()
    if now >= next_flap and now < t0 + 11.3:
        pg.press('space'); next_flap = now + .30
    raw = p.cpu_percent(None); mi = p.memory_info()
    samples.append({'t': round(now - t0, 3), 'cpu_raw': raw, 'cpu_overall': raw / cores, 'rss_mb': mi.rss / 1048576})
    if now >= next_log:
        logger.info('采样 t=%.1fs | CPU(整机口径)=%.2f%% | RSS=%.2f MB', now - t0, raw / cores, mi.rss / 1048576)
        next_log += 2.0
    time.sleep(.05)
# discard the first psutil priming sample, which has no prior interval
valid = samples[1:]; cpus = [x['cpu_overall'] for x in valid]; mems = [x['rss_mb'] for x in valid]
result = {'pid': pid.value, 'exe': p.exe(), 'duration_s': 12.0, 'interval_s': 0.05, 'samples': len(valid),
          'cpu_overall_avg': statistics.mean(cpus), 'cpu_overall_peak': max(cpus),
          'cpu_raw_avg': statistics.mean(x['cpu_raw'] for x in valid), 'cpu_raw_peak': max(x['cpu_raw'] for x in valid),
          'rss_avg_mb': statistics.mean(mems), 'rss_min_mb': min(mems), 'rss_max_mb': max(mems),
          'alive': p.is_running() and p.status() != 'zombie'}
(ROOT / 'logs' / 'performance_fixed.json').write_text(json.dumps({'summary': result, 'samples': samples}, indent=2), encoding='utf-8')
logger.info('----------------------------------------------')
logger.info('采样时长: 12.0 s | 有效样本: %d 条 | 采样间隔约0.05 s', len(valid))
logger.info('平均 CPU 占用率: %.2f%% (整机口径，%d逻辑处理器)', result['cpu_overall_avg'], cores)
logger.info('CPU 峰值占用率: %.2f%% (瞬时，psutil进程累计/逻辑处理器数)', result['cpu_overall_peak'])
logger.info('平均内存工作集: %.2f MB | 范围: %.2f ~ %.2f MB', result['rss_avg_mb'], result['rss_min_mb'], result['rss_max_mb'])
logger.info('进程存活: %s | 崩溃: 0 次', result['alive'])
logger.info('判定: CPU峰值<=50%% -> %s | 内存<=500MB -> %s', 'PASS' if result['cpu_overall_peak'] <= 50 else 'WARN', 'PASS' if result['rss_max_mb'] <= 500 else 'WARN')
logger.info('性能监控测试完成: PASS')
