// SPDX-License-Identifier: Apache-2.0
// Replay identical user actions through native and Wasm adapters; compare every pixel.
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {resolve} from 'node:path';
import {readFile} from 'node:fs/promises';
import {pathToFileURL} from 'node:url';

const [modulePath = 'docs/lab-app/hound.mjs', nativePath = 'build-host-web/simulator_worker'] = process.argv.slice(2);
const {default: createHound} = await import(pathToFileURL(resolve(modulePath)));
const hound = await createHound();
const independent = await createHound();
const native = spawn(resolve(nativePath), [], {stdio: ['pipe', 'pipe', 'inherit']});
await once(native, 'spawn');
const chunks = native.stdout[Symbol.asyncIterator]();
let buffered = Buffer.alloc(0);
let ms = 1000;
let frames = 0;
const deadline = setTimeout(() => {native.kill(); throw new Error('Simulator parity test timed out');}, 120000);
async function read(count) {
  while (count === null ? !buffered.includes(10) : buffered.length < count) {
    const {value, done} = await chunks.next();
    assert.ok(!done, 'Native worker closed before returning a frame');
    buffered = Buffer.concat([buffered, value]);
  }
  const length = count ?? buffered.indexOf(10) + 1;
  const value = buffered.subarray(0, length);
  buffered = buffered.subarray(length);
  return value;
}
async function step(action = 'frame', a = 0, b = 0, advance = 125) {
  ms += advance;
  native.stdin.write(`${action} ${a} ${b} ${ms}\n`);
  const state = JSON.parse(await read(null));
  const pixels = await read(307200);
  assert.equal(await hound.ccall('hound_step', 'number', ['string', 'number', 'number', 'number'],
    [action, a, b, ms], {async: true}), 1);
  const browserState = JSON.parse(hound.UTF8ToString(hound._hound_state()));
  assert.deepEqual(browserState, state, `${action}: native/browser state differs`);
  const start = hound._hound_pixels();
  assert.ok(pixels.equals(Buffer.from(hound.HEAPU8.subarray(start, start + 307200))), `${action}: native/browser pixels differ at frame ${frames}`);
  ++frames;
  return state;
}
try {
  assert.equal((await step()).width, 480);
  await step('screen', 8);
  await step('tap', 30, 250); // Display page.
  await step('tap', 30, 250); // Alerts page.
  assert.equal((await step('tap', 30, 76)).screen, 'Sound and vibration');
  for (const level of [1, 2, 3, 0, 1])
    assert.equal((await step('tap', 30, 76)).sound_volume, level);
  assert.equal((await step('tap', 30, 145)).sound_volume, 1); // Test Sound keeps selected level.
  assert.equal((await step('tap', 30, 110)).vibration_mode, 1);
  assert.equal((await step('tap', 30, 179)).vibration_on, true);
  assert.equal((await step('frame', 0, 0, 200)).vibration_on, false);
  assert.equal((await step('tap', 30, 110)).vibration_mode, 2);
  await step('reset');

  assert.equal((await step('tap', 330, 240)).paused, true);
  assert.equal((await step('inject', 0, 66)).events, 0);
  assert.equal((await step('tap', 330, 240)).paused, false);
  assert.ok((await step('inject', 0, 66)).preview_xp > 0);
  for (let i = 0; i < 16; ++i) await step('frame', 0, 0, 500);
  await step('pet_care', 0);
  assert.equal((await step()).fullness, 15);
  assert.ok((await step('inject', 1, 66)).fullness >= 35);
  await step('reset');
  await step('inject', 9, 66);
  assert.equal((await step('tap', 360, 201)).screen, 'Quiet alerts');
  assert.equal((await step('tap', 30, 180)).ignored, 1);
  assert.equal((await step('inject', 9, 66)).alert_active, false);
  assert.equal((await step('tag_watch_test', 9, 66)).tag_watch_warning, false);
  await step('reset');
  assert.equal((await step('tag_watch_test', 11, 66)).tag_watch_warning, true);
  await step('screen', 26);
  await step('screen', 27);
  await step('reset');
  assert.equal((await step('idle_test', 2)).display_mode, 1);
  assert.equal((await step('idle_test', 5)).display_mode, 2);
  assert.equal((await step('idle_test', 15)).display_mode, 3);
  assert.equal((await step('tap', 330, 240)).paused, false); // First tap only wakes.
  await step('reset');
  for (const category of Array.from({length: new Set(JSON.parse(await readFile(new URL('../data/signatures/catalog.yaml', import.meta.url), 'utf8')).map(rule => rule.category)).size}, (_, i) => i + 4)) {
    await step('inject', category, 55);
    await step('frame', 0, 0, 4000);
  }
  for (const screen of [2,5,6,7,8,9,13,18,20,22,23,24,25,26,27,28]) await step('screen', screen);
  for (let breed = 0; breed < 6; ++breed) {
    await step('screen', 2);
    await step('tap', 20 + breed % 3 * 152, 80 + Math.floor(breed / 3) * 98);
    await step('screen', 5);
    await step('idle_test', 0);
    await step('frame', 0, 0, 1500);
    await step('tap', 200, 150);
    await step('screen', 24);
    await step('tap', 30, 76); // Theme row.
  }
  await step('screen', 8);
  await step('tap', 450, 255); // Next settings page.
  assert.equal((await step()).settings_page, 1);
  assert.equal((await step('tap', 30, 78)).rotation_locked, false);
  assert.equal((await step('rotate')).width, 320);
  for (const screen of [5,6,7,8,9,13,18,20,22,23,24,25,26,27,28]) await step('screen', screen);
  await step('inject', 0, 66);
  await step('frame', 0, 0, 2500);
  await step('idle_test', 0);
  await step('frame', 0, 0, 1500);
  // New play controls use identical timers, rewards and pixels in both runtimes.
  await step('reset');
  assert.equal((await step('tap', 245, 82)).screen, 'Play together');
  assert.equal((await step('tap', 40, 130)).screen, 'Play yard');
  await step('tap', 240, 290); // Fetch mode.
  assert.equal((await step('tap', 380, 140)).play_activity, 1);
  for (const delta of [750, 1500, 1000, 1500, 2000]) await step('frame', 0, 0, delta);
  const fetched = await step();
  assert.equal(fetched.fetches, 1);
  assert.equal(fetched.bond, 8);
  assert.equal(fetched.events, 0);
  assert.equal(fetched.preview_xp, 0);
  await step('tap', 380, 140);
  assert.equal((await step('inject', 0, 66)).play_activity, 0);
  assert.equal((await step()).screen, 'Pet');
  // Direct tree preview must work from pause/saver, with the tree preference off,
  // and on repeated clicks inside the normal ten-minute automatic cooldown.
  await step('reset');
  await step('screen', 32);
  await step('tap', 40, 209); // Disable the automatic gag.
  await step('screen', 5);
  await step('tap', 330, 240); // Pause sniffing.
  await step('idle_test', 0);
  const treePreview = await step('play_test', 0);
  assert.equal(treePreview.play_activity, 3);
  assert.equal(treePreview.paused, false);
  assert.equal(treePreview.display_mode, 0);
  assert.equal(treePreview.fullness, 70);
  assert.equal(treePreview.events, 0);
  await step('frame', 0, 0, 9000);
  assert.equal((await step('play_test', 0)).play_activity, 3);
  assert.equal((await step('frame', 0, 0, 9500)).play_activity, 3);
  assert.equal((await step('frame', 0, 0, 601)).play_activity, 0);
  assert.equal((await step('play_test', 0)).play_activity, 3);
  const activeSnack = await step('inject', 0, 66);
  const previewAfterSnack = await step('play_test', 0);
  assert.equal(previewAfterSnack.play_activity, 3);
  assert.equal(previewAfterSnack.alert_active, false);
  assert.equal(previewAfterSnack.snack_phase, 0);
  for (const field of ['pet','outfit','fullness','mood','events','bond','preview_xp','discoveries'])
    assert.equal(previewAfterSnack[field], activeSnack[field]);
  assert.equal((await step('tag_watch_test', 11, 66)).tag_watch_warning, true);
  const previewAfterWatch = await step('play_test', 0);
  assert.equal(previewAfterWatch.play_activity, 3);
  assert.equal(previewAfterWatch.tag_watch_warning, false);
  assert.equal(previewAfterWatch.tag_watch_armed, true);
  assert.equal((await step('inject', 0, 66)).play_activity, 0); // New alerts still interrupt.
  for (let breed = 0; breed < 6; ++breed) {
    await step('reset');
    await step('screen', 2);
    await step('tap', 20 + breed % 3 * 152, 80 + Math.floor(breed / 3) * 98);
    assert.equal((await step('play_test', 0)).play_activity, 3);
    for (const delta of [1200, 2400, 3000, 2400]) await step('frame', 0, 0, delta);
    await step('screen', 34);
    assert.deepEqual((await step()).training, [0,0,0,0,0]);
    for (const trick of [4,2,0,3,1]) {
      assert.equal((await step('tap', 40, 75 + trick * 32)).play_activity, 2);
      for (const delta of [500, 500, 750, 2500]) await step('frame', 0, 0, delta);
    }
  }
  await step('screen', 8);
  await step('tap', 30, 250);
  await step('tap', 30, 76);
  await step('rotate');
  for (const screen of [32,33,34,35]) await step('screen', screen);
  await step('play_test', 2);
  await step('tap', 40, 171);
  for (let i = 0; i < 6; ++i) await step('frame', 0, 0, 550);
  await step('reset');
  // Real pointer streams follow the same gesture/reward/cancellation path on both adapters.
  for (const portrait of [false, true]) {
    await step('reset');
    if (portrait) {
      await step('screen', 8); await step('tap', 30, 250); await step('tap', 30, 76); await step('rotate');
    }
    const width = portrait ? 320 : 480, height = portrait ? 480 : 320;
    const cx = width / 2, y = height - 208;
    const beforePetting = await step('screen', 35);
    await step('touch_down', cx - 25, y + 45);
    await step('touch_move', cx + 25, y + 45);
    const petted = await step('touch_up', cx - 20, y + 45);
    assert.equal(petted.mood, beforePetting.mood + 2); assert.equal(petted.bond, 2); assert.equal(petted.play_activity, 0);
    assert.deepEqual((await step()).training, [0,0,0,0,0]); // No school before gestures.
    await step('screen', 35);
    assert.equal((await step('tap', width - 40, height - 28)).yard_tricks, true);
    const strokes = [
      [[cx,y+8],[cx,y+32],[cx,y+70]],
      [[cx+35,y+90],[cx+35,y+90]],
      [[cx,y+14],[cx+36,y+28],[cx+50,y+64],[cx+36,y+100],[cx,y+114],[cx-36,y+100],[cx-50,y+64],[cx-36,y+28],[cx,y+14]],
      [[cx-45,y+60],[cx,y+60],[cx+45,y+60]],
      [[width-35,y+85],[width-35,y+85]]
    ];
    for (let trick = 0; trick < strokes.length; ++trick) {
      const points = strokes[trick];
      await step('touch_down', ...points[0]);
      for (const point of points.slice(1)) await step('touch_move', ...point, 125);
      const result = await step('touch_up', ...points.at(-1), trick === 4 ? 850 : 125);
      assert.equal(result.play_activity, 2, `gesture ${trick} should start a trick`);
      await step('frame', 0, 0, 4200);
    }
    await step('screen', 33);
    await step('touch_down', 40, height - 120);
    assert.equal((await step('touch_move', cx, 140)).play_activity, 0);
    assert.equal((await step('touch_up', width - 50, 140)).play_activity, 1);
    await step('frame', 0, 0, 6600);
    await step('touch_down', 40, height - 120);
    await step('touch_cancel');
    assert.equal((await step('touch_up', cx, 140)).play_activity, 0);
    await step('touch_down', 40, height - 120);
    await step('inject', 0, 66);
    const interrupted = await step('touch_up', cx, 140);
    assert.equal(interrupted.play_activity, 0); assert.equal(interrupted.screen, 'Pet');
    const restored = await step('frame', 0, 0, 5100);
    assert.equal(restored.screen, 'Fetch'); assert.equal(restored.play_activity, 0);
    // Clearing, snoozing, ignoring and review Back all return to the same yard mode.
    for (const close of ['dismiss','snooze','ignore','back']) {
      await step('reset');
      if (portrait) {
        await step('screen', 8); await step('tap', 30, 250); await step('tap', 30, 76); await step('rotate');
      }
      await step('screen', 35);
      await step('tap', width - 40, height - 28);
      assert.equal((await step('inject', 0, 66)).screen, 'Pet');
      if (close === 'dismiss') await step('tap', 100, 120);
      else {
        assert.equal((await step('tap', portrait ? 200 : 360, portrait ? 375 : 201)).screen, 'Quiet alerts');
        assert.equal((await step('frame', 0, 0, 6000)).screen, 'Quiet alerts');
        if (close === 'back') await step('tap', 30, height - 70);
        else await step('tap', 30, (portrait ? 90 : 76) + (close === 'ignore' ? 3 : 0) * (portrait ? 55 : 34));
      }
      const returned = await step();
      assert.equal(returned.screen, 'Play yard'); assert.equal(returned.yard_tricks, true);
      assert.equal(returned.play_activity, 0); assert.equal(returned.bond, 0);
    }
    await step('reset');
    await step('screen', 33);
    await step('inject', 0, 66);
    assert.equal((await step('play_test', 0)).play_activity, 3);
    assert.equal((await step('frame', 0, 0, 500)).screen, 'Pet');
  }
  await step('reset');
  await independent.ccall('hound_step', 'number', ['string','number','number','number'], ['frame',0,0,1000], {async:true});
  const fresh = JSON.parse(independent.UTF8ToString(independent._hound_state()));
  assert.equal(fresh.events, 0);
  assert.equal(fresh.ignored, 0);
  assert.equal(fresh.pet, 'CORGI');
  assert.equal(fresh.width, 480);
  await step('onboard');
  assert.equal((await step()).onboarded, false);
  assert.equal((await step('reset')).onboarded, true);
  console.log(`${frames} native/Wasm frames and states match; pause, meals, Ignore, Watch, idle, dogs, orientation, pet play and session isolation passed.`);
} finally {
  native.stdin.end();
  const [code, signal] = await once(native, 'close');
  clearTimeout(deadline);
  assert.equal(signal, null, 'Native worker was terminated unexpectedly');
  assert.equal(code, 0, 'Native worker failed during shutdown');
}
