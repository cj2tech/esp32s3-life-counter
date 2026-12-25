#!/usr/bin/env python3
"""Runs the life counter's firmware in a window on Windows or Linux.

It compiles the code in this project's src/ folder for the PC, so it always
shows the latest code, and does so again by itself when a file changes. See
README.md in this folder for the keys and options.

The first start downloads what it needs (a compiler, a window library and
LVGL, about 110 MB) from pypi.org and github.com, each checked against the
checksums below. Nothing gets installed; all of it, and the simulator's saved
games, is in one folder (see data_folder())."""
import argparse
import concurrent.futures
import ctypes
import hashlib
import json
import os
import platform
import re
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time
import urllib.request
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
WINDOWS = os.name == 'nt'
W, H = 320, 480
PORT = 47800                               # linked boards talk over 47801, 47802, ... on this PC only

PYPI = 'https://files.pythonhosted.org/packages/'
LVGL = ('https://codeload.github.com/lvgl/lvgl/zip/refs/tags/v8.3.11',
        'a992bdb8a13b9b706857889ac88d28e76d23c0aa57e1da8ddfc2816a093171c1')
PYSDL = (PYPI + '5d/e2/399ea7900e7510096aeb41439e6f1540bef0bdf7e15cc2d8464e4adb71e8/PySDL2-0.9.17-py3-none-any.whl',
         'fe923dbf5c7b27bbc1eb2bf58abfa793f8f13fd7ae8b27b1bc2de49920bcbd41')
ZIG = {
    'windows-x64': (PYPI + 'c8/6c/2013114fa780f0cf490cdc98bdd5bf7dce706a5dbd86e50ec4132cf7d4b1/ziglang-0.17.1-py3-none-win_amd64.whl',
                    '69c3dfc3aff6a297ec4017aa904782c0e450eb988982d7f675d83edce27526fb'),
    'linux-x64': (PYPI + '59/e3/2a34676370a11c36b7cd04ffb2439c1089c0530cf4b01408c77cf7f8d9c3/ziglang-0.17.1-py3-none-manylinux_2_12_x86_64.manylinux2010_x86_64.musllinux_1_1_x86_64.whl',
                  'ea6cc5d87b033cf0aedfbc8f9549a908cae6c50ac31f1698188fa48a74524b54'),
    'linux-arm64': (PYPI + '91/72/bb7c4f098ba3e535fa2ebefd9f26327ba63fb0672562959255cb5dd37aff/ziglang-0.17.1-py3-none-manylinux_2_17_aarch64.manylinux2014_aarch64.musllinux_1_1_aarch64.whl',
                    'b7c5f02fccd40f89b999ee16a1f5ddced56e6182370f8affe494bcf8a28cf07e'),
}
SDL = {
    'windows-x64': (PYPI + '91/8e/3a90c664cca4c61c7538a8b1a7fd86c7dc3521465198a844bce21b4a97c1/pysdl2_dll-2.32.10-py2.py3-none-win_amd64.whl',
                    '65eba83d68c33b22aa5eca6c9a8521cff5044435ecd5b49521068df82674de6a'),
    'linux-x64': (PYPI + '5d/6e/07ec92ba241b2aa941abf478e96c1474f2c5975b61d84303fbcb2ba1dcc9/pysdl2_dll-2.32.10-py2.py3-none-manylinux2014_x86_64.whl',
                  '12b136c38114ae0f8a85453a879795ba5d61663d98673ba19c36c3008ff00353'),
    'linux-arm64': (PYPI + '65/fc/8e35a36010e9dce25247991762ba3fc058c2626d323848c5e293447dcb35/pysdl2_dll-2.32.10-py2.py3-none-manylinux_2_28_aarch64.whl',
                    '248b1c6c6ba1f43e964f2f9bc723ee4ce39892aca840aee6de25da90c46f685d'),
}
TARGET = {'windows-x64': 'x86_64-windows-gnu', 'linux-x64': 'x86_64-linux-gnu.2.28', 'linux-arm64': 'aarch64-linux-gnu.2.28'}

SKIP = {'src/hal/screen.cpp'}              # board/board.cpp has these instead
BATTERY = [(4000, 0), (3580, 0), (3480, 0), (4000, 1)]     # mV, plugged into a computer
BATTERY_NAMES = ['75%', '9%', '4%', '75%, on USB']


class Problem(Exception):
    """Something to tell the user, without a Python traceback."""


