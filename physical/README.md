# Dying Light VR 1.2.7 · Build 24 Dual Eye Desktop Camera

This unofficial Windows x64 ZIP includes a custom launcher with **Desktop Camera**. **Set up 1.2.7** opens the original launcher for first-time setup. **Open launcher** opens the custom one. The installer, fork launcher and replacement DLL are unsigned. First-time setup downloads official game data and runtime files. No PowerShell scripts are required.

## New in Build 24

Close the game and launcher. Choose **Apply Build 24** with **Reset VR Comfort, HUD angle and Desktop Camera to Build 24 defaults** unchecked. The desktop camera starts in **Dual eye (centered)**. The old 90° desktop FOV changes to 100° on the first upgrade. Other saved FOV values carry over. If you prefer 90°, select it again after installing. Existing Build 23 HUD and movement settings carry over too. Older builds still get the earlier HUD migration from 15° to 1°.

Hold L3 + R3 for two seconds in game and select **Desktop Camera**, or open **Build24.exe → Open launcher → Desktop Camera** while the game is closed. All 15 controls are available in both menus. The original launcher lists these settings in VR Comfort. The first headset menu open logs `[MENU24] mapped 74 settings, 15 on Desktop Camera`.

Local Builds 21 Vectors, 22 and 23 can upgrade directly if the installed DLL, launcher schema and backup marker agree. Keep the original backup intact if verification fails.

### HUD follow

Select **HUD → HUD panel → HUD follow: turn angle** in the headset or **Config → HUD panel** in the launcher. Choose 1° to 120°. The new default is 1°. For a quick response set **wait** to 0 ms. The **glide time** controls how long the HUD takes to catch up. At angles below 15°, the panel keeps following a continuous turn after the initial glide. Raise the angle if small glances move the panel too often. Character turning and torso alignment retain their own thresholds. A fixed grip can still hold the character while the HUD follows your head.

### Eye clearance

**VR Comfort → Body fit → Eye forward** adds **15 mm** of horizontal clearance after the torso has been positioned. Set it between **0 and 40 mm**. Zero restores the Build 20 placement. Keep Chest distance at 18 cm for the first comparison. Look down while standing, strafe and stop, then jump and land. Try 10 mm if the view feels too far forward near walls.

The adjustment follows your horizontal look direction. It moves the tracked hand reference by the same amount so your weapon stays aligned. It requires an active Grounded camera and yields to fixed grips, vehicles, scripted cameras and menus. Movement, the torso target and the existing stabilization settings stay the same. In the logs, `viewForwardMm` is the extra clearance applied on that update.

### Desktop Camera

Leave **Desktop mirror** and **Stabilized desktop viewer** on. The viewer reconstructs a single picture from both rendered eyes using each eye’s depth. It runs in the existing game window with a 60 fps mirror cap. This affects the monitor only. Menus retain their usual mirror view. Headset-only overlays may be absent.

| Desktop Camera control | Default | Adjustment |
| --- | --- | --- |
| Desktop mirror | On | Show the camera in the existing game window. |
| Stabilized desktop viewer | On | Turn off to compare with the original desktop mirror. |
| Desktop camera source | Dual eye (centered) | Choose a centered dual view, wide right or left eye, or centered single eye. |
| Desktop smoothing | 50% | Use 0–100%. Higher values follow turns more slowly. |
| Desktop horizontal FOV | 100° | Request 50–120°. The available image and smoothing margin set the limit. |
| Desktop running blur | 55% | Blur passing scenery as you move. Try 70% for stronger streaks when sprinting. |
| Desktop object blur | 35% | Blur moving surfaces with valid object vectors. Try zero to isolate scenery motion. |
| Desktop turn blur | 0% | Try 20% for a softer edge during pans. |
| Level desktop horizon | Off | Turn on to reduce roll within the available image. |
| Desktop 16:9 framing | On | Fit widescreen inside the window with black bars as needed. Turn off to fill the window. |
| Follow aim point | On | Protect the active 3D gun, bow or grapple target. Disable for fixed focus. |
| Focus X | 50% | Set the manual position from left to right, 0–100%. |
| Focus Y | 50% | Set the manual position from top to bottom, 0–100%. |
| Clear radius | 7.5% | Set the sharp circle around the focus, 0–50% of picture height. |
| Fade width | 34.5% | Increase blur gradually across 0–100% of picture height. Zero gives a hard edge. |

