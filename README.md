# Nuclear Raindrop Evasion

**Computer Graphics Laboratory Project | Semester 5**  
*Pure Custom Software Rasterization Engine in C++ & Qt6*

---

## ☢️ Project Overview

**Nuclear Raindrop Evasion** is a 2D post-apocalyptic survival platformer engineered for the Computer Graphics Laboratory curriculum. The project avoids high-level graphics APIs and hardware acceleration frameworks (such as OpenGL, Vulkan, DirectX, or Qt Painter shapes) in favor of **100% custom software rasterization**. Every pixel, line, circle, ellipse, polygon fill, and text glyph is computed using low-level integer computer graphics algorithms and written directly into a 32-bit `QImage` framebuffer (`Format_RGB32`).

Set in an irradiated wasteland, the player must navigate caustic acid rain, mutant undead zombies, ionizing lightning storms, and industrial fallout hazards across multi-directional routes to reach the safety of the fortified Fallout Shelter Vault.

---

## 🎨 Fundamental Computer Graphics Algorithms

The entire visual pipeline is implemented using classic computer graphics rasterization techniques:

### 1. Bresenham's Line Algorithm (`drawLine`, `drawThickLine`)
- Implemented with an integer error accumulator (`err = dx - dy`) to eliminate floating-point overhead.
- Supports all eight octants seamlessly using sign-based step direction tracking (`sx`, `sy`).
- Forms the foundation for wireframes, scaffolding, ladders, and scanline span filling.

### 2. Midpoint Circle Algorithm (`drawCircle`, `fillCircle`)
- Evaluates the circle polynomial $F(x, y) = x^2 + y^2 - r^2$ using an integer decision parameter ($d = 1 - r$).
- Renders circles using 8-way symmetric octant plotting.
- Filled variants utilize symmetrical horizontal scanline chords between paired boundary points.

### 3. Midpoint Ellipse Algorithm (`drawEllipse`, `fillEllipse`)
- Splits the ellipse into two distinct regions based on tangent slope:
  - **Region 1**: $|dy/dx| < 1$, with decision variable $p_1 = r_y^2 - r_x^2 r_y + \frac{1}{4} r_x^2$.
  - **Region 2**: $|dy/dx| \ge 1$, with decision variable $p_2 = r_y^2 (x + \frac{1}{2})^2 + r_x^2 (y - 1)^2 - r_x^2 r_y^2$.
- Renders rounded cloud clusters, radioactive mutant pustules, and survivor silhouettes with 4-way symmetry.

### 4. Scanline Polygon Fill Algorithm (`fillPolygon`)
- General polygon rasterizer utilizing an Active Edge Table (AET) principle.
- Scans vertical rows within polygon bounds, computes edge intersections, sorts $X$-coordinates in ascending order, and fills horizontal pixel spans.
- Used for drawing zombie coats, bat wings, hazardous waste vats, shelter blast doors, and terrain wedges.

### 5. Aerodynamic Teardrop Raindrop Rasterization (`drawRaindropTeardrop`)
- Modeled after the physics of real-world falling raindrops rather than generic 1-pixel streaks:
  - **Bulbous Lower Dome**: Rounded midpoint circle hemisphere at the drop's leading base.
  - **Upward Tapering Cone**: Integer scanline interpolation tapering smoothly from the bulb diameter to an upper apex tip.
  - **Luminous Refraction Core**: Inner caustic highlight rendering liquid optical depth.
  - **Specular Surface Glint**: Single-pixel reflective highlight on the droplet crest.

### 6. Procedural 5x7 Scalable Bitmap Font (`drawText`, `drawChar`)
- Custom binary bitmap font rasterizer requiring zero external font files or TTF dependencies.
- Scalable by integer factors ($1\times, 2\times, 3\times, 4\times, 5\times$) for HUD elements, alert banners, and menus.

---

## 🔄 Dynamic Sector Themes & Audio Progression

The game features **6 cycling environmental themes** that rotate infinitely while difficulty scales progressively:

| Sector / Cycle | Theme Name | Raindrop Color | Terrain Surface | Environmental Pool | Background Music |
| :---: | :--- | :--- | :--- | :--- | :--- |
| **1 (Tier 1)** | **Wasteland Outskirts** | Neon Green (`#39ff14`) | Irradiated Moss | Toxic Acid Sludge | `ghostforest_map.ogg` |
| **2 (Tier 1)** | **Sulfur Refinery** | Amber Yellow (`#ffd723`) | Corrosive Sandstone | Boiling Sulfur Vat | `bgm_level2.wav` |
| **3 (Tier 1)** | **Cherenkov Sub-Level** | Electric Cyan (`#00d2ff`) | Ionized Cobalt Slate | Reactor Heavy Water | `bgm_level3.wav` |
| **4 (Tier 1)** | **Reactor Meltdown** | Searing Blood Red (`#ff3232`) | Scorched Basalt | Molten Radioactive Slag | `bgm_level4.wav` |
| **5 (Tier 1)** | **Ground Zero Citadel** | Plasma Violet (`#b95aff`) | Obsidian Monolith | Void Plasma Sink | `bgm_level3.wav` |
| **6 (Tier 1)** | **Radiolytic Pyre** | Blazing Orange (`#ff851b`) | Calcined Rust Oxide | Chemical Fire Runoff | `bgm_level2.wav` |
| **7+ (Tier 2+)** | *Theme Loop with `[TIER N]`* | *Cycles through palettes* | *Cycles through palettes* | *Cycles through palettes* | *Dynamic switching* |

