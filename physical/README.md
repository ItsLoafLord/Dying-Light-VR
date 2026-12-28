# Dying Light VR 1.2.7 · Build 04

Unofficial Windows x64 VR layer for physical turning. The ZIP includes the original 1.2.7 launcher in **Launcher**. A first installation needs internet access to fetch the official data and runtime files. The Build 04 installer and custom DLL are unsigned. This installer uses Windows .NET Framework and requires no PowerShell scripts or changes to execution policy.

## Install or upgrade

Extract the entire ZIP to a new folder outside the game. Open **Build04.exe**. Keep the folder for rollback. If you saw a PowerShell error in the earlier ZIP, you can start here.

| Starting point | Steps |
| --- | --- |
| Already on stock 1.2.7 or Builds 01 to 03 | Leave the launcher in VR mode. If the last launch was flat, use **Launch in VR** and quit first. Close the launcher and the game. Choose **Apply Build 04** and select **DyingLightGame.exe**. |
| First VR installation | Choose **Set up 1.2.7**. It checks the official files against their release hashes and opens the launcher. Choose **Install** and run in VR once. Close the game and launcher, then choose **Apply Build 04** and select **DyingLightGame.exe**. |
| Friend playing on a monitor | Choose **Set up 1.2.7**, choose **Install**, then **Launch Flat**. Skip **Apply Build 04**. If already on 1.2.7, use Launch Flat directly. |

After installation, choose **Open launcher** and use **Launch in VR**. A modified installation is expected. Skip Repair and Update while using Build 04. They can replace the custom layer. The launcher may offer newer upstream releases.

Both players need the same 1.2.7 game data. Have the VR player host a private session and invite the friend. A second VR player can follow the same VR setup. The 1.2.7 Launch Flat mode uses its own controls and co-op files. An unmodded game or 1.2.6 cannot join. See the [original release notes](https://github.com/bymodify-ux/Dying-Light-VR/releases/tag/1.2.7).

**Rollback** — close the game and launcher in VR mode and choose **Restore 1.2.7**. Select **DyingLightGame.exe** and confirm. It restores your pre-patch 1.2.7 DLL, settings, schema and bindings from dlvr/PhysicalTurning-127-backup. Restore before uninstalling the official mod. Uninstall can remove the dlvr folder and its backups. Save later edits separately first. The direct upgrade from Build 01, either Build 02 package or Build 03 preserves your current settings, your original 1.2.7 backup and a separate snapshot of the previous build in the dlvr folder.

## Body Lock

Enable **Body Lock** in **VR Comfort** to show **Body Lock lean limit (cm)**. The slider works live in the headset and in the launcher with the game closed. It starts at 25 cm and adjusts in 1 cm steps. Upgrading preserves your Body Lock choice.

To try **0 cm**, sit or stand centered, then move the slider all the way left. Horizontal leaning no longer moves the view away from the body. Your view still rotates with your head, including the natural movement of your eyes around the neck pivot, and you can still crouch. If you want some give, compare 5 and 10 cm. Changing the limit while leaning can shift the view.

- **On** keeps your feet in place during physical steps. The left stick still moves your character. Head turning, physical crouching and hand tracking remain active. The slider limits horizontal lean in every direction. The stick no longer pulls your view back to center.
- **Off** brings back your saved **Roomscale** choice. If Roomscale is enabled, return within 5 cm of center after unlocking to resume physical walking. This prevents a held lean becoming an unexpected step. With Roomscale disabled, the usual gradual recentering during stick movement resumes.
- The lock affects physical steps only. It leaves climbing, falling, scripted movement and collisions to the game.

## VR Comfort

Hold both thumbstick clicks for two seconds in VR. Open **VR Comfort** in the headset or use the launcher's VR Comfort tab while the game is closed.

| Control | Default | Range |
| --- | --- | --- |
| Body Lock | Off | On or off |
| Body Lock lean limit | 25 cm | 0–25 cm |
| Standing deadzone | 25° | 0–40° |
| Walking deadzone | 10° | 0–40° |
| Sprinting deadzone | 6° | 0–40° |
| Crouching deadzone | 12° | 0–40° |
| Walking catch-up | 80 ms | 0–250 ms |
| Sprint catch-up | 60 ms | 0–250 ms |
| Straight ahead | 8° | 0–20° |
| Camera stabilization | 100% | 0–100% |
| Head bob retained | 0% | 0–100% |
| Sway retained | 0% | 0–100% |
| Allow forced camera turns | Off | On or off |
| Smooth stairs | On | On or off |

Your head controls the view. A glance inside the active angle keeps your path straight, including on the first stride. Cross the moving deadzone to start a turn that settles under your head. Catch-up is a time constant. After one time constant the body has covered about 63% of the turn. Zero gives immediate alignment. Crouching takes priority and uses walking catch-up. The straight-ahead cone affects near-forward movement on foot. Stick turning remains disabled.

Stabilization reduces short spine oscillations during ordinary grounded travel and eases small stair impulses. Hands receive the same correction. Zero strength bypasses these filters and the new yaw hold. At full strength, enable **Allow forced camera turns** to compare native traversal turns. The hold covers recognized gameplay events such as a wall kick, zipline or stagger on the normal camera path. Vehicles, scripted cameras, dialogues, and cutscenes keep their own behavior. For cinematics, use the existing **Cutscenes on a screen** option.

## First check

1. With Body Lock on, try a small sideways lean at 25 cm and again at 0 cm. Recenter between changes. Check that your feet stay put and turning, crouching and stick movement still work. Switch the lock off while leaning, then return to center and verify Roomscale walking resumes if enabled.
2. In a clear play space, face down a corridor, glance 4° to one side and start moving forward. Sprint through a corner. If glances still pull your line, try 8° for the sprint deadzone. If your thumb causes drift, raise Straight ahead separately.
3. Compare a flat run and a staircase at 100% and 0% stabilization. Check leaning, crouching, jumping and landing. Try a zipline and check heading, hands and aiming on exit.
4. Verify your settings survive a restart. Then try a private session, including seeing one another turn and use menus.

CI opens the installer window and exercises portable logic, installation, upgrade, rollback and launcher mode switches with a temporary game folder. In-headset comfort, interactions and live multiplayer still need playtesting.

Based on bymodify-ux/Dying-Light-VR at efbfbc90d2548c637d7b66f3c718dab5216b0180. See build.json for the source revision and checksums. Keep the GPL and third-party notices with the patch.
