# Step 7: The Material tab freeze

Follows Part 4b of `step-06-menu-fixes.md`, and replaces its instruction to wait for the hang log. The roles, rules and environment are the same: no git commands, no iPad builds, targeted edits. No plan approval is needed.

**Part 4a of step 6, the scroll arrow that does nothing, still has to be done.** It isn't in the last report.

## What the hang log shows

From Mani's build of step 5, on an iPad Air 4 (A14, 4 GB). For the whole 9 seconds of the log:

| Thread | What it does |
|---|---|
| Main | `wm_draw_update` > `GPU_viewport_bind` > `DRW_gpu_context_enable` > waits for the draw lock |
| Thumbnail job | `icon_preview_startjob_all_sizes` > `shader_preview_render` > `eevee_render` > `DRW_render_to_image` > `Instance::render_frame` > `MTLWorkInFlight::begin_work` > sleeps |

- `begin_work()` in `gpu/metal/mtl_work_in_flight.mm` loops until `gpu_fence_.signaledValue` reaches a number. **It has no other way out.** The job holds the draw lock, so the screen waits forever too.
- The number is set by a signal at the end of a command buffer. If the GPU stops that command buffer with an error, the signal never comes.
- The log says the GPU restarted 35 seconds before the end of the log. So an error on the GPU is likely, but **not proven**. The error itself is only read with `G_DEBUG_GPU`, so nothing showed it.
- iPadOS also refuses GPU work from an app in the background. That would end in the same loop.
- Mani says this already happened in the first build, before the iPad UI steps.

## Part 1: Never wait forever

- A wait for the GPU has to end when the command buffer that would signal is finished, whether it succeeded or failed. For example, the completed handler can check for an error and set the shared event's value itself, so everything that waits goes on.
- Only end the wait when that work is really over, not after a fixed time. Otherwise buffers could be reused while the GPU still reads them.
- Look at every other wait in `gpu/metal/` and in the iOS GHOST context for the same problem, including waits by the GPU for an event, and a counter that isn't lowered after an error.
- A normal EEVEE render uses the same loop, so it needs the same protection. A failed render must end with a message, not with a black image that looks finished.
- Limit changes to iOS where a shared file would otherwise behave differently on desktop.

## Part 2: Make the cause visible

- When a command buffer fails, always write the error to the log on iOS: the code, the description, and the encoder names if Metal gives them. Not every frame: once for each kind of error.
- Say where Mani can find that log on the iPad and how to share it. If there is no such place, add a simple one.

## Part 3: The thumbnail

- If a material thumbnail can't be rendered, show a dot in the material's viewport color instead, and don't try again until the app restarts. Thumbnails that work stay as they are.
- A failed thumbnail must not block the screen more than once, or restart itself on each redraw.
- The large Preview panel still renders when Mani opens it, and shows a short message if it fails.

## Tests

- One that fails with today's code: a command buffer that ends with an error, or never signals, and a `begin_work()` that has to return. Metal is available on the Mac, so use a real shared event if you can.
- After a failure: the draw lock is free, the next frame draws, and the material list shows the dot.

## Report

Update `docs/ipad-ui/work-log.md`. Say plainly that the reason for the GPU error is still unknown if it is. Report step 6 Part 4a as well, and list every changed folder for steps 6 and 7 together, since Mani hasn't committed step 6 yet.
