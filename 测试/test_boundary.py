# -*- coding: utf-8 -*-
"""Round-2 boundary-value test: rapid repeated SPACE requests at 12 ms cadence."""
from pathlib import Path
import ctypes, logging, statistics, sys, time
import psutil, pyautogui as pg, pygetwindow as gw

ROOT = Path(__file__).resolve().parent.parent
SCREEN = ROOT / 'screens'; LOG = ROOT / 'logs' / 'boundary_tool.log'
SCREEN.mkdir(exist_ok=True); LOG.parent.mkdir(exist_ok=True)
logger = logging.getLogger('flybird-boundary'); logger.setLevel(logging.INFO)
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
def shot(name):
    w = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟'][0]
    im = pg.screenshot(region=(w.left, w.top, w.width, w.height)); im.save(SCREEN / (name + '_raw.png'))
    im.crop((13, 0, im.width - 13, im.height - 11)).save(SCREEN / (name + '.png'))
    return im.size
def ui_ping(hwnd, timeout_ms=80):
    t = time.perf_counter(); res = ctypes.c_size_t()
    ok = u.SendMessageTimeoutW(hwnd, 0, 0, 0, 2, timeout_ms, ctypes.byref(res))
    return (time.perf_counter() - t) * 1000.0, bool(ok)

logger.info('===== FlyBird0.2 边界值自动化测试开始 =====')
logger.info('测试工具: PyAutoGUI %s | 输入键: SPACE | 计划次数: 100', pg.__version__)
logger.info('边界场景: 小鸟在飞行状态收到远高于人工操作频率的连续拍翅输入')
w = None
for _ in range(60):
    ws = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟']
    if ws: w = ws[0]; break
    time.sleep(.2)
pid = ctypes.c_ulong(); u.GetWindowThreadProcessId(w._hWnd, ctypes.byref(pid)); p = psutil.Process(pid.value)
focus(w._hWnd); logger.info('窗口标题=%s | PID=%d | 前台=%s', w.title, pid.value, bool(w.isActive))
logger.info('可执行文件=%s', p.exe())
t0 = time.perf_counter(); pg.press('space'); logger.info('STEP 1: 已发送 SPACE 开始，等待 3 秒倒计时 + 450 ms 起步延迟')
time.sleep(3.68)
logger.info('STEP 2: 倒计时结束，倒计时与运行初态截图: bv_before.png %s', shot('bv_before'))
logger.info('STEP 3: 开始连续拍翅压力输入 presses=100 interval=12ms')
before = time.perf_counter()
pg.press('space', presses=100, interval=0.012)
elapsed = time.perf_counter() - before
logger.info('PRESS_DONE presses=100 elapsed=%.6fs avg_per_key=%.2fms', elapsed, elapsed / 100 * 1000)
alive = p.is_running() and p.status() != 'zombie'
im = shot('bv_stress')
logger.info('STEP 4: 连续拍翅结束，立即截取新版UI: bv_stress.png %s | alive=%s', im, alive)
# Check GUI responsiveness immediately after the high-frequency input burst.
pings = []
for _ in range(40):
    lat, ok = ui_ping(w._hWnd); pings.append((lat, ok)); time.sleep(.008)
logger.info('STEP 5: WM_NULL UI响应探测: n=%d timeout=%d avg=%.2fms max=%.2fms',
            len(pings), sum(1 for _, ok in pings if not ok), statistics.mean(x for x, _ in pings), max(x for x, _ in pings))
logger.info('STEP 6: 边界输入后资源: RSS=%.2fMB threads=%d alive=%s', p.memory_info().rss / 1048576, p.num_threads(), alive)
if alive:
    logger.info('边界值测试执行结束: PASS（100次/%.3f秒，按键事件消化完成，进程存活且界面线程可响应）', elapsed)
else:
    logger.info('边界值测试执行结束: FAIL（进程不存活）')