**16:9 framing** fits the delivered image once. A 2560 × 1440 window uses the full frame. A 4992 × 2688 stereo-sized capture with a 2496 × 2688 client uses narrow side bars. Turn framing off to fill the output at its native aspect.

**Framing.** Dual eye keeps the center aligned with the headset’s forward axis and uses each eye’s outer edge. The two wide single-eye options can shift toward the selected side. Centered single eye uses the right eye with a narrower crop. When the game supplies an incomplete pair, mismatched depth or alternate-eye rendering, dual eye falls back to that centered crop. The original mirror remains available if the shader cannot run.

**Blur focus.** To place the sharp area yourself, turn off **Follow aim point**. Try **Focus X 50%** and **Focus Y 60%** for a point just below center. These coordinates exclude the black bars. They also apply whenever there is no usable on-screen aim target. The launcher preview shows the manual position. The inner circle stays sharp and the outer circle marks full blur. Set both radius and fade to zero to remove the protected area. These controls apply to turn, running and object blur.

**Motion.** Running blur uses depth and camera travel. Object blur uses the motion vectors supplied to the upscaler. Both fade near your hands and pause when their inputs are missing. Turn blur works independently. To avoid the extra depth and vector copies, choose a single-eye mode and set running and object blur to zero.

**Check a recording.** Face a doorframe, sprint past it, then pan across the scene with a weapon raised. Check for double edges on nearby hands and railings. Reopen Desktop Camera after gameplay to see the last source, effective FOV and focus mode. Look for `[VIEWER24]` with `dual=1` and `effectiveHFov=100.00` in `dlvr_ovr2xr.log` when the full view fits. The 30-second summary counts dual-eye and motion-blurred draws separately.

## Reach and holsters

Open **VR Comfort** and look for the reach and holster controls. These four settings are available in Basic mode. Choose **Show advanced settings** in the launcher or press **Basic +** in the headset for the full set of turning, body, camera and diagnostic controls. The two menus share this preference. If Body Position Lock has conflicting settings, the headset menu explains what to change. Hiding an option leaves its value in effect.

- **Free hand reach** lets a calibrated shoulder move up to 2 cm near full extension when the empty hand would otherwise fall short. Requires Independent VR torso.
- **Climbing reach** allows up to 2 cm on verified native ledge holds. It leaves hand-pinned physical climbing, ladders, ropes and ziplines alone. Both reach controls work with calibrated arm fit. The larger of the applicable reach allowance and your Rigging shoulder follow setting wins. Zero restores the previous allowance.
- **Holster entry vibration** starts at 50% of the previous light pulse. Set it to 0% to mute entry while retaining action feedback, or 100% for the previous strength. The master Holster pulse strength still applies.
- **Holster entry delay** starts at 80 ms. Passing through a zone quickly or gripping before the timer expires cancels the light pulse. Grabbing, selecting items and confirming actions stay immediate. Set the delay to 0 ms for instant entry feedback.

To compare, reach forward with an empty hand, hang from a ledge and sweep past the ammo pouch before deliberately reaching into it. Check that a quick squeeze still works. To return to Build 19 settings for these tests, use 0 cm for both reach controls, 100% vibration and 0 ms delay.

## Crouching and sliding

With **Body Position Lock** on, the visible torso eases back toward the game animation when a crouch or slide exit folds the chest sharply. The jacket can move off center temporarily if the spine cannot bend far enough. **Body alignment recovery** and **Position lock recovery** both start at 120 ms and run in parallel. **Crouch transition** controls the camera separately.

## Body Position Lock

**Body Position Lock** starts on. It centers the visible hips relative to the walk origin and aims the chest at one position behind your eyes. Moving the stick left, right, forward or backward and releasing it all use the same target. The body follows the corrected eye position before the extra forward offset. It never supplies the camera position or rotation.

- **Side-to-side centering** and **Forward/back centering** start at **100%**. Reduce either one to keep some of the original movement on that axis. Zero leaves that axis with the Build 17 fit.
- **Chest distance** starts at **18 cm**. Increase it if the jacket is too close. Reduce it if the torso feels too far behind you. Zero targets the eye line and can bring clothing into view.
- **Position lock recovery** starts at **120 ms**. It eases the lock back in after interruptions. Setting it to zero removes this delay. Body alignment recovery and the grounded camera transition run in parallel and can still limit the return speed.