Themes never freeze on a single color; they cycle continuously with dynamic audio switching upon completing each sector.

---

## 📈 Unbounded Progressive Difficulty

Difficulty scales with every sector:
- **Rainfall Density & Frequency**: Spawn interval relaxes to 54 frames in Sector 1 for beginners, tightening down to 7 frames in later sectors with multi-drop storm barrages.
- **Rain Velocity**: Terminal velocity accelerates from $2.0-2.8\text{ px/frame}$ in Sector 1 up to $11.0\text{ px/frame}$.
- **Enemy Population & Agility**: Starts with only 2 slow ground shamblers in Sector 1 (upper platforms are 100% enemy-free). Later sectors introduce leaping mutant ghouls and high-altitude winged rad-bats with speeds scaling up to $2.5\times$.
- **Thunderstorm Frequency**: Completely disabled in Sector 1; occurs progressively more frequently in advanced sectors while preserving the advance warning period.

---

## 🗺️ Non-Linear Jagged Multi-Path Level Architecture

The world spans **3600 pixels wide by 1150 pixels tall** with an open, multi-directional layout:

```
[High West Craneway] <================ [Continuous High Skyway Overpass] ================> [Vault Bunker Roof]
       |                                           |                                             |
[West Tower Scaffolding]                 [Vertical Crossover Shafts]                      [Shelter Deck Hatch]
       |                                           |                                             |
[Mid Walkway Labyrinth] <================ [Staggered Catwalk Network] ================> [East Silo Catwalks]
       |                                           |                                             |
[Ground Level (Spawn: x=80)] <=========== [Acid Pits / Robot / Rewards] ===========> [East Express Ladder (x=3480)]
```

### Exploration Routes:
1. **The Ground Runner (Route C)**:
   - Stay at ground level, brave toxic sludge pools and shamblers to collect high-value gear (**Cyber-Drone Companion**, Large Radiation Dome, Mega Fuel Rods).
   - Climb the direct **East Express Ladder** (`x = 3480`) all the way up to the Fallout Shelter.
2. **The High West Skyway (Route A)**:
   - Climb the West Tower scaffolding immediately at the start to reach the High Craneway at $y = 190$.
   - Run across the continuous high overhead girders (which completely shield you from acid rain) all the way to the vault roof.
3. **East-to-West Traverse & Platform Drop-Down**:
   - Travel east along the ground, climb the East Silo ladder up to the sky bridge, cross high overhead heading back **WEST** to the top-left, and drop down through platform levels to explore the central mid-tier maze.
4. **Platform Drop-Through Mechanic**:
   - Players can hold **Down / S** while grounded on any elevated platform to smoothly drop through to lower tiers, granting complete 3D freedom across the vertical space.

---

## 🤖 Friendly Robot Companion ("Cyber-Drone")

- **Collectible Power-Up**: Found in ground-level and upper-tier caches.
- **Flight & Targeting**: Hovers alongside the survivor for **30 seconds** (1800 frames) with smooth spring-physics and sinusoidal bobbing.
- **Active Defense**: Automatically scans for nearby ground shamblers, leaping ghouls, and flying rad-bats within a 340px radius, discharging plasma lasers with custom sound effects (`laser.wav`).
- **Invulnerability**: The drone is completely immune to acid rain, thunder, and zombie touch.

---

## ⚡ Thunderstorm System: Sure Death + Advance Warning

- **Lethal Strike**: Lightning strikes inflict **sure death** (`health = 0`), destroying all remaining hearts instantly.
- **Advance Warning System**:
  - Every strike is preceded by **100 frames (~1.7 seconds)** of visible hazard cues:
    1. A transparent, animated hazard beam (`#ffff00` / `#ff4757`) marks the exact strike column.
    2. An on-screen flashing hazard banner (`! THUNDER ALERT ! EVACUATE STRIKE ZONE !`).
    3. Electrical discharge sparks along the ground.
  - Players can step out of the column or seek cover beneath overhead platforms to survive.

---

## 🖥️ Pure Fullscreen Experience

- **True Fullscreen Mode**: Press **F11**, **F**, or click the **FULLSCREEN (F11)** sidebar button.
- **Zero Clutter**: When fullscreen is engaged, all Qt menus, status bars, toolbars, and sidebar panels are completely hidden. The game canvas expands to 100% of your screen resolution (`0, 0, windowWidth, windowHeight`).
- **Dynamic Resize Engine**: `resizeEvent()` automatically recalculates canvas dimensions and scales the software framebuffer without distortion.
- Press **F11** or **Escape** at any time to toggle back to windowed mode.

---

## 🎮 Controls

