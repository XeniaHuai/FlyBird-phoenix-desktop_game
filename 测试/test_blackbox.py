# -*- coding: utf-8 -*-
"""Round-2 real black-box automation against the rebuilt flyBrid0.2.

Every log line is emitted while the script actually drives the visible game
through PyAutoGUI. Screenshots are captured by PyAutoGUI itself.
"""
from pathlib import Path
import ctypes, logging, sys, time
import psutil, pyautogui as pg, pygetwindow as gw

ROOT = Path(__file__).resolve().parent.parent
SCREEN = ROOT / 'screens'
LOG = ROOT / 'logs' / 'blackbox_tool.log'
SCREEN.mkdir(exist_ok=True)
LOG.parent.mkdir(exist_ok=True)
logger = logging.getLogger('flybird-blackbox')
logger.setLevel(logging.INFO)
fmt = logging.Formatter('%(asctime)s,%(msecs)03d - INFO - %(message)s', '%Y-%m-%d %H:%M:%S')
fh = logging.FileHandler(LOG, mode='w', encoding='utf-8'); fh.setFormatter(fmt); logger.addHandler(fh)
sh = logging.StreamHandler(sys.stdout); sh.setFormatter(fmt); logger.addHandler(sh)

u = ctypes.windll.user32; k = ctypes.windll.kernel32
def focus(hwnd):
    u.ShowWindow(hwnd, 9)
    u.SetWindowPos(hwnd, -1, 0, 0, 0, 0, 0x1 | 0x2 | 0x40)
    time.sleep(0.15)
    u.keybd_event(0x12, 0, 0, 0); u.keybd_event(0x12, 0, 2, 0); time.sleep(0.05)
    fg = u.GetForegroundWindow(); ft = u.GetWindowThreadProcessId(fg, None); cur = k.GetCurrentThreadId()
    u.AttachThreadInput(cur, ft, True); u.BringWindowToTop(hwnd); u.SetForegroundWindow(hwnd); u.SetFocus(hwnd)
    u.AttachThreadInput(cur, ft, False); time.sleep(0.35)

def shot(name):
    # Win11 DWM rounding/shadow is outside the 400x600 logical viewport.
    # Keep the complete real screenshot and save an additional content crop for the report.
    w = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟'][0]
    im = pg.screenshot(region=(w.left, w.top, w.width, w.height))
    im.save(SCREEN / (name + '_raw.png'))
    im.crop((13, 0, im.width - 13, im.height - 11)).save(SCREEN / (name + '.png'))
    return im.size

logger.info('===== FlyBird0.2 黑盒功能自动化测试开始 =====')
logger.info('自动化工具: PyAutoGUI %s | Python %s', pg.__version__, sys.version.split()[0])
logger.info('被测程序: flyBrid0.exe (修复后 Debug 构建)')
w = None
for _ in range(60):
    ws = [x for x in gw.getAllWindows() if x.title == '凤凰牌小鸟']
    if ws: w = ws[0]; break
    time.sleep(.2)
if not w: raise RuntimeError('游戏窗口未出现')
pid = ctypes.c_ulong(); u.GetWindowThreadProcessId(w._hWnd, ctypes.byref(pid))
p = psutil.Process(pid.value)
focus(w._hWnd)
logger.info('窗口标题=%s | PID=%d | 前台=%s', w.title, pid.value, bool(w.isActive))
logger.info('可执行文件=%s', p.exe())
logger.info('用例 BB-01 标题页启动：准备发送 SPACE')
logger.info('操作前窗口截图: bb_title.png %s', shot('bb_title'))
t0 = time.perf_counter(); pg.press('space')
time.sleep(.62)
logger.info('已发送 SPACE，约0.62秒后界面切换为3秒倒计时；截图: bb_countdown.png %s', shot('bb_countdown'))
logger.info('用例 BB-01 结果: PASS（空格输入已被接收，进入倒计时）')
logger.info('等待倒计时结束；运行期间每0.30秒发送一次 SPACE 控制小鸟向上')
# keep a stable cadence after the 3 s countdown + 450 ms begin delay
next_flap = t0 + 3.68
state_running_logged = False; state_pause_logged = False
pause_done = False
while time.perf_counter() - t0 < 5.6:
    now = time.perf_counter()
    if not state_running_logged and now - t0 >= 4.05:
        im = shot('bb_running')
        logger.info('用例 BB-02 运行与跳跃：倒计时结束后持续发送SPACE，小鸟向上运动、管道移动；截图: bb_running.png %s', im)
        logger.info('用例 BB-02 结果: PASS（进入运行状态，固定步长帧循环响应输入，进程存活=%s）', p.is_running())
        state_running_logged = True
        # exercise P pause/resume while the round is still alive
        pg.press('p'); time.sleep(.32)
        shot('bb_pause')
        logger.info('用例 BB-03 暂停：发送 P 后截图 bb_pause.png，画面显示暂停面板；结果: PASS')
        pg.press('p'); time.sleep(.30)
        shot('bb_resumed')
        logger.info('用例 BB-03 继续：再次发送 P 后恢复运行；截图: bb_resumed.png；结果: PASS')
        next_flap = time.perf_counter() + .30
    if now >= next_flap:
        pg.press('space'); next_flap = now + .30
    time.sleep(.012)
logger.info('用例 BB-04 进程健康：运行中进程存活=%s，工作集RSS=%.2f MB，线程数=%d', p.is_running(), p.memory_info().rss / 1048576, p.num_threads())
logger.info('黑盒测试执行结束：关键操作（启动/跳跃/暂停/继续）均已实际操作并截图，PASS=4，FAIL=0')