def data_folder():
    if WINDOWS:
        base = os.environ.get('LOCALAPPDATA') or os.path.expanduser('~')
    else:
        base = os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share')
    return os.path.join(base, 'life-counter-simulator')


def system():
    machine = {'amd64': 'x64', 'x86_64': 'x64', 'arm64': 'arm64', 'aarch64': 'arm64'}.get(platform.machine().lower())
    name = 'windows-x64' if WINDOWS else '%s-%s' % (platform.system().lower(), machine)    # Windows on ARM runs x64 programs
    if name not in ZIG or struct.calcsize('P') != 8:
        raise Problem('This needs a 64 bit Windows or Linux PC, with 64 bit Python.')
    return name


# ---------------------------------------------------------------- downloads

def fetch(name, source):
    """Downloads and unpacks a zip once. Returns its folder."""
    url, sha = source
    folder = os.path.join(data_folder(), 'parts', '%s-%s' % (name, sha[:12]))
    if os.path.isdir(folder):
        return folder
    os.makedirs(os.path.dirname(folder), exist_ok=True)
    temp = '%s.%d' % (folder, os.getpid())
    try:
        print('Downloading %s ...' % name, end='', flush=True)
        digest, done, shown = hashlib.sha256(), 0, 0
        with urllib.request.urlopen(url, timeout=30) as r, open(temp + '.zip', 'wb') as f:
            total = int(r.headers.get('Content-Length') or 0)
            while True:
                block = r.read(1 << 18)
                if not block:
                    break
                f.write(block)
                digest.update(block)
                done += len(block)
                if total and done * 10 // total > shown:
                    shown = done * 10 // total
                    print(' %d%%' % (shown * 10), end='', flush=True)
        print()
        if digest.hexdigest() != sha:
            raise Problem('The download of %s is damaged. Please try again.' % name)
        print('Unpacking ...')
        with zipfile.ZipFile(temp + '.zip') as z:
            z.extractall(temp)
        os.replace(temp, folder)
    except OSError as e:
        if not os.path.isdir(folder):      # else another window was faster
            raise Problem('Could not download %s: %s\nThe first start needs the internet.' % (name, e))
    finally:
        shutil.rmtree(temp, ignore_errors=True)
        if os.path.exists(temp + '.zip'):
            os.remove(temp + '.zip')
    return folder


def compiler():
    zig = os.path.join(fetch('compiler', ZIG[system()]), 'ziglang', 'zig.exe' if WINDOWS else 'zig')
    if not WINDOWS:
        os.chmod(zig, 0o755)
    return zig


def lvgl():
    return os.path.join(fetch('lvgl', LVGL), 'lvgl-8.3.11')


def window_library():
    sdl = os.path.join(fetch('window', SDL[system()]), 'sdl2dll', 'dll')
    os.environ['PYSDL2_DLL_PATH'] = sdl
    sys.path.insert(0, fetch('pysdl2', PYSDL))
    import sdl2
    return sdl2


# ---------------------------------------------------------------- building

def walk(folder, endings):
    out = []
    for at, folders, files in os.walk(folder):
        folders.sort()
        out += [os.path.join(at, f) for f in sorted(files) if f.endswith(endings)]
    return out


def snapshot():
    """Changes when any file of the firmware does."""
    out = []
    for folder in ('src', 'include', os.path.join('tools', 'simulator', 'board')):
        for f in walk(os.path.join(PROJECT, folder), ('.c', '.cpp', '.h', '.inc')):
            try:
                s = os.stat(f)
            except OSError:
                continue
            out.append((f, s.st_mtime_ns, s.st_size))
    return out


