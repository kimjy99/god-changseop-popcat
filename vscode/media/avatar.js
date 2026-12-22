"use strict";

const avatar = document.getElementById("avatar");
const size = Number(avatar.dataset.size);
avatar.style.setProperty("--fit-width", `${size}vw`);
avatar.style.setProperty("--fit-height", `${size * (1133 / 1094)}vh`);

let busy = false;
let pending = false;

function pop() {
  busy = true;
  avatar.classList.add("popping");
  window.setTimeout(() => {
    avatar.classList.remove("popping");
    window.setTimeout(() => {
      busy = false;
      if (pending) {
        pending = false;
        pop();
      }
    }, 38);
  }, 72);
}

window.addEventListener("message", event => {
  if (event.data?.type !== "pop") return;
  // Coalesce bursts while leaving a visible close between pops.
  if (busy) pending = true;
  else pop();
});
