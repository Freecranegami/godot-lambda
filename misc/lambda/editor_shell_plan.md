# Lambda editor shell

Goal: an editor that feels built for a phone first. Dark, high contrast, rounded, one bright accent.

## Done
- **Lambda color preset** (default for new installs): near-black surfaces, strongly separated panels, green accent (#37FF6C), corner radius 10.
- **Portrait layout** stacks docks above and below the main screen as full-width rows, instead of squeezing every dock into a narrow column.
- Real fullscreen on Android again.
- Popups that are taller than the screen (Preview Sun/Environment) now clamp and scroll.

- **Portrait bottom navigation bar**: the 2D/3D/Script/Game/AssetLib tabs move from the top bar into the bottom bar, next to two icon-only dock buttons (Scene and files, Inspector). The top bar keeps the menu and run controls. The renderer picker, update spinner and project title are hidden in portrait. Targets are at least 52 dp.

- **Portrait renderer picker** is a Renderer submenu in the main menu. Touch layouts use at least 48 dp inspector rows.

- **Touch 3D gizmos**: translate/scale arrows and planes and the rotation rings get a hit area that grows with
  `interface/touchscreen/scale_gizmo_handles` (x1.6 at the default 2), arrow heads are drawn thicker, node gizmo handles
  (lights, cameras, collision shapes) use a bigger pick radius, and the transform gizmo is larger by default on touch devices (110 px).

## Next (in order)
1. **Bottom navigation bar**: add Output as a third dock button and show a badge for new errors.
2. **Dock sheets**: tapping a bottom tab slides up a sheet over the viewport with a drag handle, so the viewport stays large when no dock is open.
3. **Floating action cluster** over the viewport: play, stop, undo, redo, transform mode, snapping. Replaces the thin toolbar rows.
4. **Touch-first inspector rows**: taller rows, bigger number steppers and switches, group headers that collapse with a tap.
5. **Landscape layout**: left rail with icons, one dock column that overlays on demand, viewport edge to edge.
6. **Project manager and dialogs**: same shape language, large buttons, bottom-aligned confirm actions.

## Constraints
- Every step must keep desktop usable. Mobile-only behavior is gated on touch optimizations or portrait mode.
- Nothing here can be tested without a device, so each step ships small.

## Editor memory: lazy class documentation (implemented, partial)

`interface/editor/lazy_load_documentation` (default on). `EditorHelp::generate_doc` only records that the docs are wanted;
the first `_wait_for_thread()` (every accessor calls it) starts the load. Script docs queue in the existing
`_docs_to_add` lists until then. Limit: the Inspector reads the docs for each property it builds, so inspecting any node
loads them. Decoupling that (resolve `doc_path` from ClassDB, or only when a tooltip or the deprecation check needs it)
is the next step and is not done. Not compiled locally.