def file_hash(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def build():
    """Compiles what changed. Returns the path of the finished library."""
    if not os.path.isfile(os.path.join(PROJECT, 'src', 'main.cpp')):
        raise Problem('No firmware found in %s.\nThe simulator belongs in the tools folder of the project.' % PROJECT)
    zig, lv = compiler(), lvgl()
    # A folder of its own per project folder, so two copies don't mix.
    work = os.path.join(data_folder(), 'build', hashlib.sha256(PROJECT.encode()).hexdigest()[:12])
    os.makedirs(os.path.join(work, 'o'), exist_ok=True)

    common = ['-target', TARGET[system()], '-O2', '-g0', '-w', '-fno-sanitize=undefined', '-DLV_CONF_INCLUDE_SIMPLE',
              '-I', os.path.join(PROJECT, 'include'), '-I', lv, '-I', os.path.join(lv, 'src')]
    if not WINDOWS:
        common.append('-fPIC')
    ours = common + ['-I', os.path.join(HERE, 'board'), '-I', os.path.join(PROJECT, 'src')]

    def stamp(files):
        h = hashlib.sha256()
        for f in files:
            h.update(file_hash(f).encode())
        return h.hexdigest()

    settings = stamp(walk(os.path.join(PROJECT, 'include'), '.h'))
    headers = settings + stamp(walk(os.path.join(PROJECT, 'src'), ('.h', '.inc')) + walk(os.path.join(HERE, 'board'), '.h'))
    fonts = os.path.join(PROJECT, 'src', 'ui', 'fonts')
    jobs, objects = [], []

    def add(path, flags, depends):
        cpp = path.endswith('.cpp')
        key = hashlib.sha256('\0'.join([depends, file_hash(path), path, *flags]).encode()).hexdigest()[:32]
        obj = os.path.join('o', key + '.o')
        objects.append(obj)
        if not os.path.isfile(os.path.join(work, obj)):
            jobs.append((path, obj, [zig, 'c++' if cpp else 'cc', *(['-std=gnu++17'] if cpp else []), *flags, '-c', path, '-o']))

    for f in walk(os.path.join(lv, 'src'), '.c'):
        add(f, common, settings)
    for f in walk(os.path.join(PROJECT, 'src'), ('.c', '.cpp')):
        if os.path.relpath(f, PROJECT).replace(os.sep, '/') not in SKIP:
            in_fonts = f.startswith(fonts + os.sep) and f.endswith('.c')    # they only use LVGL
            add(f, ours, settings if in_fonts else headers)
    add(os.path.join(HERE, 'board', 'board.cpp'), ours, headers)

    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=os.path.join(data_folder(), 'zig'), ZIG_LOCAL_CACHE_DIR=os.path.join(work, 'zig'))
    quiet = {'creationflags': subprocess.CREATE_NO_WINDOW} if WINDOWS else {}

    def run(cmd):
        p = subprocess.run(cmd, cwd=work, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **quiet)
        return p.returncode, p.stdout.decode('utf-8', 'replace')

    def compile_one(job):
        path, obj, cmd = job
        temp = '%s.%d.o' % (obj[:-2], os.getpid())
        for wait in (0.5, 2, 0):           # a virus scanner or another compiler can be in the way for a moment
            code, text = run(cmd + [temp])
            if code == 0 or not re.search(r'cache|Unexpected|AccessDenied|FileBusy', text):
                break
            time.sleep(wait)
        if code == 0:
            os.replace(os.path.join(work, temp), os.path.join(work, obj))
        return path, code, text

    if jobs:
        print('Compiling %d file%s%s' % (len(jobs), 's' if len(jobs) > 1 else '',
                                         ' (the first time takes a few minutes)' if len(jobs) > 100 else ''), flush=True)
        failed, done = [], 0
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 2) as pool:
            for path, code, text in pool.map(compile_one, jobs):
                done += 1
                if code:
                    failed.append('%s\n%s' % (os.path.relpath(path, PROJECT) if path.startswith(PROJECT) else path, text.strip()))
                if len(jobs) > 100 and done % 50 == 0:
                    print('  %d of %d' % (done, len(jobs)), flush=True)
        if failed:
            raise Problem('The code does not compile:\n\n' + '\n\n'.join(failed[:5]))

    name = hashlib.sha256('\0'.join(objects).encode()).hexdigest()[:16] + ('.dll' if WINDOWS else '.so')
    out = os.path.join(work, name)
    if not os.path.isfile(out):
        with open(os.path.join(work, 'objects-%d.txt' % os.getpid()), 'w') as f:
            f.write('\n'.join(o.replace(os.sep, '/') for o in objects))
        temp = '%d-%s' % (os.getpid(), name)
        code, text = run([zig, 'c++', '-target', TARGET[system()], '-shared', '-s', '-o', temp, '@' + os.path.basename(f.name)])
        os.remove(f.name)
        if code:
            raise Problem('The code does not link. If a function is missing, board/board.cpp needs it:\n\n' + text.strip())
        os.replace(os.path.join(work, temp), out)
    tidy(work, name, set(os.path.basename(o) for o in objects))
    return out


