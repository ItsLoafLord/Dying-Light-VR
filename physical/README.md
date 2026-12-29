# Dying Light VR 1.2.7 · Build 09

Unofficial Windows x64 VR layer for physical turning. The ZIP includes the original 1.2.7 launcher in **Launcher**. A first installation needs internet access to fetch the official data and runtime files. The Build 09 installer and custom DLL are unsigned. This installer uses Windows .NET Framework and requires no PowerShell scripts or changes to execution policy.

## New in Build 09

- **Unified body heading** aligns holsters with the body while empty-handed. **Weapon body follow** does the same while carrying an item in either hand. Fists count as empty. Both the displayed rings and grab zones stay at the calibrated angle while these options are active. Extend the weapon arm or support a weapon with the other hand without waiting for both hands to confirm a turn. Switching either option off restores the original holster estimate for that condition.
- **Look-down stabilization** starts at 55° below level. As you look down, the mod uses the headset’s right axis to stabilize body and travel direction. The full headset rotation still reaches your view. Use 0° to compare.
- **Independent eye position** subtracts the animated portion of each camera write while retaining the current headset position and neck arc. It uses **Camera animation lock**. With Body Lock off and Roomscale walking on, the earlier camera lock remains active to preserve physical steps.
- **Camera lock continuity** keeps correcting current poses through short walk-state changes on level ground. It requires valid player, walk, camera and position data. The default window is 80 ms. Zero restores the earlier pause behavior.
- **Forward smoothing** uses the same small correction as sideways and reverse travel. Both sliders start at 100%.
- **Record movement diagnostics** is off by default. Turn it on in gameplay to collect a 30-second sample for troubleshooting.

## Install or upgrade

Extract the entire ZIP to a new folder outside the game. Open **Build09.exe**. Keep the folder for rollback. If you saw a PowerShell error in the earlier ZIP, you can start here.

| Starting point | Steps |
| --- | --- |
| Already on stock 1.2.7 or Builds 01 to 08 | Leave the launcher in VR mode. If the last launch was flat, use **Launch in VR** and quit first. Close the launcher and the game. Choose **Apply Build 09** and select **DyingLightGame.exe**. |
| First VR installation | Choose **Set up 1.2.7**. It checks the official files against their release hashes and opens the launcher. Choose **Install** and run in VR once. Close the game and launcher, then choose **Apply Build 09** and select **DyingLightGame.exe**. |
| Friend playing on a monitor | Choose **Set up 1.2.7**, choose **Install**, then **Launch Flat**. Skip **Apply Build 09**. If already on 1.2.7, use Launch Flat directly. |

**Upgrading from Build 08?** Leave **Use Build 09 movement defaults** unchecked to keep saved values. New options already use the defaults in the table below. Checking it resets standing, walking, sprinting and direction settings, Body Lock and its lean limit, stick assist, smoothing, animation lock, stabilization, bob, sway, forced turns and the new options. It keeps your crouch angle and stair setting.

After installation, choose **Open launcher** and use **Launch in VR**. A modified installation is expected. Skip Repair and Update while using Build 09. They can replace the custom layer. The launcher may offer newer upstream releases.