Use **Independent VR torso**, **Grounded camera** and **Camera animation lock** with **Independent eye position** off. Start with **Body Alignment Strength** and **Camera stabilization** at 100%, **Body Lock** on and **Body Lock lean limit** at 0 cm. You can still allow lean. The chest can follow the eye only as far as the spine can bend. To compare with Build 17, turn off just **Body Position Lock**.

The leg animation stays active under the adjusted pelvis. The extra hip correction is limited to 18 cm, and the spine bend stays within 25°. Crouching reduces the correction and leaves the pelvis free at full crouch. Grabs, climbing and vaulting take priority. Extreme poses can still move the jacket off center.

## Spine, jumps and weapons

- **Spine rotation sharing** spreads 65% of the remaining turn over three spine joints. The upper chest finishes the turn. The final chest heading stays the same.
- **Chest position stability** acts on the unlocked portion of each axis. It reduces sideways jacket motion when you look down and eases the return toward your eyes over 80 ms. Clearance responds immediately when the jacket moves too close. At full crouch, 65% of the standing clearance correction remains available. Set this control to zero to restore the previous crouch behavior.
- **Jump takeoff blend** eases the torso correction out over 120 ms on ordinary jumps. **Body alignment recovery** controls the return on landing. Vaults, kicks, dodges, climbing and fixed grabs retain game control.
- **Weapon shoulder reach** lets the shoulder move up to 4 cm toward a one-handed weapon at full extension. If you already set **Rigging → Arm fit → Shoulder follows a full reach**, the larger allowance applies. They do not add together. A reach beyond the calibrated arm length plus that allowance can still fall short.
- **Steady weapon elbow** discourages large swivels that recover only a few millimetres near full extension. The solver still uses the smallest turn that clears both limits when one exists.

Both weapon options require calibrated arm fit, a free weapon arm and a supported one-handed knife, stick, pipe or pistol.

## Independent VR torso

The torso follows horizontal head turns. If you look 45° left and your character has already turned 30°, the torso supplies the remaining 15°. The default spine limit is 35° relative to the hips. During free movement the visible pelvis can carry the excess until the character catches up. The arm solver uses the turned shoulders and chest axes while keeping the original head and controller anchors.

Open **VR Comfort** in the launcher or headset. Keep **Body Alignment Strength** at 100% for the first comparison. At 0% it disables the entire alignment pass.

- **Independent VR torso** starts on. Switch it off to compare Build 15 body alignment with your current movement settings.
- **Torso follows headset (%)** starts at 100%. Reduce it to follow less of the angle left between your head and body.
- **Torso deadzone (degrees)** and **Torso smoothing (ms)** start at zero for immediate tracking. Raise the deadzone for small glances or add smoothing for a slower response.
- **Maximum spine twist (degrees)** limits the turn between the chest and hips. **Upright torso stabilization** keeps the chest upright as you look down or tilt your head.
- **Lock torso during fixed grabs** starts on. Turning it off permits only a visual twist during supported stationary interactions with a lid, switch or socketed fuse on foot. The character's facing stays locked. Climbing, ladders and game-controlled actions always retain control.

## Looking down and turning

These **VR Comfort** settings address body movement when looking down. Start with **Body Alignment Strength** at **100%**.

- **Direct pelvis follow** starts on. During free on-foot head turns, your local character can skip the game's delayed hip turn and catch-up step. This option works with the stick centered or moving. Fixed grabs, climb animations and special actions retain control.
- **Hip centering** starts at **100%**. It compensates for the neck pivot offset that can make the hips seem closer or farther away as you turn. The visual shift is limited to 10 cm. This requires the neck pivot to be enabled.
- **Chest clearance** starts at **18 cm**. It applies to the unlocked portion of forward/back motion. With 100% forward/back centering, **Chest distance** takes over. When you look down, the upper body can bend away to keep the chest behind your eyes. The setting measures the horizontal distance to the chest bone along the body’s forward direction. The bend stops at 25 degrees, so some clothing or weapon poses may still enter view.