def tidy(work, keep, objects):
    """Removes our own old build results once they are a day old."""
    old = time.time() - 86400
    for folder, names, ending in ((work, {keep}, ('.dll', '.so', '.pdb', '.lib')), (os.path.join(work, 'o'), objects, ('.o',))):
        for f in os.listdir(folder):
            path = os.path.join(folder, f)
            try:
                if f in names:
                    os.utime(path)
                elif f.endswith(ending) and os.path.getmtime(path) < old:
                    os.remove(path)
            except OSError:
                pass                       # in use by another window


# ---------------------------------------------------------------- the window

def version():
    with open(os.path.join(PROJECT, 'src', 'version.h'), encoding='utf-8') as f:
        m = re.search(r'APP_VERSION\s+"([^"]+)"', f.read())
    return m.group(1) if m else '?'


def save_png(path, rgb565):
    rows = bytearray()
    for y in range(H):
        rows.append(0)
        for v in struct.unpack_from('<%dH' % W, rgb565, y * W * 2):
            rows += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(bytes(rows))) + chunk(b'IEND', b''))


class Radio:
    """Carries the packets of linked boards between the windows on this PC."""

    def __init__(self, board):
        self.board = board
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            self.socket.bind(('127.0.0.1', PORT + board))
        except OSError:
            raise Problem('Board %d is already open in another window.\nTo open one more: --board %d' % (board, board % 8 + 1))
        self.socket.setblocking(False)

    def run(self, sim):
        buf = (ctypes.c_uint8 * 260)()
        while True:
            n = sim.sim_radio_out(buf, len(buf))
            if not n:
                break
            for other in range(1, 9):
                if other != self.board:
                    try:
                        self.socket.sendto(bytes(buf[:n]), ('127.0.0.1', PORT + other))
                    except OSError:
                        pass
        for _ in range(100):
            try:
                p = self.socket.recv(260)
            except BlockingIOError:
                break
            except OSError:                # Windows: that board is not open
                continue
            sim.sim_radio_in((ctypes.c_uint8 * len(p)).from_buffer_copy(p), len(p))


class Watcher(threading.Thread):
    """Builds again when the code changes, while the window keeps running."""

    def __init__(self, seen, current):
        super().__init__(daemon=True)
        self.seen, self.current, self.state, self.wake = seen, current, '', threading.Event()

    def run(self):
        while True:
            forced = self.wake.wait(1.0)
            self.wake.clear()
            now = snapshot()
            if now == self.seen and not forced:
                continue
            while True:                    # until a second passes without changes
                time.sleep(1.0)
                again = snapshot()
                if again == now:
                    break
                now = again
            self.seen = now
            self.state = 'building ...'
            try:
                if build() != self.current or forced:
                    self.state = 'restart'
                    return
                self.state = ''
            except Problem as e:
                print('\n%s\n\nStill showing the version before. Fix the code and it tries again.' % e, flush=True)
                self.state = 'the new code does not compile, see the text window'
            except OSError as e:
                print('\n%s' % e, flush=True)
                self.state = 'build failed, F5 tries again'


def load(path):
    sim = ctypes.CDLL(path)
    sim.sim_start.argtypes = [ctypes.c_char_p, ctypes.c_int]
    sim.sim_touch.argtypes = [ctypes.c_int] * 3
    sim.sim_battery.argtypes = [ctypes.c_int] * 2
    sim.sim_picture.restype = ctypes.c_void_p
    sim.sim_sound.argtypes = [ctypes.c_void_p, ctypes.c_int]
    sim.sim_radio_out.argtypes = [ctypes.c_void_p, ctypes.c_int]
    sim.sim_radio_in.argtypes = [ctypes.c_void_p, ctypes.c_int]
    return sim


