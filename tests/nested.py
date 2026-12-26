"""Check actual desktop frames with python3 tests/nested.py DESKTOP.

Both use a built checkout, Node, dbus-run-session, sway and grim. Also put
gnome-shell (49+ with mutter-devkit), pipewire, pw-link and gdbus on PATH
for GNOME, or Hyprland (0.55+) and kwin_wayland for Hyprland. The latter
needs a working GPU render node for nested DMA-BUF output.
Plasma requires kwin_wayland, kactivitymanagerd, plasmashell and busctl.
"""
import os
from pathlib import Path
import shutil
import signal
import subprocess as sp
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]


def run(home, desktop):
    runtime = home / 'run'
    runtime.mkdir(mode=0o700)
    env = dict(PATH=os.environ['PATH'], LANG='C.UTF-8', HOME=str(home), XDG_RUNTIME_DIR=str(runtime),
               XDG_CONFIG_HOME=str(home / 'config'), XDG_STATE_HOME=str(home / 'state'),
               XDG_DATA_HOME=str(home / 'data'), XDG_CACHE_HOME=str(home / 'cache'),
               DBUS_SYSTEM_BUS_ADDRESS='unix:path=' + str(home / 'missing'),
               XDG_CURRENT_DESKTOP=desktop, GSETTINGS_BACKEND='keyfile', XDG_SESSION_TYPE='wayland')
    procs = []

    def launch(name, command, **extra):
        with (home / name).open('w') as log:
            proc = sp.Popen(command, env=env | extra, cwd=home, stdout=log, stderr=sp.STDOUT, start_new_session=True)
            procs.append(proc)
            return proc

    def compositor(name, command, **extra):
        existing = set(runtime.glob('wayland-*'))
        proc = launch(name, command, **extra)
        for _ in range(120):
            for path in runtime.glob('wayland-*'):
                if path not in existing and path.is_socket():
                    env['WAYLAND_DISPLAY'] = path.name
                    return path.name
            if proc.poll() is not None:
                break
            time.sleep(.1)
        raise RuntimeError(f'No Wayland socket from {name}')

    def output(*args):
        return sp.check_output(args, env=env, timeout=8).decode().strip()

    def grab():
        display = outer if desktop in ('gnome','kde','niri') else env['WAYLAND_DISPLAY']
        data = sp.check_output(['grim', '-t', 'ppm', '-'], env=env | {'WAYLAND_DISPLAY': display}, timeout=5)
        assert data.startswith(b'P6\n1280 720\n255\n')
        return data.split(b'\n', 3)[-1]

    try:
        (home / 'sway').write_text('xwayland disable\noutput HEADLESS-1 mode 1280x720\n')
        if desktop != 'hyprland':
            env['LIBGL_ALWAYS_SOFTWARE'] = '1'
        outer = compositor('sway.log', ['sway', '-c', home / 'sway'], WLR_BACKENDS='headless',
                           WLR_RENDERER='gles2' if desktop == 'hyprland' else 'pixman', WLR_LIBINPUT_NO_DEVICES='1')
        if desktop == 'hyprland':
            # Sway 1.12 advertises xdg_wm_base v5. Aquamarine needs v6.
            env.update(AQ_DRM_DEVICES=str(home / 'missing'), LIBSEAT_BACKEND='logind',
                       HYPRLAND_NO_SD_VARS='1', HYPRLAND_NO_SD_NOTIFY='1', HYPRLAND_NO_RT='1')
            compositor('kwin.log', ['dbus-run-session', '--', 'kwin_wayland', '--wayland-display', outer,
                                    '--width', '1280', '--height', '720', '--no-lockscreen',
                                    '--no-global-shortcuts', '--no-kactivities'])
            (home / 'hyprland.lua').write_text("""
hl.monitor({output="WAYLAND-1", mode="1280x720@60", position="0x0", scale=1})
hl.config({misc={disable_hyprland_logo=true, disable_splash_rendering=true},
    xwayland={enabled=false}, animations={enabled=false}, debug={disable_logs=false}})
""")
            compositor('nested.log', ['dbus-run-session', '--', 'Hyprland', '-c', home / 'hyprland.lua'])
            time.sleep(2)
        elif desktop == 'kde':
            for key in ('XDG_DATA_DIRS','QML2_IMPORT_PATH','QML_IMPORT_PATH','QT_PLUGIN_PATH'):
                if key in os.environ:
                    env[key] = os.environ[key]
            env.update(QT_QPA_PLATFORM='wayland', QT_FORCE_STDERR_LOGGING='1')
            shutil.copytree(root / 'integrations/kde', home / 'data/plasma/wallpapers/io.github.dr6m6.asciispace')
            compositor('kwin.log', ['dbus-run-session', '--', 'sh', '-c',
                'echo "$DBUS_SESSION_BUS_ADDRESS" > "$XDG_RUNTIME_DIR/address"; '
                'exec kwin_wayland --wayland-display "$WAYLAND_DISPLAY" --width 1280 --height 720'])
            env['DBUS_SESSION_BUS_ADDRESS'] = (runtime / 'address').read_text().strip()
            time.sleep(1)
            launch('activities.log', ['kactivitymanagerd'])
            time.sleep(.5)
            launch('plasma.log', ['plasmashell','--no-respawn'])
            time.sleep(4)
            script = 'var ds=desktops(); for(var i=0;i<ds.length;i++){ds[i].wallpaperPlugin="io.github.dr6m6.asciispace";print(ds[i].wallpaperPlugin)}'
            # Only address the temporary bus created by the nested compositor.
            result = output('busctl','--user','call','org.kde.plasmashell','/PlasmaShell',
                            'org.kde.PlasmaShell','evaluateScript','s',script)
            assert 'io.github.dr6m6.asciispace' in result, result
            time.sleep(2)
        elif desktop == 'niri':
            config = home / 'niri.kdl'
            config.write_text('animations { off; }\nxwayland-satellite { off; }\n')
            compositor('niri.log',['niri','-c',config])
            time.sleep(1)
        elif desktop == 'gnome':
            shutil.copytree(root / 'integrations/gnome', home / 'data/gnome-shell/extensions/asciispace@dr6m6')
            settings = home / 'config/glib-2.0/settings/keyfile'
            settings.parent.mkdir(parents=True)
            settings.write_text("""[org/gnome/shell]
enabled-extensions=['asciispace@dr6m6']
welcome-dialog-last-shown-version='999.0'

[org/gnome/desktop/interface]
enable-animations=false

[org/gnome/desktop/notifications]
show-banners=false
""")
            launch('pipewire.log', ['pipewire'])
            compositor('nested.log', ['dbus-run-session', '--', 'sh', '-c',
                'export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"; '
                'echo "$DBUS_SESSION_BUS_ADDRESS" > "$XDG_RUNTIME_DIR/address"; '
                'exec gnome-shell --wayland --devkit --no-x11'])
            env['DBUS_SESSION_BUS_ADDRESS'] = (runtime / 'address').read_text().strip()
            # Connect only our private PipeWire graph, without a session manager.
            for _ in range(80):
                src = next((p for p in output('pw-link', '-o').splitlines() if 'gnome-shell' in p), None)
                sink = next((p for p in output('pw-link', '-i').splitlines() if 'mutter-devkit' in p), None)
                if src and sink:
                    break
                time.sleep(.1)
            assert src and sink, 'Missing Mutter Devkit video streams'
            output('pw-link', src, sink)
            time.sleep(1)
            bus = ['gdbus', 'call', '--session', '--dest', 'org.gnome.Shell', '--object-path', '/org/gnome/Shell', '--method']
            info = output(*bus, 'org.gnome.Shell.Extensions.GetExtensionInfo', 'asciispace@dr6m6')
            assert "'enabled': <true>" in info, info
            output(*bus, 'org.freedesktop.DBus.Properties.Set', 'org.gnome.Shell', 'OverviewActive', '<false>')
            time.sleep(1)
        before = grab()
        for scene, bg in [('moth', '090410'), ('koi', '020910')]:
            output(root / 'asciispace', 'set', scene)
            time.sleep(.9)
            first = grab()
            time.sleep(.5)
            second = grab()
            changed = sum(a != b for a, b in zip(first, second))
            pixels = second.count(bytes.fromhex(bg))
            print(desktop, scene, changed, 'changed channels,', pixels, 'background pixels')
            # A square, stretched frame would leave the desktop visible on both sides.
            assert changed > 500 and pixels > 1280 * 720 * .38
        output(root / 'asciispace', 'off')
        time.sleep(.7)
        after = grab()
        assert sum(a != b for a, b in zip(before, after)) < 20000, 'Background not restored'
    except Exception:
        for path in home.rglob('*.log'):
            print(path.name, path.read_text(errors='replace')[-1800:])
        raise
    finally:
        try:
            if (home / 'state/asciispace/renderer.json').exists():
                output(root / 'asciispace', 'off')
        finally:
            for proc in reversed(procs):
                if proc.poll() is None:
                    os.killpg(proc.pid, signal.SIGTERM)
                    try:
                        proc.wait(timeout=2)
                    except sp.TimeoutExpired:
                        os.killpg(proc.pid, signal.SIGKILL)
                        proc.wait()


if __name__ == '__main__':
    if len(sys.argv) != 2 or sys.argv[1] not in ('gnome', 'hyprland', 'sway', 'niri', 'kde'):
        sys.exit('usage: python3 tests/nested.py gnome|hyprland|sway|niri|kde')
    # Short paths for the Hyprland IPC socket.
    with tempfile.TemporaryDirectory(prefix='a-') as tmp:
        run(Path(tmp), sys.argv[1])
