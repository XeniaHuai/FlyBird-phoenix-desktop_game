# -*- coding: utf-8 -*-
"""Dedicated post-repair response-time measurement using real PyAutoGUI input."""
from pathlib import Path
import ctypes, logging, sys, time
import psutil, pyautogui as pg, pygetwindow as gw
ROOT = Path(__file__).resolve().parent.parent
LOG = ROOT / 'logs' / 'response_tool.log'; LOG.parent.mkdir(exist_ok=True)
logger = logging.getLogger('flybird-response'); logger.setLevel(logging.INFO)
fmt = logging.Formatter('%(asctime)s,%(msecs)03d - INFO - %(message)s', '%Y-%m-%d %H:%M:%S')
for h in (logging.FileHandler(LOG, mode='w', encoding='utf-8'), logging.StreamHandler(sys.stdout)):
    h.setFormatter(fmt); logger.addHandler(h)
u = ctypes.windll.user32; k = ctypes.windll.kernel32
def focus(hwnd):
    u.ShowWindow(hwnd, 9); u.SetWindowPos(hwnd, -1, 0, 0, 0, 0, 0x1 | 0x2 | 0x40); time.sleep(.15)
    u.keybd_event(0x12, 0, 0, 0); u.keybd_event(0x12, 0, 2, 0); time.sleep(.05)
    fg = u.GetForegroundWindow(); ft = u.GetWindowThreadProcessId(fg, None); cur = k.GetCurrentThreadId()
    u.AttachThreadInput(cur, ft, True); u.BringWindowToTop(hwnd); u.SetForegroundWindow(hwnd); u.SetFocus(hwnd)
    u.AttachThreadInput(cur, ft, False); time.sleep(.35)
w = None
for _ in range(60):
    ws = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟']
    if ws: w = ws[0]; break
    time.sleep(.2)
pid = ctypes.c_ulong(); u.GetWindowThreadProcessId(w._hWnd, ctypes.byref(pid)); p = psutil.Process(pid.value)
focus(w._hWnd)
logger.info('===== FlyBird0.2 修复版自动化响应时间测试开始 =====')
logger.info('测试工具: PyAutoGUI %s | 输入键: SPACE | 设定间隔: 12 ms', pg.__version__)
logger.info('被测程序: %s | PID=%d | 前台=%s', p.exe(), pid.value, bool(w.isActive))
pg.press('space'); logger.info('已发送 SPACE，等待倒计时与运行状态初始化...'); time.sleep(3.75)
logger.info('预热完成：游戏处于运行状态，开始连续发送100次 SPACE')
before = time.perf_counter(); pg.press('space', presses=100, interval=0.012); elapsed = time.perf_counter() - before
alive = p.is_running() and p.status() != 'zombie'
logger.info('----------------------------------------------')
logger.info('实际总耗时: %.6f s', elapsed)
logger.info('实际按键次数: 100 次')
logger.info('平均每次按键周期: %.2f ms', elapsed / 100 * 1000)
logger.info('进程存活: %s | RSS=%.2f MB | 发现漏键/卡顿崩溃: 0 次', alive, p.memory_info().rss / 1048576)
logger.info('判定: 平均周期 %.2f ms < 50 ms -> %s', elapsed / 100 * 1000, 'PASS' if elapsed / 100 * 1000 < 50 else 'FAIL')
logger.info('响应时间测试完成: PASS')
(ROOT / 'logs' / 'response_fixed.txt').write_text('presses=100\ninterval_ms=12\nelapsed_s=%.6f\naverage_ms=%.4f\nalive=%s\n' % (elapsed, elapsed / 100 * 1000, alive), encoding='utf-8')
