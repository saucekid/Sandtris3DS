"""Plays two consoles against each other in two emulators of their own: duo.py [--relay | --room] outdir "script a" "script b" [seconds]

Each script is as for tools/try.sh; its shots land in outdir as a-name.png and b-name.png. The emulators are copies with
their own SD cards under build/duo, so your own Azahar is left alone. --relay starts server/relay.py for them; --room
joins both to an emulated wireless room (azahar-room.exe), which takes them about ten seconds.
"""
import glob
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
AZAHAR = os.environ.get('AZAHAR') or os.path.expandvars(r'%LOCALAPPDATA%\Programs\Azahar\azahar-windows-msvc-2127.1.1')


def home(k):
    d = f'{ROOT}/build/duo/{k}'
    if not os.path.exists(d + '/azahar.exe'):
        shutil.copytree(AZAHAR, d)
        os.makedirs(d + '/user/config')
        shutil.copy(os.path.expandvars(r'%APPDATA%\Azahar\config\qt-config.ini'), d + '/user/config/')
    sd = d + '/user/sdmc/sandtris'
    os.makedirs(sd + '/shots', exist_ok=True)
    for f in os.listdir(sd + '/shots'):
        os.remove(f'{sd}/shots/{f}')
    for f in ('done.txt', 'log.txt', 'test.txt'):
        if os.path.exists(f'{sd}/{f}'):
            os.remove(f'{sd}/{f}')
    if k == 'b':                                          # two in one room may not have the same name
        for f in glob.glob(d + '/user/nand/**/config', recursive=True):
            c = open(f, 'rb').read()
            n = c.replace('AZAHAR'.encode('utf-16le'), 'SECOND'.encode('utf-16le'))
            if n != c:
                open(f, 'wb').write(n)
    return d, sd


def main():
    a = sys.argv[1:]
    relay = '--relay' in a
    if relay:
        a.remove('--relay')
    room = '--room' in a
    if room:
        a.remove('--room')
    out, scripts, limit = a[0], a[1:3], float(a[3]) if len(a) > 3 else 60
    started = []
    quiet = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        if relay:
            log = open(ROOT + '/build/duo-relay.log', 'w')
            started.append(subprocess.Popen([sys.executable, '-u', ROOT + '/server/relay.py', '--host', '127.0.0.1', '--code', '3467'], stdout=log, stderr=log))
        if room:
            log = open(ROOT + '/build/duo-room.log', 'w')
            home('a')
            started.append(subprocess.Popen([ROOT + '/build/duo/a/azahar-room.exe', '--room-name', 'sand', '--port', '24872', '--max_members', '4', '--preferred-app', 'Sandtris', '--preferred-app-id', '0'],
                                            stdin=subprocess.PIPE, stdout=log, stderr=log))
        sds = []
        look = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=4 if room else 7)
        for k, s in zip('ab', scripts):
            d, sd = home(k)
            open(sd + '/test.txt', 'w', newline='\n').write(s.replace(';', '\n'))
            started.append(subprocess.Popen([d + '/azahar.exe', ROOT + '/sandtris-dev.3dsx'], startupinfo=look, **quiet))
            sds.append(sd)
        t = time.time()
        if room:                                              # one after the other: both talk to the desktop
            time.sleep(2.5)
            for p, n in zip(started[-2:], ('one', 'two')):
                r = subprocess.run(['pwsh', '-NoProfile', '-File', HERE + '/room.ps1', '-Id', str(p.pid), '-Nick', n], capture_output=True, text=True, timeout=40)
                if 'dialog' in r.stderr or 'no ' in r.stderr:
                    print('room:', r.stderr[-300:])
            print('both in the room after %.0f s' % (time.time() - t))
        while not all(os.path.exists(sd + '/done.txt') for sd in sds) and time.time() - t < limit:
            time.sleep(.2)
        print('ran %.0f s' % (time.time() - t))
    finally:
        for p in started:
            p.kill()
            p.wait()
    os.makedirs(out, exist_ok=True)
    for k, sd in zip('ab', sds):
        tmp = f'{out}/{k}'
        subprocess.run([sys.executable, HERE + '/shots.py', sd + '/shots', tmp], stdout=subprocess.DEVNULL)
        for f in os.listdir(tmp) if os.path.isdir(tmp) else ():
            os.replace(f'{tmp}/{f}', f'{out}/{k}-{f}')
        print(f'--- {k}')
        if os.path.exists(sd + '/log.txt'):
            print(''.join(l for l in open(sd + '/log.txt') if not l.startswith(('music', 'head', 'mii parts', 'free'))))
    if room:
        print('--- room\n' + ''.join(l[l.rindex(':') - 12:] for l in open(ROOT + '/build/duo-room.log') if 'joined' in l or 'left' in l))
    if relay:
        print('--- relay\n' + open(ROOT + '/build/duo-relay.log').read())


if __name__ == '__main__':
    main()
