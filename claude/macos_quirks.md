# This file describes quirks about using classic MacOS to help the agent
- Window focus follows the mouse pointer in the custom System 7 disk image provided, and whatever window the mouse pointer touches is brought to the front.
- HFS is very fragile, the OS must be shutdown properly and given a few seconds afterward for the image to finish writing.
- MacOS typically boots very quickly, under 30 seconds, of course being in a debug mode can slow this down dramatically.
- MacOS usually expects you to hold the mouse button down until you select an item in a menu, then release.
- An easy way to tell if a window lost focus is the app menu on the far right top corner of the screen, the icon will change depending on what program is focused.
- A volume without the Desktop Manager keeps its icons in a "Desktop" resource file, which breaks past about 2700 resources (16-bit resource map offsets) and corrupts memory. Shared folders had this problem until they got a desktop database (2026-12-28, `completed.md`).