Both players need the same 1.2.7 game data. Have the VR player host a private session and invite the friend. A second VR player can follow the same VR setup. The 1.2.7 Launch Flat mode uses its own controls and co-op files. An unmodded game or 1.2.6 cannot join. See the [original release notes](https://github.com/bymodify-ux/Dying-Light-VR/releases/tag/1.2.7).

**Rollback** — close the game and launcher in VR mode and choose **Restore 1.2.7**. Select **DyingLightGame.exe** and confirm. It restores your pre-patch 1.2.7 DLL, settings, schema and bindings from dlvr/PhysicalTurning-127-backup. Restore before uninstalling the official mod. Uninstall can remove the dlvr folder and its backups. Save later edits separately first. Upgrades from Builds 01 through 08 preserve your original 1.2.7 backup and keep a separate snapshot of the previous build in the dlvr folder.

## Running in corridors

Start with **Movement direction deadzone** at 5°. Press forward and glance a few degrees left or right. Your view follows immediately while your travel heading stays steady. Looking past the threshold starts a turn that catches up to where you look. Releasing the stick resets travel to the body heading. Strafing, diagonals and reverse still work.

If looking around pulls you toward a wall, try 8° or 10° for movement direction while leaving walking and sprinting at 5°. **Four-direction stick assist** corrects thumbstick drift near each primary direction. It does not filter head turns. A movement direction setting of 0° uses the body's deadzone and follow timing.

## Standing turns and fixed grips

Start with **Standing deadzone** at **5°** and **Standing catch-up** at **60 ms**. A glance inside 5° leaves the body still. Turn 15° and the body follows the full 15°. Lower the time for a quicker response. Zero ms is instant. A zero standing deadzone lets the body follow even small turns. The 40° maximum head-to-body angle still applies during ordinary movement.

A confirmed grab on a ledge, wall, ladder, pipe, rope, zipline, lid, switch handle or socketed fuse pauses head-driven body turns. Your headset remains free to look around. The pause lasts through hand changes until the last grip releases and the game gives you control again. Large turns ease back in. The game still controls scripted movement, including pulling yourself up. Reaching near something, pressing an empty grip, carrying loose loot or holding a weapon leaves turning available.

The grab lock is automatic and independent of **Body Lock**, which controls physical steps. No changes to stick turning, the game data or the co-op files.

## Camera animation lock

In **VR Comfort**, turn **Camera animation lock** on and set **Camera stabilization** to **100%**, **Head bob retained** to **0%** and **Sway retained** to **0%**. These are the defaults. The optional installer profile resets these percentages.

The lock holds the game's spine and eye offsets steady across standing, walking, sprinting and stopping on level ground. It applies the same correction to the hand anchor. It leaves your tracked head motion, physical turns and actual travel through the game intact. A missed sample can keep the reference for up to 160 ms. The game keeps control while reads are unavailable. On a valid return, the correction eases back over 100 ms. A change of player, physics body or posture, a large position jump, climbing or a long interruption clears the reference. The correction is capped at 25 cm. It does not freeze movement on stairs, in scripted scenes or during parkour.

With animation lock active, **Forward smoothing** and **Strafe and reverse smoothing** act on the horizontal walk origin. Each applies up to 6 mm of correction to the view and hand anchor. Each leaves the player's path and tracked pose unchanged. Camera stabilization scales this correction. Compare 100% and 0% on level ground while moving left, right and backward past a doorframe.

In the log, `[BODYTURN]` compares changes in commanded body heading and model orientation. `[STRAFE]` reports valid writes by direction and peak horizontal correction. For camera interruptions, direction 0 means idle or unavailable, 1 forward, 2 left, 3 right and 4 reverse.

For a comparison, keep Body Lock and the sliders unchanged. Watch a nearby doorframe while standing still, then sprint down a straight corridor and stop. Turn only **Camera animation lock** off for Build 04 smoothing and repeat. If a shake remains, note whether it is visible in the headset, the monitor mirror or both. In `dlvr_ovr2xr.log`, `[CAMLOCK_EVENT]` records why the lock paused, resumed, reset or chose a new reference. `[CAMLOCK]` reports the largest corrections and how much the corrected animation point moved between consecutive valid writes. These values exclude real head motion, travel and stairs. There can be two camera writes per frame. Skipped writes do not count dropped frames. `[WALKLOOK]` reports the maximum angle between your view and travel heading.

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
| Body Lock | On | On or off |
| Body Lock lean limit | 0 cm | 0–25 cm |
| Standing deadzone | 5° | 0–40° |
| Standing catch-up | 60 ms | 0–250 ms |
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
| Look-down stabilization | 55° | 0–75° |
| Independent eye position | On | On or off |
| Camera lock continuity | 80 ms | 0–150 ms |
| Record movement diagnostics | Off | On or off |
| Camera animation lock | On | On or off |
| Camera stabilization | 100% | 0–100% |
| Head bob retained | 0% | 0–100% |
| Sway retained | 0% | 0–100% |
| Allow forced camera turns | Off | On or off |
| Smooth stairs | On | On or off |

Your head controls the view. Cross the walking or sprinting angle to turn your body. The movement direction angle separately controls the direction of travel. Catch-up is a time constant. After one time constant the body has covered about 63% of the turn. Zero gives immediate alignment. Crouching uses its own deadzone with standing catch-up when stationary and walking catch-up when moving. Stick assist works in all four primary directions on foot. Stick turning remains disabled.

With the lock off, stabilization reduces short spine oscillations. With either setting, stabilization also eases small stair impulses when **Smooth stairs** is on. Zero strength bypasses both filters and the yaw hold. At full strength, enable **Allow forced camera turns** to compare native traversal turns. The hold covers recognized gameplay events such as a wall kick, zipline or stagger on the normal camera path. Vehicles, scripted cameras, dialogues, and cutscenes keep their own behavior. For cinematics, use the existing **Cutscenes on a screen** option.

## First check

Stand still and turn 90° with empty hands. Repeat with a pipe out, then while looking down, swinging and holding a two-handed weapon. Check the belt, torso and feet. Try the same turn while grabbing a fixed object, then after letting go.

To collect a sample, turn on **Record movement diagnostics** after loading. Reproduce the issue and collect logs before launching again. Toggle the setting off and on for another capture. The local log records [MOTION09] once per player update for up to 30 seconds. Head position is in tracking space. The root is in world space. Camera, chest and held item positions are relative to the root in world axes. The camera comes from the latest render sample and may be one update behind. The item mask indicates which placements succeeded. A zero mask means no placement was recorded that tick. Logging adds work, so leave it off outside a test.

Stand still and compare a 4° glance with a 15° turn at the default settings. Grab a ledge before the body finishes turning. Look over each shoulder, add the second hand, then release one hand at a time. Check that head tracking stays free and the body starts to follow only after release. Repeat on a pipe and try a two-handed weapon to check normal turning. The log records grip transitions under `[GRABTURN]` in `dlvr_ovr2xr.log`.

1. With Body Lock on, try a small sideways lean at 25 cm and again at 0 cm. Recenter between changes. Check that your feet stay put and turning, crouching and stick movement still work. Switch the lock off while leaning, then return to center and verify Roomscale walking resumes if enabled.
2. In a clear play space, face down a corridor, glance 4° to one side and start moving forward. Sprint through a corner. If glances still pull your line, try 8° for the movement direction deadzone. If your thumb causes drift, adjust Four-direction stick assist separately.
3. Compare a flat run and a staircase at 100% and 0% stabilization. Check leaning, crouching, jumping and landing. Try a zipline and check heading, hands and aiming on exit.
4. Verify your settings survive a restart. Then try a private session, including seeing one another turn and use menus.

The Windows build opens the installer window and exercises portable logic, installation, upgrade, rollback and launcher mode switches with a temporary game folder. In-headset comfort, interactions and live multiplayer still need playtesting.

Based on bymodify-ux/Dying-Light-VR at efbfbc90d2548c637d7b66f3c718dab5216b0180. See build.json for the source revision and checksums. Keep the GPL and third-party notices with the patch.
