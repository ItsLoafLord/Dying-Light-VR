# Dying Light VR 1.2.7 · Physical turning

This is an unofficial Windows x64 patch for an existing 1.2.7 installation. It replaces the VR layer and its launcher settings, leaves the stock launcher, bootstrap and game data in place, and preserves the other controller bindings. The DLL is unsigned.

## Install

1. Install the original [1.2.7 release](https://github.com/bymodify-ux/Dying-Light-VR/releases/tag/1.2.7), launch it in VR once, and close both the game and the launcher.
2. Extract the entire artifact outside the game directory. Keep this folder for rollback.
3. Run **Install.cmd** and paste the game folder containing DyingLightGame.exe. A backup goes in the game's dlvr/PhysicalTurning-127-backup folder.
4. Select **Launch in VR**. The launcher can report a modified installation. Repair or Update replaces the custom layer. Use **Restore.cmd** before changing builds. It restores your pre-install settings and bindings, including any previous turning preferences. Save later edits separately if you want to keep them.

## Steering

In the headset, hold both thumbstick clicks for two seconds and open **VR Comfort**. The four sliders are also in the launcher's VR Comfort tab. Each covers 0 to 40 degrees. At zero, the body tracks the headset directly.

| State | Default |
| --- | --- |
| Standing | 25° |
| Walking | 10° |
| Sprinting | 6° |
| Crouching | 12° |

While still, the body follows the amount you turn beyond the threshold. When moving, crossing it starts a turn that settles on your heading with a 0.10 s time constant. The view remains fully tracked. Crouch takes precedence. Stick yaw, snap, pipe view turning and stick orbit are disabled. Menus, wheel selection, lockpicking, kick, and steering the buggy retain their contextual inputs.

## First headset check

- In a clear tracked area, face down a corridor and hold forward. Glance a few degrees to either side. Check that your path stays straight.
- Sprint and turn physically through a corner. Straighten up and check that your path settles. Raise the sprint angle if glances still steer you, or lower it if the turn starts late.
- Try crouching, left-handed swap, pole grips, jump-offs, the selection wheel, lockpicking and both stick clicks. Verify a slider change survives a restart.
- The build tests cannot establish headset comfort, game compatibility or co-op behavior. Test solo first.

## Source

Based on bymodify-ux/Dying-Light-VR at efbfbc90d2548c637d7b66f3c718dab5216b0180. See build.json for the exact source revision and the branch's physical-turning workflow for the build steps. Keep the GPL and third-party notices with the patch.
