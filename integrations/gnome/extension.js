import Clutter from 'gi://Clutter'
import Cogl from 'gi://Cogl'
import Gio from 'gi://Gio'
import GLib from 'gi://GLib'
import St from 'gi://St'
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js'
import * as Main from 'resource:///org/gnome/shell/ui/main.js'

// Only the current desktop gets an overlay. The shell still owns its
// background, lock screen and input. Never update the user's wallpaper URI.
export default class Asciispace extends Extension {
    enable() {
        this._cancel = new Gio.Cancellable()
        this._actors = []
        this._monitors = Main.layoutManager.connect('monitors-changed', () => this._layout())
        const folder = GLib.build_filenamev([GLib.get_user_runtime_dir(), 'asciispace'])
        GLib.mkdir_with_parents(folder, 0o700)
        this._file = Gio.File.new_for_path(folder).get_child('frame.bmp')
        this._watch = this._file.get_parent().monitor_directory(Gio.FileMonitorFlags.NONE, this._cancel)
        this._watch.set_rate_limit(20)
        this._watch.connect('changed', (_watch, file, other) => {
            if (file.equal(this._file) || other?.equal(this._file)) this._refresh()
        })
        this._refresh()
    }

    _layout() {
        if (!this._content) return
        for (const actor of this._actors) actor.destroy()
        this._actors = Main.layoutManager.monitors.map(({x, y, width, height}) => {
            // Fill each monitor without stretching glyphs or spilling onto a neighbour.
            const scale = Math.max(width / this._width, height / this._height)
            const w = Math.ceil(this._width * scale)
            const h = Math.ceil(this._height * scale)
            const left = Math.floor((w - width) / 2)
            const top = Math.floor((h - height) / 2)
            const actor = new Clutter.Actor({x: x - left, y: y - top, width: w, height: h,
                content: this._content, visible: !!this._active, reactive: false,
                content_gravity: Clutter.ContentGravity.RESIZE_FILL})
            actor.set_clip(left, top, width, height)
            Main.layoutManager._backgroundGroup.add_child(actor)
            return actor
        })
    }

    _refresh() {
        if (this._loading) {
            this._pending = true
            return
        }
        const cancel = this._cancel
        this._loading = true
        this._file.load_bytes_async(cancel, (file, result) => {
            if (cancel.is_cancelled()) return
            try {
                const [bytes] = file.load_bytes_finish(result)
                if (bytes.get_size() < 54) throw new Error('Empty frame')
                const header = new DataView(GLib.Bytes.new_from_bytes(bytes, 0, 54).get_data().buffer)
                const width = header.getInt32(18, true)
                const height = -header.getInt32(22, true)
                const length = width * height * 4
                if (width < 1 || height < 1 || length > 1920 * 1080 * 4 ||
                    bytes.get_size() !== length + 54 || header.getUint16(0) !== 0x424d)
                    throw new Error('Unexpected frame dimensions')
                if (!this._content || width !== this._width || height !== this._height) {
                    this._width = width
                    this._height = height
                    this._content = St.ImageContent.new_with_preferred_size(width, height)
                    this._layout()
                }
                const context = global.stage.context.get_backend().get_cogl_context()
                this._content.set_bytes(context, GLib.Bytes.new_from_bytes(bytes, 54, length),
                    Cogl.PixelFormat.BGRA_8888, width, height, width * 4)
                this._active = true
            } catch (error) {
                if (!error.matches?.(Gio.IOErrorEnum, Gio.IOErrorEnum.NOT_FOUND) && !this._failed) {
                    console.error('Asciispace: ' + error.message)
                    this._failed = true
                }
                this._active = false
            }
            for (const actor of this._actors) actor.visible = this._active
            this._loading = false
            if (this._pending) {
                this._pending = false
                this._refresh()
            }
        })
    }

    disable() {
        this._cancel.cancel()
        this._watch.cancel()
        Main.layoutManager.disconnect(this._monitors)
        for (const actor of this._actors) actor.destroy()
        this._actors = []
        this._loading = this._pending = this._active = this._failed = false
        this._watch = this._file = this._content = this._cancel = null
    }
}
