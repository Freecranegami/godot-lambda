# Lambda editor shell

Goal: an editor that feels built for a phone first. Dark, high contrast, rounded, one bright accent.

## Done
- **Lambda color preset** (default for new installs): near-black surfaces, strongly separated panels, mint accent, corner radius 10.
- **Portrait layout** stacks docks above and below the main screen as full-width rows, instead of squeezing every dock into a narrow column.
- Real fullscreen on Android again.
- Popups that are taller than the screen (Preview Sun/Environment) now clamp and scroll.

## Next (in order)
1. **Bottom navigation bar** in portrait: Scene, Inspector, Files, Output as large icon tabs, replacing the crowded top bar buttons. The main-screen switcher (2D, 3D, Script, Game, AssetLib) moves into one dropdown.
2. **Dock sheets**: tapping a bottom tab slides up a sheet over the viewport with a drag handle, so the viewport stays large when no dock is open.
3. **Floating action cluster** over the viewport: play, stop, undo, redo, transform mode, snapping. Replaces the thin toolbar rows.
4. **Touch-first inspector rows**: taller rows, bigger number steppers and switches, group headers that collapse with a tap.
5. **Landscape layout**: left rail with icons, one dock column that overlays on demand, viewport edge to edge.
6. **Project manager and dialogs**: same shape language, large buttons, bottom-aligned confirm actions.

## Constraints
- Every step must keep desktop usable. Mobile-only behavior is gated on touch optimizations or portrait mode.
- Nothing here can be tested without a device, so each step ships small.
