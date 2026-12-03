# Custom input mapping

> This feature was written with AI assistance (Claude Code).

Blocksphere can read an optional `input.ini` file that assigns every N64
controller input to keyboard keys and controller buttons of your choice.
Without the file, the game behaves as before, including the assignments made
in Options → Controls.

## Setup

1. Copy [`input.example.ini`](input.example.ini) to `data/input.ini` beside the
   game executable. For a macOS build that is
   `.local/m1/build-macos/data/input.ini`; create the `data` folder if needed.
   The macOS app made by `tools/macos/make_app_bundle.sh` reads it from
   `~/Library/Application Support/Blocksphere/input.ini` instead.
2. Edit the file. Each line names one N64 input and lists what presses it,
   separated by commas:

   ```ini
   [keyboard]
   A = Space, Z
   C-Down = Left Shift

   [controller]
   A = a
   Z = lefttrigger
   Left = dpleft, leftx-
   ```

3. Start the game. The terminal shows
   `Input mapping: loaded input.ini (...)`, and a line for every entry it could
   not understand.

The N64 inputs are `A`, `B`, `Z`, `Start`, `L`, `R`, `C-Up`, `C-Down`,
`C-Left`, `C-Right`, `Up`, `Down`, `Left` and `Right`. The four directions
move both the stick and the D-pad of the N64 controller, as the built-in
layout does.

## Finding names

Start the game with `TETRISPHERE_INPUT_DEBUG=1` to print the name of every
key, button and stick direction as you press it:

```bash
TETRISPHERE_INPUT_DEBUG=1 .local/m1/build-macos/tetrisphere-m1 .local/m0/tetrisphere-us.z64
```

Controller names describe button positions on a modern pad (`a` is the bottom
face button), not the label printed on your controller, so check them with
this mode, especially on N64-style controllers.

## Rules

- A `[keyboard]` or `[controller]` section replaces that device's built-in
  layout completely. Leave a section out to keep the built-in layout and the
  in-game Controls assignments for that device.
- The controller section applies to both players' controllers. The keyboard
  always belongs to player 1.
- Button prompts in the menus still follow the built-in layout.
- Menu navigation with arrow keys, Return and Escape in Options → Controls
  stays available, whatever the file assigns.
- The comma, `#` and `;` keys cannot be named, because they separate values and
  start comments.
