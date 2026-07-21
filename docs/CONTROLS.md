# Controls

Super Mario Land Modern has one local player and two independent action-profile
slots. They are alternate binding sets for that player, not multiplayer state.
The active slot is stored in `settings.cfg`; each slot's bindings are stored by
Gubsy under `data/runtime/binds_profiles/` and saved immediately after an edit.

## Defaults

The Primary profile provides arrow keys and WASD, Z/Space for A (jump), X/L/Left
Shift for B (run and powerball), Enter for Start, Backspace for Select, and Escape to quit.
The Alternate profile starts with I/J/K/L, U for A, O for B, P for Start, and Y
for Select. Both profiles use the same positional controller layout:

- D-pad: directions
- South/A: Game Boy A / jump
- East/B: run and powerball
- Left trigger: run only
- Right trigger: powerball only
- Start: Start / pause
- Back: Select
- Guide: quit

## Binding editor

Press Start+Select to open and close the Controls window. It is also available
from the F1 settings workspace. While it is open, gameplay input is suppressed.
Keyboard navigation remains available, and controller navigation is enabled so
a D-pad and the controller's A/B buttons can select a profile, edit every
action, remove or add bindings, reset either slot, and close the window without
a mouse. F2 is reserved for the packed developer workspace.

Controllers found at startup are claimed by the single local player. SDL add
and remove events update the assignment, and a newly attached replacement is
claimed without restarting the game. The Controllers tab provides the same
manual recovery path as Tetris Modern: after pressing a button to expose a pad
to the browser, Rescan controllers restarts SDL's browser gamepad subsystem,
refreshes Gubsy, and claims it for Mario. Its browser, SDL joystick, SDL
gamepad-mapping, and Gubsy-open counts show which discovery layer rejected a
controller.

`sml_modern_input` attaches an SDL virtual gamepad and verifies every Game Boy
button, title-to-campaign controller flow, detach/hot-plug state, both complete
profiles, active-profile switching, edited-binding behavior, persistence across
a fresh Gubsy runtime, rescan assignment stability, and reset-to-default behavior.