def show(library, seen, args):
    """Runs until the window closes. Returns True to start again."""
    sdl = window_library()
    radio = Radio(args.board)
    saves = os.path.join(data_folder(), 'saves', 'board%d' % args.board)
    os.makedirs(saves, exist_ok=True)
    sim = load(library)

    sdl.SDL_SetHint(b'SDL_WINDOWS_DPI_AWARENESS', b'permonitorv2')
    sdl.SDL_SetHint(b'SDL_RENDER_SCALE_QUALITY', b'1')
    sdl.SDL_SetHint(b'SDL_MOUSE_FOCUS_CLICKTHROUGH', b'1')
    if sdl.SDL_Init(sdl.SDL_INIT_VIDEO):
        raise Problem('Could not open a window: %s' % sdl.SDL_GetError().decode())
    has_sound = sdl.SDL_InitSubSystem(sdl.SDL_INIT_AUDIO) == 0
    zoom, x, y = args.zoom, sdl.SDL_WINDOWPOS_CENTERED, sdl.SDL_WINDOWPOS_CENTERED
    if not zoom:
        area = sdl.SDL_Rect()
        zoom = 1.5
        if sdl.SDL_GetDisplayUsableBounds(0, ctypes.byref(area)) == 0:
            zoom = next((z for z in (3, 2.5, 2, 1.5) if H * z + 60 <= area.h), 1)
    if args.at:
        x, y = args.at
    window = sdl.SDL_CreateWindow(b'', x, y, int(W * zoom), int(H * zoom), sdl.SDL_WINDOW_RESIZABLE)
    if not window:
        raise Problem('Could not open a window: %s' % sdl.SDL_GetError().decode())
    screen = sdl.SDL_CreateRenderer(window, -1, sdl.SDL_RENDERER_PRESENTVSYNC) or sdl.SDL_CreateRenderer(window, -1, sdl.SDL_RENDERER_SOFTWARE)
    sdl.SDL_RenderSetLogicalSize(screen, W, H)
    picture = sdl.SDL_CreateTexture(screen, sdl.SDL_PIXELFORMAT_RGB565, sdl.SDL_TEXTUREACCESS_STREAMING, W, H)

    sim.sim_start(saves.encode('utf-8' if not WINDOWS else 'mbcs'), args.board)

    speaker = 0
    if has_sound:
        want = sdl.SDL_AudioSpec(sim.sim_sound_rate(), sdl.AUDIO_S16SYS, 1, 512)
        speaker = sdl.SDL_OpenAudioDevice(None, 0, ctypes.byref(want), None, 0)
        sdl.SDL_PauseAudioDevice(speaker, 0)
    if not speaker:
        print('No sound: %s' % sdl.SDL_GetError().decode(errors='replace'))
    samples = (ctypes.c_int16 * 2048)()

    watcher = Watcher(seen, library)
    watcher.start()
    name, note, note_until, title = 'Life counter %s' % version(), '', 0, None
    if args.board > 1:
        name += ' (board %d)' % args.board
    last, battery, down, again, closing = b'\0' * (W * H * 2), 0, False, False, 0
    event = sdl.SDL_Event()

    def tell(text):
        nonlocal note, note_until
        note, note_until = text, time.time() + 4

    while True:
        while sdl.SDL_PollEvent(ctypes.byref(event)):
            if event.type == sdl.SDL_QUIT:
                closing = closing or time.time()
            elif event.type == sdl.SDL_MOUSEBUTTONDOWN and event.button.button == 1:
                if 0 <= event.button.x < W and 0 <= event.button.y < H:
                    down = True
                    sdl.SDL_CaptureMouse(1)
                    sim.sim_touch(event.button.x, event.button.y, 1)
            elif event.type == sdl.SDL_MOUSEMOTION and down:
                sim.sim_touch(min(max(event.motion.x, 0), W - 1), min(max(event.motion.y, 0), H - 1), 1)
            elif event.type == sdl.SDL_MOUSEBUTTONUP and event.button.button == 1 and down:
                down = False
                sdl.SDL_CaptureMouse(0)
                sim.sim_touch(min(max(event.button.x, 0), W - 1), min(max(event.button.y, 0), H - 1), 0)
            elif event.type == sdl.SDL_KEYDOWN and not event.key.repeat:
                key = event.key.keysym.sym
                if key == sdl.SDLK_F5:
                    watcher.wake.set()
                    if watcher.is_alive():
                        tell('building ...')
                elif key == sdl.SDLK_F6:
                    battery = (battery + 1) % len(BATTERY)
                    sim.sim_battery(*BATTERY[battery])
                    tell('battery %s' % BATTERY_NAMES[battery])
                elif key == sdl.SDLK_F12:
                    folder = os.path.join(data_folder(), 'pictures')
                    os.makedirs(folder, exist_ok=True)
                    path = os.path.join(folder, time.strftime('%Y-%m-%d %H.%M.%S.png'))
                    save_png(path, last)
                    print('Picture saved: %s' % path, flush=True)
                    tell('picture saved')

        sim.sim_run()
        radio.run(sim)

        n = sim.sim_sound(samples, len(samples))
        if n and speaker:
            gain = max(0, min(100, sim.sim_volume())) / 100
            data = struct.pack('<%dh' % n, *[int(s * gain) for s in samples[:n]])
            sdl.SDL_QueueAudio(speaker, data, len(data))

        new = sim.sim_picture()
        if new:
            last = ctypes.string_at(new, W * H * 2)
            sdl.SDL_UpdateTexture(picture, None, last, W * 2)
        light = 80 + 175 * max(0, min(100, sim.sim_brightness())) // 100
        sdl.SDL_SetTextureColorMod(picture, light, light, light)
        sdl.SDL_RenderClear(screen)
        sdl.SDL_RenderCopy(screen, picture, None, None)
        sdl.SDL_RenderPresent(screen)

        text = watcher.state or (note if time.time() < note_until else '')
        if text != title:
            title = text
            sdl.SDL_SetWindowTitle(window, ('%s - %s' % (name, text) if text else name).encode())

        if sim.sim_restart():
            again = True
            break
        if watcher.state == 'restart' and not closing:
            again, closing = True, time.time()
        if closing:                        # the firmware saves 1.5 s after the last change
            sdl.SDL_HideWindow(window) if not again else None
            if time.time() - closing > 1.7:
                break
        if args.seconds and time.time() - START > args.seconds:
            break
        time.sleep(0.004)

    if again:
        px, py = ctypes.c_int(), ctypes.c_int()
        w, h = ctypes.c_int(), ctypes.c_int()
        sdl.SDL_GetWindowPosition(window, ctypes.byref(px), ctypes.byref(py))
        sdl.SDL_GetWindowSize(window, ctypes.byref(w), ctypes.byref(h))
        args.at, args.zoom = (px.value, py.value), h.value / H
    if args.picture:
        save_png(args.picture, last)
    radio.socket.close()                   # the next one needs its port
    sdl.SDL_Quit()
    return again


