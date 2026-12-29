"use strict";
const root = document.documentElement, ru = () => root.dataset.lang === "ru", T = (r, e) => ru() ? r : e;
const el = (html) => { const t = document.createElement("template"); t.innerHTML = html.trim(); return t.content.firstElementChild; };
const esc = s => String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
const onLanguage = f => new MutationObserver(f).observe(root, { attributes: true, attributeFilter: ["data-lang"] });
const I = (d) => `<svg class="i" viewBox="0 0 24 24" aria-hidden="true"><path d="${d}"/></svg>`;
