/* Folds and unfolds the preprint list smoothly. Without JavaScript the list still opens. */
(() => {
  const box = document.querySelector(".preprints");
  if (!box) return;
  const body = box.querySelector(".preprints-body");
  let motion = null;
  box.classList.toggle("is-open", box.open);
  box.addEventListener("toggle", () => { if (!motion) box.classList.toggle("is-open", box.open); });
  box.querySelector("summary").addEventListener("click", event => {
    if (matchMedia("(prefers-reduced-motion: reduce)").matches) return;
    event.preventDefault();
    const opening = !box.classList.contains("is-open");
    const from = box.open ? body.getBoundingClientRect().height : 0;
    const opacity = box.open ? getComputedStyle(body).opacity : 0;
    motion?.cancel();
    box.classList.toggle("is-open", opening);
    box.open = true;
    body.style.overflow = "hidden";
    const to = opening ? body.scrollHeight : 0;
    const run = motion = body.animate(
      [{ height: from + "px", paddingTop: from ? "1rem" : 0, opacity }, { height: to + "px", paddingTop: opening ? "1rem" : 0, opacity: opening ? 1 : 0 }],
      { duration: opening ? 450 : 350, easing: "cubic-bezier(.3, 0, .2, 1)" });
    run.onfinish = () => { box.open = opening; body.style.overflow = ""; motion = null; };
  });
})();