| Key | Action |
| :--- | :--- |
| **A / D** or **Left / Right** | Move Left / Right |
| **W / Space** or **Up** | Jump / Climb Ladders Up |
| **S** or **Down** | Climb Ladders Down / **Drop Through Platforms** |
| **F11** or **F** | Toggle Fullscreen / Windowed Mode |
| **P** | Pause / Resume Game |
| **Enter / Return** | Start Game / Restart after Game Over |
| **R** | Restart Game |
| **Esc** | Return to Menu / Exit Fullscreen |

---

## 🎒 Survival Gear & Pickups

- 🤖 **Cyber-Drone (`ROBOT_PET`)**: 30-second automated laser defense companion.
- ☂️ **Lead Parasol (`UMBRELLA`)**: Tier 1 acid rain shield (14s duration, 26px radius).
- ☂️ **Hazmat Canopy (`BIG_UMBRELLA`)**: Tier 2 acid rain shield (20s duration, 38px radius).
- ☂️ **Radiation Dome (`LARGE_UMBRELLA`)**: Tier 3 acid rain shield (28s duration, 52px radius).
- ✚ **Rad-Medkit (`HEALTH_POWER`)**: Restores +1 heart (up to maximum of 6).
- ☢️ **Uranium Fuel Rod (`STAR`)**: +150 score.
- 🥫 **Survival Rations (`APPLE`)**: +250 score.
- ⚡ **Adrenaline Shot (`SPEED_BOOST`)**: Super speed for 360 frames.
- 🛡️ **Radiation Energy Shield (`SHIELD_POWER`)**: Complete hazard barrier for 420 frames.
- ⇡ **Exo-Pneumatic Legs (`JUMP_BOOST`)**: Super jump height for 480 frames.
- 🧲 **Scavenger Magnet (`MAGNET_POWER`)**: Pulls distant collectibles towards player.
- ☣️ **Decontaminant Mist (`SLOW_RAIN`)**: Neutralizes acid rain speed for 420 frames.
- 2️⃣ **2X Scavenge (`DOUBLE_SCORE`)**: Doubles score acquisition for 480 frames.

---

## 📁 Project Architecture

```
Lab_Grp_Project/
├── main.cpp                  # Application entry point & Qt loop
├── mainwindow.h              # Game engine declarations, structs, themes & audio
├── mainwindow.cpp            # Software rasterizer, physics, level layout & loop
├── mainwindow.ui             # Qt Designer interface & custom my_label canvas
├── my_label.h                # Custom QLabel subclass hosting the framebuffer
├── my_label.cpp              # Mouse event pass-through and pixmap display
├── RaindropEvasion.pro       # qmake project specification
├── README.md                 # Complete project documentation
├── audio/                    # Sound effects & dynamic background music tracks
│   ├── ghostforest_map.ogg   # Sector 1 Atmospheric BGM
│   ├── bgm_level2.wav        # Sector 2 Sulfur Refinery BGM
│   ├── bgm_level3.wav        # Sector 3 Cherenkov Sub-Level BGM
│   ├── bgm_level4.wav        # Sector 4 Meltdown Core BGM
│   ├── laser.wav             # Cyber-Drone plasma bolt SFX
│   ├── acid.wav              # Caustic sizzle burn SFX
│   ├── zombie.wav            # Undead defeat groan SFX
│   ├── airlock.wav           # Fallout shelter hatch seal SFX
│   ├── tada.ogg              # Sector clear fanfare
│   ├── hurt.wav              # Survivor damage SFX
│   ├── splash.ogg            # Sludge pool splash SFX
│   ├── lifeup.wav            # Medkit injection SFX
│   ├── stomp.wav             # Zombie stomp impact SFX
│   └── thunder.wav           # Lightning strike detonation SFX
└── build/                    # Compiled binaries & moc generated files
    └── Desktop_Qt_6_11_1_Debug/
        └── RaindropEvasion   # Pre-compiled executable binary
```

---

## 🛠️ Build and Execution Instructions

### Prerequisites
- **GCC / Clang** supporting C++17
- **Qt 6** (QtCore, QtGui, QtWidgets, QtMultimedia, QtNetwork)
- **Make** / **qmake**

### Building from Terminal:
```bash
cd /home/diptarko-bhattacharjee/Desktop/Diptarko/Semester_Material/Sem_5/Computer_Graphics/Computer_Graphics_Lab/Lab_Grp_Project

# Generate Makefile if needed
/home/diptarko-bhattacharjee/Desktop/Diptarko/Semester_Material/Sem_5/Computer_Graphics/Computer_Graphics_Lab/QT_Installation_Files/6.11.1/gcc_64/bin/qmake -o build/Desktop_Qt_6_11_1_Debug/Makefile RaindropEvasion.pro

# Compile with 4 parallel threads
make -C build/Desktop_Qt_6_11_1_Debug/ -j4
```

### Running the Executable:
```bash
./build/Desktop_Qt_6_11_1_Debug/RaindropEvasion
```

Or open `RaindropEvasion.pro` in **Qt Creator** and press **Ctrl + R** to run.