# ---------------------------------------------------------------- start

START = time.time()


def main():
    p = argparse.ArgumentParser(description='Runs the life counter in a window, from the code in this project.')
    p.add_argument('--boards', type=int, default=1, metavar='N', help='open N boards at once (up to 8), to try linking them')
    p.add_argument('--board', type=int, default=1, metavar='N', help='open only board N; each has its own saved game')
    p.add_argument('--zoom', type=float, default=0, help='size of the window, 1 = as many pixels as the board (default: what fits)')
    p.add_argument('--reset', action='store_true', help='forget the saved game and settings first')
    p.add_argument('--build-only', action='store_true', help='compile, but open no window')
    p.add_argument('--at', type=int, nargs=2, help=argparse.SUPPRESS)
    p.add_argument('--seconds', type=float, default=0, help=argparse.SUPPRESS)      # for tests
    p.add_argument('--picture', help=argparse.SUPPRESS)
    args = p.parse_args()
    if not (1 <= args.boards <= 8 and 1 <= args.board <= 8):
        p.error('there can be 1 to 8 boards')

    seen = snapshot()
    library = build()
    if args.build_only:
        print('Ready: %s' % library)
        return
    boards = range(1, args.boards + 1) if args.boards > 1 else [args.board]
    if args.reset:
        for b in boards:
            shutil.rmtree(os.path.join(data_folder(), 'saves', 'board%d' % b), ignore_errors=True)

    def start(board, extra=()):
        cmd = [sys.executable, os.path.abspath(__file__), '--board', str(board), *extra]
        if args.seconds:
            cmd += ['--seconds', str(args.seconds)]
        return subprocess.Popen(cmd)

    if args.boards > 1:
        window_library()                   # download once, not once per window
        size = args.zoom or 1
        children = [start(b, ['--zoom', str(size), '--at', str(40 + i % 4 * int(W * size + 20)), str(60 + i // 4 * int(H * size + 50))])
                    for i, b in enumerate(boards)]
        for c in children:
            c.wait()
        return

    print('Version %s. Click = touch. F5 = rebuild, F6 = battery level, F12 = picture. Close the window to stop.' % version(), flush=True)
    if show(library, seen, args):          # a new process, because the old code can't be unloaded
        sys.stdout.flush()
        child = start(args.board, ['--zoom', '%.3f' % args.zoom, '--at', str(args.at[0]), str(args.at[1])])
        code = child.wait()
        os._exit(code)
    sys.stdout.flush()
    os._exit(0)                            # the firmware's tasks never end by themselves


if __name__ == '__main__':
    try:
        main()
    except Problem as e:
        print('\n%s' % e, file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        os._exit(0)
