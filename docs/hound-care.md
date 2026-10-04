<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Your hound and wardrobe

Every five powered-on minutes without an earned meal lowers fullness by **3** and mood by **2**, down to zero. A meal restarts that timer. Power-off time is not counted; stopping sniffing shows the sleeping hound while needs continue to decay. At **25 or below** in either stat, the hound has droopy eyes, animated tears and a slow head movement instead of its usual patrol. Low bars turn amber.

Meals add fullness/mood by confidence: **20/15** for high, **14/12** for medium and **6/6** for enabled low-confidence feeding. An earned meal lifts critical needs to at least **35 fullness / 40 mood**, capped at 100, so one snack can cheer the hound up. The existing identity/category/global meal cooldowns and XP rules still apply; an ordinary repeated alert does not feed the dog. Petting adds 2 mood without filling its belly.

The eating sequence ends in happy hops for about four seconds. Reduced animation uses still sad/happy poses without jumping; Stop keeps the sleeping Zs. Demo hunger and mood are separate from saved progress. In the local lab, use **Care for your hound → Hungry hound / Low mood**, then send a Flipper or Pineapple snack. **Wait 30 minutes** advances the simulator clock and applies real decay rules without changing hardware settings.

## Scent Book and outfits

Scent Book counts eligible emitted observations, including repeat updates, rather than unique devices. Informational Eddystone/Estimote/Kontakt clues do not add discoveries or unlock outfits. First/last times are manual UTC when available; unset times remain unknown. Statistics start when this feature is installed or progress is reset. Existing saves retain XP and earn eligible XP outfits, without inventing historical sightings. Evidence pages use the latest 32 RAM log entries; they may be empty after reboot even when totals remain saved.

| Outfit | Unlock |
|---|---|
| Classic | Available immediately |
| Trail bandana | 25 XP |
| Brass collar | 100 XP |
| Raincoat | Discover 5 categories |
| Detective cap | 300 XP |
| Sunglasses | Discover 10 categories |


Outfit unlocks stay earned until **Reset progress**, which also clears the Scent Book and equipped outfit. Reset retains observation logs and ignored devices. The selected outfit and unlocks are shared across all six dogs; changing breed keeps the equipped accessory. Demo outfits and progress are temporary.

Choose Corgi, Beagle, Shiba, Husky, Labrador or Dalmatian. Dark ears and tails keep a light outline in dark scenes and on the saver. All characters and food sprites are [original project artwork](assets.md).

## Play together — test build

These features are in **0.1.0-alpha.2-pet.5** for one development board. They are not in the public alpha.2 release. Open **PLAY** beside the dog’s name on Home, or **Settings → Play together**, then **Enter Play Yard**. The rest of the name bar still opens the wardrobe; **BOOK** opens the Scent Book.

### Pet, fetch and gesture tricks

The yard has three modes along the bottom: **Pet / Fetch / Tricks**. It uses your chosen dog and outfit in landscape or portrait.

- **Pet:** stroke back and forth across the hound’s head or body, or tap for a pat. Hearts and a happy pose acknowledge affection. Choose **Belly rub** above the field to lie the dog down; **Head rub** returns it to sitting. Pet mode keeps strokes separate from trick commands.
- **Fetch:** drag the ball from the left side of the field and release it where you want the throw to land. A tap anywhere in the field also throws. The hound runs out and brings it back; every fourth completed fetch includes a short keep-the-ball moment. **Back** returns to the yard.
- **Tricks:** use the gestures below inside the field. Choose **Buttons** for the trick list, or open **Trick School / Optional** from Play together. All five tricks work immediately, by gesture or button. Unknown gestures show a hint without awarding progress.

| Trick | Gesture in Tricks mode |
| --- | --- |
| Sit | Swipe down |
| Shake | Tap the highlighted paw |
| Spin | Draw a broad, closed circle in either direction |
| Roll Over | Swipe sideways |
| Play Dead | Hold an empty patch of ground for about one second, then release |

On the Hosyond, pet.4 samples the stylus between display tiles so quick strokes can be captured during a slow screen redraw. Draw a broad closed circle for Spin, then lift the stylus. Spin works without practicing any other trick first.

Keep gestures inside the field and finish within eight seconds. Releasing outside the field cancels the touch. The emulator also cancels a drag when its tab loses focus. The first touch on a dimmed or sleeping screen only wakes it. Completing Roll Over leaves the hound ready for a belly rub when you return to Pet mode.

**Trick School is optional.** Practice any trick in any order; five completed practices mark that trick mastered. Mastery is a progress marker, not a requirement for gestures or buttons. All tricks remain available, including after switching dogs or resetting progress. Bond, fetch totals, training and the camera-tree preference are saved separately for each breed; the equipped outfit remains shared.

Completed fetch/trick rounds add 8/6 bond and 5 mood at most once per 15 seconds. Practice and fetch totals still count during that reward cooldown. Yard petting adds 2 mood at most once per three seconds and 2 bond at most once per 30 seconds; happy feedback still responds during the cooldown. Bond never decays and reaches Buddies / Good Pals / Best Buddies / Inseparable at 50 / 150 / 350 / 700. Play does not award food, meals, detector XP or scent discoveries.

Sniffing continues during play. An eligible alert or following warning temporarily opens Home. Clearing, ignoring, snoozing or letting the alert expire returns to the same Play together, Play Yard, Fetch or Trick school screen, preserving Pet/Tricks mode and the belly-rub pose. Alert review stays open until you leave it, and any other active warning takes priority. Choosing another page cancels the automatic return.

An interrupted round or held gesture is canceled without a play reward; returning does not throw a ball or finish a trick automatically. Manual play also works with sniffing paused. Reduced animation uses quieter poses.

### Camera-tree scene

With **Camera tree: On**, a hound on Home may walk over to a tree made of seven CCTV cameras, lift a leg and pee on it after 90 seconds without touch, an eligible alert or an earned meal. Sniffing must be on and the screen awake. It repeats at most once per ten minutes. Touch or an alert interrupts it; it does not wake or postpone the screen saver. Reduced animation uses a still dog and stream.

In the local emulator, click **Preview tree pee** directly beneath the device display. It starts or restarts the animation immediately without advancing the clock, keeping the selected dog, outfit and progress. It wakes the screen, resumes simulated sniffing, enables the tree scene and clears active simulated alerts. Existing Watch entries are acknowledged for the preview; the Watch remains armed. This preview does not change the board’s quiet-period timing.

Progress uses internal flash and needs no SD card. **Reset progress** also resets play progress for all dogs. The Companion V4 migration retains existing ignores, discoveries and outfit. An older release cannot read that format: a downgrade requires the same board’s private pre-test backup and loses later progress. See [test-build validation](testing.md#pet-play-development-branch).
