// SPDX-License-Identifier: GPL-3.0-or-later
//
// The touch controls over the game: a stick under the left thumb, buttons under the right one.
// Pointer events follow each finger separately, so the hero can jump while walking.
const touchControls = document.getElementById("touch");
const stickZone = touchControls.querySelector(".stick-zone");
const stick = touchControls.querySelector(".stick");
const knob = touchControls.querySelector(".knob");
const STICK_RADIUS = 60; // px, half of .stick in style.css

let stickFinger = null;
let stickCenter = { x: 0, y: 0 };

function moveStick(event) {
    let x = (event.clientX - stickCenter.x) / STICK_RADIUS;
    let y = (event.clientY - stickCenter.y) / STICK_RADIUS;
    const length = Math.max(1, Math.hypot(x, y));
    x /= length;
    y /= length;
    knob.style.transform = `translate(${x * STICK_RADIUS * 0.7}px, ${y * STICK_RADIUS * 0.7}px)`;
    Module.ccall("zg_touch_stick", null, ["number", "number"],
        [Math.round(x * 1000), Math.round(y * 1000)]);
}

stickZone.addEventListener("pointerdown", (event) => {
    if (stickFinger !== null) {
        return;
    }
    stickFinger = event.pointerId;
    stickZone.setPointerCapture(stickFinger);
    // The stick comes under the thumb, wherever it lands.
    const zone = stickZone.getBoundingClientRect();
    stickCenter = { x: event.clientX, y: event.clientY };
    stick.style.left = `${event.clientX - zone.left}px`;
    stick.style.top = `${event.clientY - zone.top}px`;
    moveStick(event);
});
stickZone.addEventListener("pointermove", (event) => {
    if (event.pointerId === stickFinger) {
        moveStick(event);
    }
});
// Also sent when the browser takes the finger back, or when the menu hides the controls.
stickZone.addEventListener("lostpointercapture", (event) => {
    if (event.pointerId !== stickFinger) {
        return;
    }
    stickFinger = null;
    stick.style.left = stick.style.top = knob.style.transform = "";
    Module.ccall("zg_touch_stick", null, ["number", "number"], [0, 0]);
});

for (const button of touchControls.querySelectorAll("[data-action]")) {
    const press = (down) => {
        button.classList.toggle("pressed", down);
        Module.ccall("zg_touch_action", null, ["string", "number"], [button.dataset.action, down ? 1 : 0]);
    };
    button.addEventListener("pointerdown", (event) => {
        button.setPointerCapture(event.pointerId);
        press(true);
    });
    button.addEventListener("lostpointercapture", () => press(false));
}
// On release: the finger must not go on to press something in the menu.
touchControls.querySelector(".open-menu").addEventListener("click", () => {
    Module.ccall("zg_touch_menu");
});
touchControls.addEventListener("contextmenu", (event) => event.preventDefault());

// Called by the game when its menu opens or closes.
Module.onMenu = (open) => {
    touchControls.hidden = open;
};

// Called by the game when the hero dies and comes back. True when the page shows the button.
Module.onDeath = (dead) => {
    touchControls.querySelector('[data-action="Die"]').hidden = !dead;
    return isTouch;
};

// The whole page, not the canvas alone: the controls are over it.
function enterFullscreen() {
    document.documentElement.requestFullscreen?.({ navigationUI: "hide" })
        .then(() => screen.orientation.lock("landscape"))
        .catch(() => {});
}
// Back to full screen for a player who left it. Safari on iPhone has no full screen for a page.
const fullscreenButton = touchControls.querySelector(".fullscreen");
function showFullscreenButton() {
    fullscreenButton.hidden = !document.fullscreenEnabled || document.fullscreenElement !== null;
}
showFullscreenButton();
document.addEventListener("fullscreenchange", showFullscreenButton);
fullscreenButton.addEventListener("click", enterFullscreen);

// Called by the game once its window is open: before that, SDL would leave the full screen.
Module.onGameStart = () => {
    if (isTouch) {
        touchControls.hidden = false;
        enterFullscreen();
    }
};
