# asciispace on macOS and Windows

The first launch opens the studio and puts the golden hamster on each monitor. Closing the studio leaves the wallpaper running. To reopen it, choose **Open studio** in the Mac menu bar or Windows notification area. **Quit asciispace** restores your previous wallpaper.

## Try a build

Sign in to GitHub and open the newest successful run of [Desktop wallpapers](https://github.com/dr6m6/asciispace/actions/workflows/portable.yml?query=is%3Asuccess). Scroll to **Artifacts** and choose the ZIP for your system. These test packages expire after seven days. If both have expired, there is no current test download. Each package identifies its source revision in `source.txt`.

## Install

The app bundles Qt. No separate installation of Qt, Node.js or FFmpeg is needed. The Linux command line, shell extensions and lock screen integration are separate.

### macOS

For **macOS 13 or later** on Apple silicon or Intel, [download the test build](#try-a-build) named `asciispace-macos-universal`. Extract the ZIP, open the DMG, drag asciispace to Applications and launch it there.

This test build has a local signature only. It has no Developer ID or Apple notarization. macOS may block the first launch. Check the source of the download and [Apple's guidance](https://support.apple.com/en-us/102445) before making any exception in Privacy & Security.

### Windows

For **Windows 10 version 1809 or later, or Windows 11, x64**, [download the test build](#try-a-build) named `asciispace-windows-x64`. Extract the whole ZIP to a permanent folder, keep the DLLs and subfolders together and open `asciispace.exe`. Look under the hidden tray icons if necessary.

If you move the executable, disable start at login first. The test binary has no publisher certificate and [SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation) may show a warning.

## Use the studio

- Pick a [built-in scene](../README.md#gallery) or use **Choose image** for a local PNG, JPEG or WebP up to 32 MiB. The app keeps a scaled copy up to 1280 × 720. Find it under **Classics → Image**.
- Adjust the colors, scale, motion, seasonal effects and scene controls on the right. **Templates** saves the whole scene including an imported picture. **Palettes** saves colors.
- Press Space to pause the preview and **Save PNG** to export at 1080p or 4K. **100%** shows a crop. The export always includes the full composition. Double-click the preview for full screen. Press Esc to return.
- The upper right switch and **Live wallpaper** in the menu control the desktop. **Pause** in the menu freezes just the desktop. **Start at login** opens the menu in the background. On macOS you may need to approve the login item in System Settings.

Quit the previous menu-only build before opening this one. The studio reads its saved settings on first use. The current scene, wallpaper switch, templates and palettes persist between launches. Pause resets on restart. The profile lives in `%LOCALAPPDATA%\asciispace` on Windows and `~/Library/Application Support/asciispace` on macOS. Back up the entire folder, including `images`, with the app closed.

## Try the wind

Select **Nature → Willow**. Press **Gust** in the preview or move the pointer sideways over an uncovered part of the desktop. With **Scene → Mouse interaction** off, branches sway in the breeze and the water reflects them. **Fireflies** controls the number of lights across the screen.

## Play with the pets

![A golden hamster follows the pointer around the desktop](demos/hamster.gif)

Move the pointer over an uncovered part of the desktop without pressing a mouse button. In **Animals**, choose **Hamster** to try all three coats. The gestures work with the other four pets too.

| Action | Mac | Windows |
| --- | --- | --- |
| Guide the pet with the pointer | Hold Option | Hold Ctrl |
| Stroke the pet's back with the pointer | Hold Option and Shift | Hold Shift |

Keep the guide key down for a moment. When stroking, move across the animal until it closes its eyes. Release the keys to let it wander again. Turn off **Mouse interaction** in the menu to disable gestures. Icons, drag selection and context menus still belong to the desktop.

## What to check

Save a template, switch scenes, restore the template and try a PNG export. Close the window and reopen it from the menu. Check that the animal moves behind the desktop icons and stays behind application windows. Try both gestures, pause and resume, switch coats, and quit. On a Mac, check another Space. On Windows, try Show desktop. If you have a second display, connect and disconnect it. When reporting problems, include the OS version, screen layout, display scale and what happened. Crop out personal information from screenshots.
