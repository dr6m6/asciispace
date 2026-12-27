# asciispace on macOS and Windows

These test builds start with the golden hamster on each monitor. Use the sparkle icon in the Mac menu bar or Windows notification area to change the scene, coat, size or speed. The menu also has paw prints, mouse interaction, pause and optional start at login. Quit to reveal your previous wallpaper. Settings persist between launches except for pause.

## Install

- **Windows 10 or 11, x64**. Extract the archive to a permanent folder and open `asciispace.exe`. Look under the hidden tray icons if necessary. If you move the executable, disable start at login first. The test binary has no publisher certificate and [SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation) may show a warning.
- **macOS 11 or later, Apple silicon or Intel**. Open the disk image, drag asciispace to Applications and launch it there. Start at login is available from macOS 13. This test build has a local signature only. It has no Developer ID or Apple notarization. macOS may block the first launch. Check the source of the download and [Apple's guidance](https://support.apple.com/en-us/102445) before making any exception in Privacy & Security.

The app includes the 38 built-in animated scenes. Node.js, Qt and FFmpeg are unnecessary on the destination computer. The full editor, image importer and lock screen integration are currently Linux features.

## Play with the pets

Move the pointer over an uncovered part of the desktop without pressing a mouse button. In **Animals**, choose **Hamster** to try all three coats. The gestures work with the other four pets too.

| Action | Mac | Windows |
| --- | --- | --- |
| Guide the pet with the pointer | Hold Option | Hold Ctrl |
| Stroke the pet's back with the pointer | Hold Option and Shift | Hold Shift |

Keep the guide key down for a moment. When stroking, move across the animal until it closes its eyes. Release the keys to let it wander again. Turn off **Mouse interaction** in the menu to disable gestures. Icons, drag selection and context menus still belong to the desktop.

## Try a build

In the [Desktop wallpapers workflow](https://github.com/dr6m6/asciispace/actions/workflows/portable.yml), open a successful run. Sign in to GitHub to download its artifacts within seven days. The source revision is in `source.txt`. A workflow run creates temporary test packages only.

Check that the animal moves behind the desktop icons and stays behind application windows. Try both gestures, pause and resume, switch coats, and quit. On a Mac, check another Space. On Windows, try Show desktop. If you have a second display, connect and disconnect it. When reporting problems, include the OS version, screen layout, display scale and what happened. Crop out personal information from screenshots.