Hip centering and chest clearance use **Grounded camera** with **Body Lock** on and **0 cm** lean. Stand upright and look level for a moment after loading. Hip centering fades out as you crouch. Chest position stability can keep part of the clearance correction active. They leave the tracked camera, controller targets and collision position alone. For a Build 13 comparison, switch **Independent VR torso** and **Direct pelvis follow** off and set both sliders to zero.

## Body alignment and calibration

**Body alignment recovery** eases the visible body back in over **120 ms** after climbing or losing ground contact. **Body Lock** controls physical steps. **Weapon body follow** and **Unified body heading** control the holsters.

- **Reuse standing calibration** lets Grounded camera use a compatible standing offset from the same session after respawning. A fresh measurement gradually replaces it.
- **Body fit while calibrating** allows hip centering and chest clearance on solid ground before the first standing measurement.
- **Parkour transition** eases camera stabilization out on takeoff and back in after landing or climbing. It starts at 150 ms. Fixed grabs and scripted camera control take priority.

## Camera and movement

- **Grounded camera** keeps a calibrated horizontal eye position when the torso rotates under your view. Looking down with a weapon equipped can move the animated eye far enough to exceed the earlier 25 cm correction limit. Horizontal and vertical corrections now have separate bounds. Body Lock's lean limit is independent.
- **Forward smoothing** and **Strafe and reverse smoothing** compare each step with four recent steps in the same direction. They reduce uneven travel past nearby walls. The correction is limited to 6 mm along your current direction of travel and clears on stops, reversals and sharp turns.
- **Crouch transition** starts at 100 ms. The grounded camera keeps horizontal stabilization through normal crouches. It eases out the standing height correction while the game lowers the character, then eases it back in when you stand up. Physical head tracking remains live. Climbing, fixed grabs and scripted cameras still take priority.

After loading, stand still on level ground and look straight ahead with the movement stick released for a second. The camera needs about 0.2 seconds of steady standing samples. Keep **Grounded camera** on and **Independent eye position** off for these changes.

## Install or upgrade

Extract the entire ZIP to a new folder outside the game. Open **Build24.exe**. Keep the folder for rollback. If you saw a PowerShell error in the earlier ZIP, you can start here.

| Starting point | Steps |
| --- | --- |
| Already on stock 1.2.7 or Builds 01 to 23 | Leave the launcher in VR mode. If the last launch was flat, use **Launch in VR** and quit first. Close the launcher and the game. Choose **Apply Build 24** and select **DyingLightGame.exe**. |
| First VR installation | Choose **Set up 1.2.7**. It checks the official files against their release hashes and opens the launcher. Choose **Install** and run in VR once. Close the game and launcher, then choose **Apply Build 24** and select **DyingLightGame.exe**. |
| Friend playing on a monitor | Choose **Set up 1.2.7**, choose **Install**, then **Launch Flat**. Skip **Apply Build 24**. If already on 1.2.7, use Launch Flat directly. |

Leave **Reset VR Comfort, HUD angle and Desktop Camera to Build 24 defaults** unchecked to keep saved values. Checking the box resets HUD follow angle, eye clearance, desktop viewer settings, reach, holster entry, animation, movement, camera and diagnostic settings while keeping your crouch angle and stair setting. Upgrades from either Build 09 release switch **Independent eye position** off once.

After installation, choose **Open launcher** and use **Launch in VR**. A modified installation is expected. Skip Repair and Update while using Build 24. They can replace the custom layer. The launcher may offer newer upstream releases.

**After Repair** in the official 1.2.7 launcher, close the game and launcher in VR mode. Run **Apply Build 24** again. The installer verifies the restored stock layer against the original backup and the 1.2.7 release record before reapplying. It keeps a separate snapshot in the dlvr folder. If the backup is incomplete, the DLL is unknown or the official version has changed, stop and preserve that folder for recovery.

**Co-op** requires the same 1.2.7 mod data on each PC. Have the VR player host a private session and invite the friend. Use the same ZIP on both VR PCs. For tracked arms, enable **Show my arms to co-op players**. Match the build ID in **Co-op.txt** to the current `[COOPNET] INSTALLED` line in each VR player's `dlvr_ovr2xr.log`. Two copies can both show 1.2.7 in the launcher while running different VR layers. Test a wave with each hand, a ledge grab and a reconnect. A flat player can skip the VR pose check. The 1.2.7 Launch Flat mode uses its own controls and co-op files. An unmodded game or 1.2.6 cannot join. See the [original release notes](https://github.com/bymodify-ux/Dying-Light-VR/releases/tag/1.2.7).

