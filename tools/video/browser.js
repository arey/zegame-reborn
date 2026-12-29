// SPDX-License-Identifier: GPL-3.0-or-later
//
// Films the web version, in a window ("web") or as on a phone ("phone"). Called by film.py, which
// has opened a 1280x720 screen: node browser.js web|phone ADDRESS SECONDS FILE.mkv
const { chromium } = require('playwright');
const { spawn, execFileSync } = require('child_process');

const [kind, address, seconds, target] = process.argv.slice(2);
const phone = kind === 'phone';

async function loaded(button, page) {
  for (let i = 0; i < 60; i++) {
    const text = await button.textContent({ timeout: 1000 }).catch(() => '');
    if (!/Charg/.test(text)) return;
    await page.waitForTimeout(500);
  }
  throw new Error('The game does not load.');
}

async function touch(page) {
  const session = await page.context().newCDPSession(page);
  const send = (type, touchPoints) => session.send('Input.dispatchTouchEvent', { type, touchPoints });
  const [x, y] = [130, 320]; // the joystick
  await send('touchStart', [{ x, y, id: 1 }]);
  for (let i = 1; i <= 6; i++) {
    await send('touchMove', [{ x: x - i * 9, y, id: 1 }]);
    await page.waitForTimeout(40);
  }
  await page.waitForTimeout(900);
  for (let i = 0; i < 6; i++) {
    await send('touchMove', [{ x: x - 54 + i * 20, y, id: 1 }]);
    await page.waitForTimeout(40);
  }
  await page.waitForTimeout(1800);
  await send('touchEnd', []);
}

(async () => {
  const browser = await chromium.launch({
    headless: false,
    args: ['--kiosk', '--window-position=0,0', '--window-size=1280,720', '--lang=fr-FR',
      '--disable-features=Translate,TranslateUI', '--autoplay-policy=no-user-gesture-required'],
    ignoreDefaultArgs: ['--enable-automation'],
  });
  const context = await browser.newContext(phone
    ? { viewport: { width: 960, height: 432 }, hasTouch: true, isMobile: true, locale: 'fr-FR' }
    : { viewport: null, locale: 'fr-FR' });
  // Or the browser offers to translate the page.
  await context.addInitScript(() => {
    const mark = () => document.documentElement.setAttribute('translate', 'no');
    mark();
    document.addEventListener('DOMContentLoaded', mark);
  });
  const page = await context.newPage();
  await page.goto(address);
  await page.waitForTimeout(phone ? 2000 : 6000);
  const button = page.locator('.play:visible').first();
  if (phone) {
    await button.scrollIntoViewIfNeeded();
    await button.tap();
    await loaded(button, page);
    if (await button.isVisible().catch(() => false)) await button.tap();
    await page.waitForTimeout(4000);
  } else {
    await loaded(button, page);
  }
  // Closes the warning bar that Chromium shows without its sandbox, then hides the pointer.
  execFileSync('xdotool', ['mousemove', phone ? '888' : '1199', '103', 'click', '1',
    'mousemove', '1279', '719']);
  await page.waitForTimeout(700);

  const recording = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'x11grab', '-draw_mouse', '0',
    '-framerate', '30', '-video_size', '1280x720', '-i', process.env.DISPLAY, '-t', seconds,
    '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '10', target], { stdio: 'inherit' });
  const done = new Promise((resolve) => recording.on('close', resolve));
  await page.waitForTimeout(1000);
  if (phone) {
    await touch(page);
  } else {
    await page.waitForTimeout(1200);
    await button.click();
    await page.waitForTimeout(3500);
    for (const [key, duration] of [['ArrowLeft', 1000], ['ArrowRight', 1500]]) {
      await page.keyboard.down(key);
      await page.waitForTimeout(duration);
      await page.keyboard.up(key);
      await page.waitForTimeout(200);
    }
  }
  const failed = await done;
  await browser.close();
  process.exit(failed ? 1 : 0);
})().catch((error) => {
  console.error(error);
  process.exit(1);
});
