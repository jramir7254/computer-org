# lcdLib from Project 3: LCD Game

## Introduction

lcdLib provides primitives for a pixel, rectangle, clearing the screen and a 5x7 font. Handles all the lower-level "messy stuff".

Two types are defined (used as shortcut to typing "unsigned [type]"):

- u_char : unsigned char

- u_int : unsigned int

## Files

- lcdutils.h, lcdutils.c: these provide the lowest level interface to
  the lcd such as
  - lcd_init: initialization of the lcd
  - defining screenWidth and screeenHeight
  - colors (at end of lcdutils.h (represented as 16 bit BGR values: 5 bits of blue, 6 bits
    of green, and 5 bits of red)
  - lcd_setArea, lcd_writeColor: methods for selecting rectangular
    regions and setting the colors of the pixels they contain.

- lcddraw.h: simple drawing facilities that utilize lcdutils

- lcddraw.c:
  - drawPixel(): sets the color of a pixel
  - fillRect(): fill a rectangle with a color
  - drawChar5x7, drawString5x7: draws characters/strings at
    particular locations

- font5x7.c, font11x16.c font8x12.c: tables of bitmapped fonts

## Demo code

lcddemo.c is a program that displays a string and a rectangle. A
"load" make production loads it into the launchpad board.

## Suggested exercises

In order to explore shape rendering, students are encouraged to create additinal "demo" programs that:

- draw a diagonal line (for example, where row = col or row = screenWidth-col)

- draw a filled or outline of a right triangle

- draw the other fonts hidden in the source files

## Installing the LCD lib (for other programs)

$ make install

## See Also

lcdLib requires timerLib (in directory ../timerLib). Be sure to "make install" it first!

Your raycaster already gives you first‑person movement, walls with colors, and collision. These ideas are grouped by **how much new tech** each one needs beyond what you have.

**Controls note:** all 4 expansion buttons are used for moving, so an "action" button (open, shoot, use) can be **S1 on the LaunchPad (P1.3)**, the **joystick's click**, or a combo like pressing both turn buttons at once.

## Uses the raycaster as it is

**1. Maze escape against the clock**

- Find the exit before time runs out.
- **Sound/LEDs:** a ticking buzzer that speeds up as time runs low; LEDs go from green to red.
- **Tech:** an exit tile type, a timer counted in WDT ticks. That's about it.

**2. Hot‑or‑cold treasure hunt**

- A treasure is hidden somewhere in the maze, and nothing on screen shows it.
- **Sound/LEDs:** beep pitch and LED brightness rise as you get closer.
- **Tech:** compare **squared distance** to the treasure each update (no square root needed).

**3. Hunted (horror maze)**

- An unseen monster or zombie moves through the maze toward you. You never _see_ it; you **hear** it.
- **Sound/LEDs:** a heartbeat on the buzzer that speeds up as it gets closer; the red LED flickers.
- **Tech:** the monster steps one cell at a time toward you (simple chase, or BFS pathfinding on the grid). It's invisible, so **no sprite drawing is needed**, which keeps it cheap.

**4. Procedural mazes**

- Every run builds a new maze from an LFSR seed, and each level is bigger.
- **Tech:** maze algorithms like **"binary tree"** or **"sidewinder"** build a maze **cell by cell with no extra memory**, which suits 512 bytes of RAM. The seed comes from the button press timing, as in Simon.

## Needs a changeable world

Your map is `const`, so it lives in flash and **can't change while the game runs**. A full 24×24 copy in RAM would be 576 bytes, **more than the chip has**. Options:

- **Keep a short list of changes** ("door at (5, 8) is open"), and check it before looking up the map.
- **Pack cells into 4 or 2 bits** (288 or 144 bytes).
- **Use a smaller map** (16×16 at 4 bits = 128 bytes).

**5. Keys and doors dungeon**

- Doors are a wall color; walking into a key tile picks it up; the action button opens a matching door.
- **Sound/LEDs:** a pickup chime, a door "clunk," LEDs showing how many keys you hold.

**6. Escape room puzzles**

- Switches on walls (look at one, press action) open doors elsewhere. Some need a sequence, like a Simon puzzle inside the maze.
- **Tech:** "what am I looking at?" is just **the center ray's hit cell**, which you already calculate.

**7. Block builder (tiny Minecraft)**

- Place or remove the wall block in front of you and change its color.
- **Tech:** a packed, writable map. This is a great reason to learn the bit‑packing tricks.

## Needs sprites (objects in the world)

To draw an enemy or item **in front of** walls, you need each column's wall distance, called a **depth buffer**: 64 columns × 2 bytes = **128 bytes**. A sprite is then a colored rectangle scaled by distance, drawn only in columns where it's closer than the wall.

**8. Wolfenstein‑lite shooter**

- Enemies as colored blocks that walk toward you. Shoot with the action button: whatever is in the center column gets hit.
- **Sound/LEDs:** a gunshot noise burst, the red LED flashing when you're hit, the "X" buzzer on death.

**9. First‑person Pac‑Man**

- Collect pellets (small floor squares) while ghosts chase you; a power pellet turns the tables.
- **Tech:** pellets as a bitmask over the cells, and a score shown on screen.

**10. Target practice / time trial**

- Targets appear on walls or as sprites, and you hit as many as you can in 60 seconds.
- **Good first sprite project:** targets don't move, so it's simpler than enemies.

## Extra features for any of them

- **Mini‑map** on a button press: draw the grid from above with `fillRectangle`, with the player as a dot.
- **Distance fog:** darker walls farther away, using 2–3 shades and the same shading trick as the side walls.
- **Flashlight with a battery:** your view range shrinks as the battery drains, and you collect batteries to refill it.
- **Joystick controls:** the analog stick sets turn speed and walking speed.
- **Two boards over UART:** each player sees their own view, for a first‑person tag game.

## Best picks

- **Least new work:** **Hot‑or‑cold** or **Hunted**. The buzzer and LEDs do the heavy lifting, and nothing new needs drawing.
- **Most "real game" feel:** **Keys and doors** plus a **mini‑map**.
- **Most impressive:** the **Wolfenstein‑lite shooter**. Build the depth buffer with a single static target first, then add enemies.