**Rollback** — close the game and launcher in VR mode and choose **Restore 1.2.7**. Select **DyingLightGame.exe** and confirm. It restores your pre-patch 1.2.7 DLL, settings, schema and bindings from dlvr/PhysicalTurning-127-backup. Restore before uninstalling the official mod. Uninstall can remove the dlvr folder and its backups. Save later edits separately first. Upgrades from Builds 01 through 22 preserve your original 1.2.7 backup and keep a separate snapshot of the previous build in the dlvr folder.

## Running in corridors

Start with **Movement direction deadzone** at 5°. Press forward and glance a few degrees left or right. Your view follows immediately while your travel heading stays steady. Looking past the threshold starts a turn that catches up to where you look. Releasing the stick resets travel to the body heading. Strafing, diagonals and reverse still work.

If looking around pulls you toward a wall, try 8° or 10° for movement direction while leaving walking and sprinting at 5°. **Four-direction stick assist** corrects thumbstick drift near each primary direction. It does not filter head turns. A movement direction setting of 0° uses the body's deadzone and follow timing.

## Standing turns and fixed grips

Start with **Standing deadzone** at **5°** and **Standing catch-up** at **30 ms**. A glance inside 5° leaves your character’s facing unchanged. The visible torso can still turn with the headset. Turn 15° and the character follows the full 15°. Lower the time for a quicker response. Zero ms is instant. A zero standing deadzone lets the body follow even small turns. The 40° maximum head-to-body angle still applies during ordinary movement.

A confirmed grab on a ledge, wall, ladder, pipe, rope, zipline, lid, switch handle or socketed fuse pauses head-driven body turns. Your headset remains free to look around. The pause lasts through hand changes until the last grip releases and the game gives you control again. Large turns ease back in. The game still controls scripted movement, including pulling yourself up. Reaching near something, pressing an empty grip, carrying loose loot or holding a weapon leaves turning available.

The character’s facing lock works independently of **Body Lock** and **Lock torso during fixed grabs**. Stick turning remains disabled.

**Unified body heading** aligns the holster rings and grab zones with the body when empty-handed, including fists. **Weapon body follow** does the same when an item is held in either hand. Disable either setting to use the original holster estimate for that condition.

**Look-down stabilization** starts at 65° below level. The headset’s right axis helps stabilize body and travel direction when looking down. Your view keeps the full headset rotation. Set this to 0° to compare.

## Camera animation lock

In **VR Comfort**, turn **Camera animation lock** on and set **Camera stabilization** to **100%**, **Head bob retained** to **0%** and **Sway retained** to **0%**. These are the defaults. The optional installer profile resets these percentages.

Grounded camera needs **Camera animation lock** on, **Independent eye position** off and either **Body Lock** on or **Roomscale** off. Physical Roomscale walking with Body Lock off uses the earlier animation lock so real steps can move the player. Head rotation, vertical tracking and the selected lean limit stay active.

| Grounded camera | Independent eye position | Camera path with animation lock and Body Lock on |
| --- | --- | --- |
| On | Off | Grounded camera with calibration, crouch and parkour transitions |
| Off | Off | Earlier spine and eye lock |
| Either | On | Build 09 independent eye position |

**Crouch transition** controls only the vertical animation correction during a grounded crouch or stand. Set it to 0 ms for an immediate change. It leaves your crouch detection threshold and body turning settings alone.

**Camera lock continuity** sets how long the lock can cover brief changes in walking state when the movement data is valid. It starts at 80 ms. Set it to zero to disable this allowance. Jumps, climbs and drops still use the game's travel.

With animation lock active, **Forward smoothing** and **Strafe and reverse smoothing** act on the horizontal walk origin. Each applies up to 6 mm of correction to the view and hand anchor. Each leaves the player's path and tracked pose unchanged. Camera stabilization scales this correction. Compare 100% and 0% on level ground while moving left, right and backward past a doorframe.

In the log, `[BODYTURN]` compares changes in commanded body heading and model orientation. `[STRAFE]` reports valid writes by direction and peak horizontal correction. For camera interruptions, direction 0 means idle or unavailable, 1 forward, 2 left, 3 right and 4 reverse.

