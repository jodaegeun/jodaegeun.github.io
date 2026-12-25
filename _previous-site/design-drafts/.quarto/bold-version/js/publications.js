/* Filters the publication list by text and by author position. */
(() => {
  const form = document.querySelector(".publication-filter");
  if (!form) return;
  const text = form.querySelector("#pub-search"), lead = form.querySelector("#pub-lead"), count = form.querySelector("#pub-count");
  const plain = s => s.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
  const entries = [...document.querySelectorAll(".publication-entry")].map(el => ({
    el, lead: el.dataset.lead === "true",
    text: plain([".publication-title", ".publication-authors", ".publication-venue a"].map(q => el.querySelector(q)?.textContent || "").join(" "))
  }));
  const update = () => {
    const words = plain(text.value).split(/\s+/).filter(Boolean);
    let n = 0;
    for (const e of entries) {
      const show = (!lead.checked || e.lead) && words.every(w => e.text.includes(w));
      e.el.hidden = !show; n += show;
    }
    for (const q of [".publication-year-group", "main section.level2"])
      for (const g of document.querySelectorAll(q)) g.hidden = !g.querySelector(".publication-entry:not([hidden])");
    document.getElementById("pub-empty").hidden = n > 0;
    count.textContent = n === entries.length ? `${n} publications` : `${n} of ${entries.length}`;
  };
  form.hidden = false;
  form.addEventListener("submit", e => e.preventDefault());
  form.addEventListener("input", update);
  update();
})();
