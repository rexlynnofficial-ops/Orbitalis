# Orbitalis User Manual (English)

**Developer:** G14 Sound  
**Category:** Real-Time 3D Spatial Motion & Physical Acoustics Processor (VST3 — Stereo through 9.1.6)  
**Revision:** v0.2 (Plug-in ID: `ORBL` / `ORB1`)

---

## Table of Contents

1. [Overview & Signal Architecture](#1-overview--signal-architecture)
2. [Global Mouse, Scroll & Keyboard Controls](#2-global-mouse-scroll--keyboard-controls)
3. [Top Control Bar](#3-top-control-bar)
4. [2D / 3D Spatial Stage & Direct Manipulation](#4-2d--3d-spatial-stage--direct-manipulation)
5. [Acoustics Response Plot & Output Meter](#5-acoustics-response-plot--output-meter)
6. [Module 01 · ORBIT & SWARM](#6-module-01--orbit--swarm)
7. [Module 02 · UNIFIED FORCE INSPECTOR (UFI)](#7-module-02--unified-force-inspector-ufi)
8. [Module 03 · ACOUSTICS](#8-module-03--acoustics)
9. [Settings Panel (⚙)](#9-settings-panel-)
10. [DAW Automation, MIDI CC Learn & Artist Presets Guide](#10-daw-automation-midi-cc-learn--artist-presets-guide)

---

## 1. Overview & Signal Architecture

**Orbitalis** is a real-time 3D spatial motion and physical acoustics processor designed to combine **narrative precision** with **organic physical motion**. It takes mono, stereo, or multichannel track audio and distributes it across **1 to 16 independent 3D spatial particles (Voices)**. Each particle follows a configurable base orbit shaped by a stack of up to 16 physical force fields (Wind, Vortex, Tether, Turbulence, and Random), and is rendered per voice through:

- **Physical Doppler Pitch Shift & Propagation Delay** (high-precision fractional delay line modeled at $c = 343\text{ m/s}$)
- **Distance Attenuation** (logarithmic $\text{dB/doubling}$ referenced to $1\text{ m}$)
- **Air Absorption** (smooth dual-pole low-pass filter exponentially coupled to distance)
- **Constant-Power 3D Surround Panning** (automatically follows the DAW track's speaker layout)

### Supported Output Speaker Layouts (14 Formats)
`Stereo`, `LCR`, `Quad`, `5.1`, `5.1.2`, `5.1.4`, `7.1`, `7.1.2`, `7.1.4`, `7.1.6`, `9.1`, `9.1.2`, `9.1.4`, and `9.1.6`.  
> **Note:** `LFE` channels are intentionally kept silent so spatialized point sources never leak sub-bass energy unintentionally. Height channels smoothly blend above $45^\circ$ elevation and normalize constant acoustic power across the zenith.

### 3D Coordinate Convention
- **Listener Origin:** Fixed at $(0, 0, 0)$, facing straight ahead.
- **`+X`:** Right / **`-X`:** Left
- **`+Y`:** Up (Elevation) / **`-Y`:** Down
- **`+Z`:** Front ($0^\circ$ Azimuth) / **`-Z`:** Rear ($\pm 180^\circ$)

---

## 2. Global Mouse, Scroll & Keyboard Controls

Every rotary encoder across Orbitalis (`01`, `02 UFI`, `03`, and `Field Auto`) shares consistent studio ergonomics:

| Gesture | Action |
|---|---|
| **Left-Click & Drag Knob** | Smoothly adjusts parameter value |
| **Mouse Wheel over Any Knob** | Incrementally adjusts parameter value |
| **Double-Click Numeric Readout Box** | Opens an inline numeric text field to type an exact value (`Enter` or click outside to commit, `Esc` to cancel) |
| **Double-Click Rotary Dial Cap** | Resets the parameter to its factory default value |
| **Right-Click Knob** | Opens context menu: `MIDI Learn`, `Clear MIDI CC`, `Type Exact Value...`, `Reset to Default` |

---

## 3. Top Control Bar

From left to right:

1. **Output Format Readout** (e.g., `Stereo`, `5.1`, `7.1.4`, `9.1.6`)
   - Read-only indicator displaying the speaker layout negotiated automatically with the host track.
2. **UI Scale Selector** (e.g., `100%`)
   - Selects exact aspect-locked UI sizes: `75%`, `85%`, `100%`, `115%`, or `125%`. You can also drag the bottom-right corner to resize freely.
3. **Preset Bar (`◀` / Preset Name / `▶` / `SAVE`)**
   - **`◀` / `▶`**: Steps sequentially through all Factory and User presets.
   - **Preset Menu**: Opens the preset browser organized into:
     - **FACTORY PRESETS** (6 built-in starting points):
       - *Init Orbit*: Single particle on a clean 3 m circular orbit with no modifiers.
       - *Close Doppler Flyby*: Wide, fast orbit with strong Doppler and distance gain for cinematic flybys.
       - *Atmos Canopy Swarm*: 16-voice elevated overhead swarm with turbulence and wide time spread.
       - *Transient Vortex Burst*: Audio-transient-modulated vortex burst for percussive or magic hits.
       - *Wind Tunnel Tether*: Strong crosswind balanced by a spring tether.
       - *Stereo Split Cloud*: L/R Split 10-voice stereo cloud with organic random drift.
     - **USER PRESETS**: Automatically scans your system presets directory for `.orbpreset` files.
     - **Save Preset... / Delete Current User Preset / Open Presets Folder**: Manage user presets directly from the plugin.
   - **`SAVE`**: Opens the quick-save dialog to store the current full state (parameters, force stack, and MIDI CC map).
   - **User Presets Location (macOS):** `~/Library/Audio/Presets/G14 Sound/Orbitalis/`
4. **View Mode (`2D` / `3D`)**
   - **`2D`**: Orthographic top-down plan view (`XZ` plane) for fast azimuth, radius, and horizontal force placement.
   - **`3D`**: Three-dimensional viewport with dedicated **`FREE` / `ELEV` / `PLAN`** camera modes.
5. **Input Bus Routing (`CH1` / `SUM` / `SPLIT`)**
   - **`CH1` (Mono Ch 1)**: Feeds track Channel 1 to all particles.
   - **`SUM` (L+R Sum)**: Sums Left and Right equally $(L + R) / 2$ to mono before feeding all particles.
   - **`SPLIT` (L/R Split)**: Routes Left to even-indexed particles and Right to odd-indexed particles (automatically enforces at least 2 voices) with symmetric spatial offset and equal-power normalization—ideal for preserving stereo width on synths and stereo stems.
   - *Note: On mono tracks, all modes safely fall back to `CH1`.*
6. **Transport / Field Actions (`ZERO` / `FREEZE`)**
   - **`ZERO`**: Instantly clears accumulated physical field displacement, velocity inertia, and visual trails, returning particles to their base path.
   - **`FREEZE`** *(automatable)*: Halts all particle motion and Doppler velocity (`DOP = 1.000`), locking the swarm in place as a static 3D spatial array until released.
7. **Settings Button (`⚙`)**
   - Opens the unified [Settings Panel](#9-settings-panel-).

---

## 4. 2D / 3D Spatial Stage & Direct Manipulation

### 1. Visual Hierarchy
- **Background (Physical Room & Speakers):** Speakers sit at a **fixed physical listening-room radius** (`5.0 m` bed ring with subtle dashed boundary; `3.6 m` radius / `3.4 m` elevation for heights) in muted cool slate-grey, illuminating softly with output level. **Zooming the canvas scales the listening room naturally with the world coordinates**, preserving real spatial scale.
- **Midground (Orbit & Force Vectors):** Unified **warm amber/gold** CAD vectors for the orbit path, center anchor, radius handle, and all active force field handles.
- **Foreground (Spatial Particles):** Crisp, equal-weight **pure solid blue discs** with matching short directional trails and natural 3D depth sizing. Optional `P1, P2...` labels can be enabled via `⚙ Settings` → `Particle IDs`.

### 2. Mouse-Wheel Zoom & Scale Pill
- Scroll the **mouse wheel** anywhere over the stage to zoom smoothly between **`2 m` and `100 m`**.
- **Double-click** the range pill (e.g., `10 m`) in the top-right corner of the stage to reset back to `10 m`.

### 3. 3D Camera Angle Modes (`FREE` / `ELEV` / `PLAN`)
When `3D` view is active, three floating viewport mode buttons appear at the top-right of the stage:

- **`FREE` (Free 3D Orbit)**
  - Drag empty space to orbit camera yaw (drag right → turns right) and pitch freely.
  - Drag handles to move smoothly on their current horizontal `XZ` plane; hold **`Shift` while dragging** to adjust vertical `Y` elevation.
- **`ELEV` (Side Elevation View)**
  - Locks the camera horizontally (`Pitch = 0°`) with explicit `+Y / 0m / -Y` elevation grid markers along the left edge.
  - **Drag any handle (`Center`, `Wind`, `Tether`) directly up/down for 1:1 vertical `Y` elevation control** (no modifier key required!) and left/right along the current screen horizontal axis.
  - Drag empty space left/right to rotate `yaw` horizontally and inspect height from any angle.
- **`PLAN` (Top-Down Plan View)**
  - Locks the 3D camera directly overhead (`Pitch = 90°, Yaw = 0°`) for distortion-free horizontal `XZ` dragging inside the 3D viewport.

### 4. Direct Canvas Handles & Native DAW Automation
Hovering over any handle illuminates a grab halo and switches to a hand cursor (generous `24 px` hit radius):
- **Center Crosshair:** Directly drives `Center X`, `Center Y`, and `Center Z` using standard JUCE gestures (`beginChangeGesture / setValueNotifyingHost / endChangeGesture`) for native Touch / Latch / Write automation.
- **Radius Square:** Directly drives `Radius` with full host automation gestures.
- **Wind Arrow Tip / Vortex Center Ring / Tether Anchor Box:** Directly drags the modifier's 3D coordinates and records native automation to `Force 1..8 X / Y / Z` (first 8 slots).

### 5. Floating `VOICES` HUD (Bottom-Left of Stage)
A translucent FabFilter-style floating pill controlling active particle count (`1–16`):
- Click `-` / `+` to step by 1;
- **Drag vertically** or scroll the **mouse wheel** over the pill to scrub voice count rapidly.

### 6. Live Telemetry HUD & Trigger Status
- **Line 1:** `POS X / Y / Z` (primary point coordinates in meters) | `AZ` (azimuth), `EL` (elevation), `DIST` (distance to listener).
- **Line 2:** `DOP` (Doppler pitch ratio: `>1` approaching/up, `<1` receding/down), `DELAY` (propagation delay in `ms`) | `ATT` (distance attenuation in `dB`), `AIR` (air absorption cutoff in `kHz`), `ENV` (global energy envelope `%`).
- **`ARMED` / `RUNNING` Pill:** Appears at top-right when Motion Trigger is set to `LEVEL`, showing whether the trajectory is parked and waiting (`ARMED`) or actively sweeping (`RUNNING`).

---

## 5. Acoustics Response Plot & Output Meter

### 1. Distance & Air Absorption Response Plot (Top-Right)
- **Horizontal Axis:** Physical distance from listener, **`0 – 40 m`** (`DISTANCE (m)`).
- **Left Vertical Axis (`DIST (dB)`, warm curve):** Distance attenuation from **`0` to `-60 dB`**, reflecting `Dist Gain`.
- **Right Vertical Axis (`AIR (kHz)`, blue curve):** Air absorption low-pass cutoff from **`0.2k` to `20k Hz`** (scaled to the host sample rate's Nyquist ceiling), reflecting `Air`.
- **Live White Cursor & Dots:** Tracks the real-time acoustic attenuation and cutoff frequency at the current source distance.

### 2. 16-Channel Continuous Gradient Output Meter (Bottom-Right)
- Displays real-time output levels (`0` down to `-60 dBFS`) for all active channels in the current speaker layout:
  - **BED channels:** Emerald → Amber → Red continuous gradient bar.
  - **HEIGHT channels:** Cyan → Violet → Red continuous gradient bar.
- **White Hairline:** Smoothly decaying Peak Hold indicator.
- **Top Red Cap:** Clip indicator lighting whenever a channel reaches or exceeds `-0.5 dBFS`.

---

## 6. Module 01 · ORBIT & SWARM

Organized as a symmetric `5 × 2` grid—Row 1 defines orbital orientation and 3D center origin, Row 2 defines spatial scale and multi-particle swarm spread:

### Row 1: Orbit & Center Origin (`ORBIT | CENTER XYZ`)

| Knob | Range | Default | Description |
|---|---|---|---|
| **Azimuth** | `-180.0° to +180.0°` | `0.0°` | Starting azimuth offset (`0°` = front, `+90°` = right, `-90°` = left, `±180°` = rear). In `LEVEL` trigger mode, sets the exact launch angle for every sweep. |
| **Orbit Rate** | `-2.000 to +2.000 Hz` | `0.200 Hz` | Base circular orbit speed in revolutions per second. Positive = clockwise, negative = counter-clockwise, `0 Hz` = stationary base position. |
| **Center X** | `-20.00 to +20.00 m` | `0.00 m` | Horizontal Left/Right position of the orbit center (`+` = right). Draggable on canvas. |
| **Center Y** | `-20.00 to +20.00 m` | `0.00 m` | Vertical elevation of the orbit center (`+` = upward into height speakers). Directly draggable in 3D `ELEV` mode. |
| **Center Z** | `-20.00 to +20.00 m` | `0.00 m` | Front/Back position of the orbit center (`+` = front). Draggable on canvas. |

### Row 2: Scale & Swarm Distribution (`RADIUS | SWARM SPREAD`)

| Knob | Range | Default | Description |
|---|---|---|---|
| **Radius** | `0.00 to 20.00 m` | `3.00 m` | Base circular orbit radius. Set to `0 m` to collapse the orbit to a single movable point source or pure force-driven emitter. |
| **Spread** | `0.00 to 10.00 m` | `1.50 m` | 3D spherical spatial dispersion radius across voices (active when `Voices > 1`). |
| **Orbit Sprd** | `0% to 100%` | `100%` | Angular phase distribution around the orbit ring. `100%` spaces voices evenly around the full circle; `0%` clusters all voices together at one phase. |
| **Time Sprd** | `0.0 to 80.0 ms` | `15.0 ms` | Static per-voice micro-delay offsets that decorrelate stacked voices, reducing comb filtering and thickening swarms. |
| **Level Sprd** | `0.0 to 12.0 dB` | `3.0 dB` | Deterministic per-voice level variation for organic front-to-back swarm depth. |

---

## 7. Module 02 · UNIFIED FORCE INSPECTOR (UFI)

UFI manages up to **16 stackable physical force slots** that continuously act upon all active particles.

### 1. Action Bar
- **`+VORTEX` / `+WIND` / `+TETHER` / `+TURB` / `+RAND`**: Appends a new force slot and selects it immediately.
- **`Presets ▾` (Standalone Force Field Presets)**:
  - Loading any preset **clears the current UFI stack and replaces it cleanly** with that standalone force field.
  - Includes 4 Factory Force Fields (`Crosswind`, `Whirlpool`, `Buffeting`, `Jitter`) plus a dedicated **User Field Presets** folder (`~/Library/Audio/Presets/G14 Sound/Orbitalis/Field Presets/`, `.orbfield` files) with `Save Current Field...`, `Clear All Force Slots`, `Delete User Field Preset`, and `Open Field Presets Folder`.
- **`Field Auto` (Global Field Constraints Popover)**: Five automatable global boundary parameters:
  - **Range** (`0 – 100 m`, default `0 m`): Listener-centered radius of force influence (`0 m` = unlimited). Particles smoothly exit force influence beyond this radius.
  - **Direction** (`-180° – +180°`, default `0°`): Azimuth angle for directional field focusing.
  - **Focus** (`0% – 100%`, default `0%`, host name `Directional Mix`): Directional weighting toward `Direction`; attenuates forces behind the focus axis.
  - **Drag** (`0 – 20 1/s`, default `0`): Global aerodynamic velocity damping that stabilizes fast fields.
  - **Speed** (`0 – 100 m/s`, default `0 m/s`): Maximum force-induced velocity cap (`0` = uncapped) to prevent extreme Doppler runaway.

### 2. Slot Strip
- Use `<` / `>` or the mouse wheel to scroll across up to 16 slots (4 visible at once).
- **Click colored dot:** Toggle Bypass / Enable.
- **Click slot label:** Select slot for editing below.
- **Click `×`:** Delete slot.
- **Right-click slot:** Context menu (`Bypass / Enable`, `Duplicate`, `Restore Defaults`, `Reset All Fields`).

### 3. Force Field Types & Parameters (Left `3 × 2` Grid)

#### ① Wind (Uniform Directional Drift & Acceleration)
| Parameter | Range | Default | Description |
|---|---|---|---|
| **Velocity X / Y / Z** | `-50.00 to +50.00 m/s` | `0.00 m/s` | Constant drift velocity along X (L/R), Y (Up/Down), and Z (Front/Back). |
| **Accel X / Y / Z** | `-20.00 to +20.00 m/s²` | `0.00 m/s²` | Continuous acceleration along each axis (pair with `Drag` or `Tether` for controlled arcs). |

#### ② Vortex (Rotational Swirl & Radial Pull Around a Vertical Axis)
| Parameter | Range | Default | Description |
|---|---|---|---|
| **Center X / Z** | `-20.00 to +20.00 m` | `0.00 m` | Horizontal XZ position of the vortex core. |
| **Radius** | `1.00 to 50.00 m` | `10.00 m` | Characteristic spatial falloff radius of the vortex field. |
| **Spin** | `-5.00 to +5.00 Hz` | `0.50 Hz` | Target angular rotation rate (positive = CW, negative = CCW). |
| **Grip** | `0.00 to 20.00 1/s` | `2.00 1/s` | Tangential coupling strength pulling particles toward the target `Spin`. |
| **Pull** | `-20.00 to +20.00 m/s²` | `0.00 m/s²` | Radial force: positive draws particles inward toward the core, negative flings them outward. |

#### ③ Tether (Damped Spring Anchor)
| Parameter | Range | Default | Description |
|---|---|---|---|
| **Anchor X / Y / Z** | `-20.00 to +20.00 m` | `0.00 m` | Target spring anchor offset relative to the base path. |
| **Stiffness** | `0.00 to 20.00 1/s²` | `5.00 1/s²` | Spring restoring force; higher values pull back faster and tighter. |
| **Damping** | `0.00 to 20.00 1/s` | `5.00 1/s` | Spring damping; higher values settle smoothly without overshoot, lower values oscillate elastically. |

#### ④ Turbulence (Smooth 3D Per-Voice Noise Force)
| Parameter | Range | Default | Description |
|---|---|---|---|
| **Amount** | `0.00 to 20.00 m/s²` | `0.50 m/s²` | Acceleration intensity of independent per-particle 3D noise forces. |
| **Rate** | `0.00 to 10.00 Hz` | `0.50 Hz` | Speed at which turbulent force vectors evolve. |

#### ⑤ Random (Bounded Smooth Position Offset)
| Parameter | Range | Default | Description |
|---|---|---|---|
| **Amount** | `0.00 to 10.00 m` | `0.50 m` | Maximum bounded random positional wander around the base path (zero unbounded drift). |
| **Rate** | `0.00 to 10.00 Hz` | `0.50 Hz` | Evolution speed of the random wander. |

### 4. Fixed Modulation Column (Right `1 × 2` Grid)
- **`ENV MIX`** (`0.0% – 100.0%`, default `0.0%`): Depth of modulation from the global Energy Envelope. `0%` = always full strength; `100%` = force strength scales strictly with incoming audio energy (displayed live via blue modulation arcs around active knobs).
- **`SLOT`** (`0.0% – 200.0%`, default `100.0%`): Overall slot strength multiplier, mapped directly to automatable host parameter `Slot 1..16 Strength`.

---

## 8. Module 03 · ACOUSTICS

### 1. Header Mode Controls
- **Motion Trigger Selector (`FREE ▾` / `LEVEL ▾`)**:
  - **`FREE` (Free-Run):** Particles orbit and move continuously.
  - **`LEVEL` (Audio Level Trigger):** Designed for **exact, repeatable sound-design trajectories**. During silence, particles park at their exact starting `Azimuth / Radius / Center` (`ARMED`). The instant input audio crosses `Threshold`, all particles reset and launch cleanly along the exact same spatial sweep (`RUNNING`). They keep moving while audio persists, coast through the `Release` tail once audio drops below threshold, and automatically re-arm at the starting point for the next cue.
  - Includes **`Fire Manual Trigger Now`** inside the menu for auditioning trajectories while designing.
- **Energy Envelope Mode (`TRIG` / `FOLLOW`)**: Controls how the modulation signal feeding UFI `ENV MIX` is generated:
  - **`TRIG` (Trigger):** Fires a one-shot smooth attack → exponential release pulse each time input audio crosses `Threshold`.
  - **`FOLLOW` (Envelope Follower):** Continuously tracks input level from `Threshold` to `0 dBFS`, smoothed by `Attack` and `Release`.

### 2. Acoustics & Envelope Knobs

| Knob | Range | Default | Description |
|---|---|---|---|
| **Doppler** | `0% to 200%` | `100%` | Physical Doppler shift & propagation delay amount. `100%` = realistic speed of sound ($343\text{ m/s}$); `0%` = disabled; `>100%` = hyper-real sci-fi pitch sweeps. |
| **Dist Gain** | `0.00 to 12.00 dB` | `3.00 dB` | Distance attenuation slope in `dB per doubling of distance` (referenced to `1 m`). Natural free-field is ~`6 dB`; `3–4 dB` works well in cinema mixes; `0 dB` disables attenuation. |
| **Air** | `0% to 100%` | `100%` | High-frequency air absorption depth (referenced to `20 m`). `0%` cleanly bypasses the filter with zero parallel dry bleed. |
| **Threshold** | `-80.0 to 0.0 dB` | `-36.0 dB` | Detection threshold for both the Energy Envelope and `LEVEL` Motion Trigger (shown as the dashed line in the scope below). |
| **Attack** | `1.0 to 500.0 ms` | `10.0 ms` | Energy envelope attack time. |
| **Release** | `10 to 2000 ms` | `300 ms` | Energy envelope release time; in `LEVEL` Motion Trigger mode, also controls how long particles coast after silence before re-parking. |

### 3. Live Input & Envelope Scope
- **Blue trace:** Live detected input audio level.
- **Amber trace:** Live Energy Envelope output.
- **Dashed line:** Active `Threshold` level.

---

## 9. Settings Panel (`⚙`)

Click the top-right gear icon to configure global preferences (persisted in `~/Library/Application Support/G14 Sound/Orbitalis.settings`):

1. **INTERFACE THEME:** `Titanium`, `Silver CNC`, `Graphite`, and `Champagne`.
2. **CANVAS GRID & VIEW OPTIONS:**
   - `Low` / `Medium` / `High` grid density.
   - **`Particle IDs`**: Shows or hides `P1, P2...` labels beside particles (off by default).
3. **DOPPLER INTERPOLATION PRECISION:**
   - `Linear (Fast)`: 2-tap linear interpolation (lowest CPU).
   - `Cubic 4-Tap` *(default)*: 4-tap cubic Lagrange interpolation (balanced studio quality).
   - `Lagrange 6-Tap HQ`: 6-tap 5th-order Lagrange interpolation for maximum high-frequency clarity on rapid Doppler sweeps.
4. **PARTICLE & CHANNEL COLOURS:** Customize particle and bed/height speaker indicator colors, or click `Reset Colours` to restore the default pure blue SpinTracer + neutral slate palette.
5. **MIDI INPUT & CONTROLLER MAPPING:**
   - **Input Channel:** `Omni (All)` or `Channel 1–16`.
   - **`Default CCs`**: Applies standard CC bindings (`CC1` = Orbit Rate, `CC16/17/18` = Center X/Y/Z, `CC19` = Radius, `CC20` = Azimuth, `CC21` = Doppler, `CC22` = Air).
   - **`Clear All CCs`**: Removes all MIDI CC bindings.
   - Right-click any knob at any time and choose **`MIDI Learn`** to bind any hardware CC controller.

---

## 10. DAW Automation, MIDI CC Learn & Artist Presets Guide

### 1. Native Host Automation Parameters
Orbitalis exposes conventional, non-macro host parameters for seamless Touch / Latch / Write recording in REAPER, Ableton Live, and Pro Tools:
- **Orbit & Swarm:** `Azimuth`, `Orbit Rate`, `Radius`, `Center X/Y/Z`, `Particles`, `Spread`, `Orbit Spread`, `Time Spread`, `Level Spread`, `Input Mode`, `Motion Trigger`, `Freeze`
- **Acoustics & Energy:** `Doppler`, `Distance Gain`, `Air`, `Energy Mode`, `Energy Threshold`, `Energy Attack`, `Energy Release`
- **Global Force Controls & Slot Mix:** `Field Range`, `Field Direction`, `Directional Mix`, `Field Drag`, `Field Speed Limit`, `Slot 1..16 Strength`
- **Draggable Force Coordinates (Slots 1–8):** `Force 1..8 X`, `Force 1..8 Y`, `Force 1..8 Z`

### 2. Creating & Sharing Artist Presets
- **Full Plugin Presets (`.orbpreset`):** Click `SAVE` in the top bar. Presets are clean UTF-8 XML files saved to:  
  `~/Library/Audio/Presets/G14 Sound/Orbitalis/`  
  Share `.orbpreset` files directly to distribute complete Artist Presets.
- **Standalone Force Field Presets (`.orbfield`):** Click `Presets ▾` → `Save Current Field...` inside UFI. Saved to:  
  `~/Library/Audio/Presets/G14 Sound/Orbitalis/Field Presets/`

### 3. Quick Sound Design Recipes
- **Repeatable Foley / Magic Flyby:** Set `03` Motion Trigger to `LEVEL`, `Azimuth = -75°`, `Radius = 6 m`, `Orbit Rate = 0.45 Hz`, `Doppler = 130%`, `Threshold = -30 dB`. Every transient launches an identical, razor-sharp left-to-right Doppler pass.
- **3D Height Swoops (Atmos / 7.1.4):** Switch to `3D` → click `ELEV` → arm DAW Touch/Latch → drag the Center Crosshair straight up and down to draw smooth overhead arcs through your height speakers.
- **Transient-Driven Swirl:** Load the `Whirlpool` UFI field preset, set Vortex `ENV MIX` to `100%`, and set Energy Mode to `TRIG`. Each percussive hit violently spins the swarm before the Tether spring smoothly pulls it back into place.