To compare the camera paths, keep Body Lock and animation lock on, leave Independent eye position off and change only **Grounded camera**. Give the camera time to calibrate after enabling it. Run the same route at the same speed. Note whether a shake is visible in the headset, the monitor mirror or both.

In `dlvr_ovr2xr.log`, `[CAMLOCK_EVENT]` records pauses, resets and new references. `[CAMLOCK]` measures the internal animation correction. The final view also includes tracking, travel and elevation changes. Two camera writes can occur in one frame, so skipped writes do not count dropped frames. `[WALKLOOK]` reports the maximum angle between your view and travel heading.

## Body Lock

Enable **Body Lock** in **VR Comfort** to show **Body Lock lean limit (cm)**. The slider works live in the headset and in the launcher with the game closed. It starts at 0 cm and adjusts in 1 cm steps. Upgrading preserves your Body Lock choice.

The layer also cancels tiny residual horizontal offsets in the reported pose at 0 cm on foot. To try **0 cm**, sit or stand centered, then move the slider all the way left. Horizontal leaning no longer moves the view away from the body. Your view still rotates with your head, including the natural movement of your eyes around the neck pivot, and you can still crouch. If you want some give, compare 5 and 10 cm. Changing the limit while leaning can shift the view.

- **On** keeps your feet in place during physical steps. The left stick still moves your character. Head turning, physical crouching and hand tracking remain active. The slider limits horizontal lean in every direction. The stick no longer pulls your view back to center.
- **Off** brings back your saved **Roomscale** choice. If Roomscale is enabled, return within 5 cm of center after unlocking to resume physical walking. This prevents a held lean becoming an unexpected step. With Roomscale disabled, the usual gradual recentering during stick movement resumes.
- The lock affects physical steps only. It leaves climbing, falling, scripted movement and collisions to the game.

## VR Comfort

Hold both thumbstick clicks for two seconds in VR. Open **VR Comfort** in the headset or use the launcher's VR Comfort tab while the game is closed.

| Control | Default | Range |
| --- | --- | --- |
| Eye forward | 15 mm | 0–40 mm |
| Body Lock | On | On or off |
| Body Lock lean limit | 0 cm | 0–25 cm |
| Body Alignment Strength | 100% | 0–100% |
| Body alignment recovery | 120 ms | 0–250 ms |
| Independent VR torso | On | On or off |
| Torso follows headset (%) | 100% | 0–100% |
| Torso deadzone (degrees) | 0° | 0–40° |
| Torso smoothing (ms) | 0 ms | 0–250 ms |
| Maximum spine twist (degrees) | 35° | 0–70° |
| Upright torso stabilization | On | On or off |
| Lock torso during fixed grabs | On | On or off |
| Body Position Lock | On | On or off |
| Side-to-side centering | 100% | 0–100% |
| Forward/back centering | 100% | 0–100% |
| Chest distance | 18 cm | 0–25 cm |
| Position lock recovery | 120 ms | 0–500 ms |
| Spine rotation sharing | 65% | 0–100% |
| Chest position stability | 80 ms | 0–250 ms |
| Jump takeoff blend | 120 ms | 0–300 ms |
| Weapon shoulder reach | 4 cm | 0–10 cm |
| Steady weapon elbow | On | On or off |
| Free hand reach | 2 cm | 0–6 cm |
| Climbing reach | 2 cm | 0–6 cm |
| Holster entry vibration | 50% | 0–100% |
| Holster entry delay | 80 ms | 0–300 ms |
| Direct pelvis follow | On | On or off |
| Hip centering | 100% | 0–100% |
| Chest clearance | 18 cm | 0–25 cm |
| Body fit while calibrating | On | On or off |
| Standing deadzone | 5° | 0–40° |
| Standing catch-up | 30 ms | 0–250 ms |
| Walking deadzone | 5° | 0–40° |
| Sprinting deadzone | 5° | 0–40° |
| Crouching deadzone | 12° | 0–40° |
| Walking catch-up | 60 ms | 0–250 ms |
| Sprint catch-up | 60 ms | 0–250 ms |
| Movement direction deadzone | 5° | 0–30° |
| Four-direction stick assist | 15° | 0–20° |
| Strafe and reverse smoothing | 100% | 0–100% |
| Forward smoothing | 100% | 0–100% |
| Unified body heading | On | On or off |
| Weapon body follow | On | On or off |
| Look-down stabilization | 65° | 0–75° |
| Reuse standing calibration | On | On or off |
| Grounded camera | On | On or off |
| Independent eye position | Off | On or off |
| Camera lock continuity | 80 ms | 0–150 ms |
| Parkour transition | 150 ms | 0–300 ms |
| Crouch transition | 100 ms | 0–250 ms |
| Log correction changes | On | On or off |
| Record movement diagnostics | Off | On or off |
| Camera animation lock | On | On or off |
| Camera stabilization | 100% | 0–100% |
| Head bob retained | 0% | 0–100% |
| Sway retained | 0% | 0–100% |
| Allow forced camera turns | Off | On or off |
| Smooth stairs | On | On or off |

