# Diagnostic mode

For players who test the game and report problems. It records what a developer needs to understand a bug, and lets
you take captures at the moment it happens. It is off by default.

## Turn it on

In the in-game menu (F1), tab **Advanced**, group **Diagnostics**, turn on **Diagnostic mode**, then restart the game. Or in `orbitals.ini`:

```ini
[diagnostics]
diagnostic = 1
```

It turns on the frame-time log (`trace = perf`), the log of shaders without a translation, the flight recorder
(a short history of frames, saved when a frame takes over 150 ms) and a line every 10 s on the occlusion tests of each
view (`occlusion = log`; `occlusion = visible` of yours stays). Anything you set yourself for those stays as you
set it. It costs a little performance: say so if you compare frame rates.

## Capture a bug

In the game window, when the problem is on screen:

| Key | What it saves |
|---|---|
| **F9** | A screenshot, the last frames' timings and what every game thread is doing (which function it is in, what it waits for). Use it for any bug, and always for a freeze or a hang. |
| **Shift+F9** | The same, plus a dump of the next frame by the Vulkan back end: every pass, draw and image. For wrong pictures (colours, missing or broken objects). It freezes the game a few seconds and can take hundreds of MB. |
| **Ctrl+F9** or **F7** | Like Shift+F9, but only the passes that use the fragment shaders a developer gives you in `capture_fs` (in `orbitals.ini`, `[diagnostics]`), with every texture those shaders read. Only when asked. |

A message at the top of the picture says the capture was taken. Everything goes to the game folder's
`captures/<date-time>/` folder, one per session.

## Send it

Close the game, then in the start screen **Game files > Make a diagnostic zip**. The zip has the logs, your settings,
the machine and the latest capture session: the screenshots (a copy at most 1280 pixels wide of each, then the full
ones while they fit), timings and the text of the Vulkan dumps, at most 20 MB of captures. Attach it to your issue.

The images of a Vulkan dump stay in `captures/`. They hold the game's textures and shaders, so do not post them on a
public issue; send them privately when a developer asks for them.