Your head controls the view. Cross the walking or sprinting angle to turn your body. The movement direction angle separately controls the direction of travel. Catch-up is a time constant. After one time constant the body has covered about 63% of the turn. Zero gives immediate alignment. Crouching uses its own deadzone with standing catch-up when stationary and walking catch-up when moving. Stick assist works in all four primary directions on foot. Stick turning remains disabled.

With **Camera animation lock** off, camera stabilization reduces short spine oscillations. With either setting, camera stabilization also eases small stair impulses when **Smooth stairs** is on. Setting **Camera stabilization** to zero bypasses both camera filters and the yaw hold. At full strength, enable **Allow forced camera turns** to compare native traversal turns. The hold covers recognized gameplay events such as a wall kick, zipline or stagger on the normal camera path. Vehicles, scripted cameras, dialogues, and cutscenes keep their own behavior. For cinematics, use the existing **Cutscenes on a screen** option.

## Compare body alignment

Stand on level ground with room to turn. Equip a pipe, release the stick, look down and turn about 90° each way. Pause, then strafe left and right. Check whether your torso stays under you when you stop, whether your hands still line up with the controllers and whether a nearby doorframe stays steady. Then look down while crouching, back up diagonally with the pipe extended, and repeat a short jump. Repeat with only **Body Position Lock** switched off. Test each of the four stick directions separately and pause for a second each time you release the stick. Leave **Body Alignment Strength** at 100% and keep the same camera settings for both runs.

## Other checks

1. Turn again with empty hands. Crouch and stand once with the button and once physically. Recenter with your hands still and check for an unintended attack.
2. Start and stop in a straight corridor. Sprint, strafe both ways, then back up. Cross a curb, climb stairs, jump and land. Try a kick, stop and run again. Check for a sudden camera shift as you return to walking.
3. Grab a ledge before the body finishes turning. Look over each shoulder, add the second hand and release one hand at a time. The view should stay free while the body waits for the last release. Compare with a two-handed weapon. The log records fixed grips under `[GRABTURN]`.
4. Compare a small lean at 0 cm and 5 cm with Body Lock on. Check that your feet stay put and crouching still works. Switch Body Lock off and return to center to test physical walking if Roomscale is enabled.
5. Restart to verify settings persist. For co-op, try a private session and check that each player can see the other move and turn.

## Checking torso and camera motion

**Log correction changes** records the reason for a skipped pose even with detailed recording off. For example, `chest-tilt` means the chest was too tilted to level safely, `hip-angle` and `chest-angle` identify large heading differences, and `jump-air` means the ordinary jump has handed control back to the game. A `rollback` means the pose could not be applied or verified. Watch `jump`, `gain`, `sharedDeg` and `dampMm` for jump status, visual blend weight, shared turn and requested chest damping. The normal log also samples direction changes and the resting pose roughly 300 ms after returning to idle.

In `[CORRECTION21]`, `duck` runs from 0 while standing to 1 at full crouch. A negative value means no crouch sample was available. During recovery, `guard` identifies the limiting check, including `chest-tilt`, `spine-rise`, `spine-length` or `eye-height`. The current pose limits are `tiltLimit` for the whole torso and `fitLimit` for positioning. A limit of zero hands that correction back to the animation. A limit of one allows the usual recovery and tracking checks to determine the strength.

In `[CORRECTION21]`, look for `settled=1` and `measured=1` after stopping. Compare `chestLeftMm` and `chestBackMm` across all four directions. With the default settings, a standing pose at full strength (`posGain=1`) targets 0 mm sideways and 180 mm behind the body fit reference. Add the horizontal offset in `viewForwardMm` for the final eye position when looking straight ahead. `posLimited=1` marks the pelvis or bend limit. `eyeLeftMm` and `eyeForwardMm` measure the corrected eye relative to the walk origin along the same horizontal axes. These values describe the verified game update. The final rendered frame can arrive later.

For pipe swings compare the right and left `HANDGAP` summaries. Each shows how far the rendered palm was from the controller grip in millimetres. `REACH` groups samples where the virtual arm could not reach its target.

Turn on **VR Comfort → Record movement diagnostics** for a short comparison. In `dlvr_ovr2xr.log`, check `[MOTION21]` for `torso=1` or `torso=0`. Compare `headTarget` (stabilized headset heading in world space) with `bodyTarget` and `alignAfter` on the same update. The fields `spineTwist`, `hipAssist`, `uprightDeg` and `armDelta` show the spine, visible pelvis, upright and arm adjustments. These angles are in degrees.

With **Log correction changes** enabled, check `[CORRECTION21]` in `dlvr_ovr2xr.log`. The `source` field changes from `waiting` to `reused` on a compatible respawn, then to `refining` and `measured` after a steady standing sample. A first calibration goes straight from `waiting` to `measured`. The `phase` field shows when the camera is easing in or out. Check `mode` for interruptions and `body` for the result of the visual correction.

A value of `fit=1` means the camera supplied a current pose. The `hips`, `chest` and `yaw` flags report applied changes after pose verification. `clearanceMm` is the additional chest clearance achieved on that update. `direct=1` means a native delay was overridden. The game can also turn directly on its own. The five-second `[CORRECTION21_SUM]` fields `freeReach` and `climbReach` count individual arm solves that used extra shoulder travel. Check `[HANDGAP R]` and `[HANDGAP L]` for the remaining gaps. Other counts include updates with a reused reference and successful hip or chest changes before measurement (`early`).

For body turns, `[BODYALIGN]` counts corrections, skips and rollbacks every five seconds. With diagnostics on, `[MOTION21]` shows the reason in `align`. On corrected frames, compare `alignTarget`, `alignBefore`, `alignApplied` and `alignAfter` in degrees. A fixed grip or its release can pause correction.

Check `pelvisCalls`, `pelvisAllowed` and `pelvisDirect` during a standing turn looking down. These count the native checks, requests to delay a turn and requests overridden in the local update. When `pelvisYawValid` is 1, compare `pelvisYaw` with `chestYaw` to see whether the hips turned with the upper body. The feet can still step independently. `centerX` and `centerZ` give the visual hip offset in world metres. `bend` measures the spine adjustment in degrees.

Compare `viewYaw`, `steerYaw` and `body` to separate headset direction, look-down stabilization and body follow during the same turn update. These angles use the headset coordinate system. The chest and alignment angles use world coordinates. `alignContact` marks a matched contact during a ground interruption and `alignGain` records the correction weight. For the pelvis, left foot and right foot, add each offset to `root` to obtain its world position. Use a reading only if its bit in `lowerMask` is set (1 for pelvis, 2 for left foot, 4 for right foot).

Standing still briefly and then jumping makes it easier to match video to the log. Include a straight run, an uneven surface and a stop. Turn recording off after the test and collect the launcher logs before opening the game again.

While enabled, `[MOTION21]` in dlvr_ovr2xr.log records the walk position, tracked movement, body heading, chest orientation, game camera, corrected eye position and latest rendered camera sample. `[FRAME21]` records frame timing in milliseconds. Match entries by `clock` and check `sampleTick` and `renderAge`. The motion trace also records the game crouch amount, transition progress, correction limit flag, local animation correction, horizontal stride offsets, game tick duration in seconds and travel direction. A standing-neutral event confirms calibration. The render sample can trail a player update. Note the video timestamp and active camera options with your report. Logging adds work and grows the local log, so leave it off during ordinary play.

The Windows build opens the installer window and exercises portable logic, installation, upgrade, rollback and launcher mode switches with a temporary game folder. In-headset comfort, interactions and live multiplayer still need playtesting.

Based on bymodify-ux/Dying-Light-VR at efbfbc90d2548c637d7b66f3c718dab5216b0180. See build.json for the source revision and checksums. Keep the GPL and third-party notices with the patch.
