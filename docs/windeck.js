/* A copy of WinDeck, WinPad and WinBar for the browser. Covers and footage are real: Steam library art and pieces of the official trailers.
   The game itself is a recording, so the stick only moves the camera over it; every panel around it works. */
(() => {
  const box = document.querySelector("#demo"); if (!box) return;
  const S = (d, c = "") => `<svg class="i ${c}" viewBox="0 0 24 24" aria-hidden="true"><path d="${d}"/></svg>`;
  const P = { bolt: "M13 3L5 13.500h6L10 21l8-10.500h-6z", find: "M10.500 17a6.500 6.500 0 1 0 0-13 6.500 6.500 0 0 0 0 13zM15.500 15.500L20 20", globe: "M12 3.500a8.500 8.500 0 1 0 0 17 8.500 8.500 0 0 0 0-17zM3.500 12h17M12 3.500c5 5 5 12 0 17M12 3.500c-5 5-5 12 0 17", bell: "M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 1.500h-15zM10 20.500h4", desk: "M4 5h16v11H4zM9 20h6M12 16v4", chip: "M7 7h10v10H7zM10 3.500V7M14 3.500V7M10 17v3.500M14 17v3.500M3.500 10H7M3.500 14H7M17 10h3.500M17 14h3.500", pad: "M7 7h10a5 5 0 0 1 4.600 7l-1 2.500a2 2 0 0 1-3.300.700L15.500 15h-7l-1.800 2.200a2 2 0 0 1-3.300-.700l-1-2.500A5 5 0 0 1 7 7zM8 9.500v3M6.500 11h3M16 10h.01M17.500 12h.01", pulse: "M4 5h16v14H4zM7 12h2.500l1.500-3.500 2 7 1.500-3.500H17", play: "M8 5.500v13l10.500-6.500z", power: "M12 4v7M7.500 6.800a7 7 0 1 0 9 0", keys: "M3.500 7h17v10h-17zM7 10.500h.01M10.300 10.500h.01M13.600 10.500h.01M17 10.500h.01M8 14h8", x: "M6.500 6.500l11 11M17.500 6.500l-11 11", full: "M14 4.500h5.500V10M10 19.500H4.500V14M19.500 4.500L4.500 19.500", cam: "M4 8h3.500L9 5.500h6L16.500 8H20v11H4zM12 16.500a3.200 3.200 0 1 0 0-6.400 3.200 3.200 0 0 0 0 6.400z", home: "M4.500 11L12 4.500 19.500 11v8.500h-5V14h-5v5.500h-5z", web: "M12 3.500a8.500 8.500 0 1 0 0 17 8.500 8.500 0 0 0 0-17zM12 8.500a3.500 3.500 0 1 0 0 7 3.500 3.500 0 0 0 0-7zM12 8.500h8M9 13.800l-4-6.500M15 13.800l-4 6.600", dir: "M3.500 6.500h6l2 2h9V18h-17z", phone: "M7 4h3l1.500 4-2 1.500a10 10 0 0 0 5 5l1.500-2 4 1.500v3a2 2 0 0 1-2 2A15 15 0 0 1 5 6a2 2 0 0 1 2-2z" };
  const GAMES = [
    { id: "hl2", n: "Half-Life 2", size: "6.4", h: 5, k: { a: "SPACE", b: "MOUSE1", c: "MOUSE2", d: "R", e: "E", f: "CTRL" } }, { id: "terraria", n: "Terraria", size: "0.6", h: 31 }, { id: "stardew", n: "Stardew Valley", size: "0.5", h: 48 },
    { id: "dota", n: "Dota 2", size: "60.0", h: 112 }, { id: "hollow", n: "Hollow Knight", size: "9.0", h: 27 }, { id: "portal", n: "Portal 2", size: "12.3", h: 14 }];
  const APPS = [["web", "Chrome"], ["dir", T("Проводник", "Files")], ["phone", "QmiPhone"]], SYS = () => [["chip", T("Процессор, GPU и экран", "CPU, GPU and display")], ["bolt", T("Игровой режим", "Game mode")], ["pad", T("Геймпад WinPad", "WinPad gamepad")], ["pulse", T("Монитор", "Monitor")], ["power", T("Питание", "Power")]];
  let at = 0, tab = 0, live = null, hz = 120, on = { 1: true, 3: true };
  const time = () => new Date().toLocaleTimeString("ru", { hour: "2-digit", minute: "2-digit" }), gb = T0 => `${ru() ? T0.replace(".", ",") : T0} ${T("ГБ", "GB")}`;
  const cards = () => tab === 0 ? GAMES.map(g => ({ n: g.n, html: `<img src="game/${g.id}.webp" alt="" draggable="false"><em>${gb(g.size)}</em>` })) : (tab === 1 ? APPS : SYS()).map(([i, n]) => ({ n, html: S(P[i]) }));

  function draw() {
    live?.(); live = null; const list = cards(); at = Math.min(at, list.length - 1);
    box.innerHTML = `<div class="amb"></div><div class="amb two"></div>
      <div class="bar"><nav>${["Steam", T("Приложения", "Apps"), T("Система", "System")].map((t, i) => `<button type="button" aria-pressed="${i === tab}">${t}</button>`).join("")}</nav><span class="chip">${S(P.bolt)}<b>${hz} Hz</b></span><button type="button" class="chip" data-lang>${S(P.globe)}<b>${ru() ? "RU" : "EN"}</b></button><button type="button" class="bell" aria-label="${T("Уведомление", "Notification")}">${S(P.bell)}</button><span class="bat">100 %<u></u></span><time>${time()}</time></div>
      <div class="row ${tab ? "flat" : ""}">${list.map(c => `<button type="button" class="tile2" aria-label="${esc(c.n)}">${c.html}</button>`).join("")}</div>
      <div class="foot"><h3></h3><p><span></span><i></i></p><div class="acts2"><button type="button" class="play"></button><button type="button" class="pill desk">${S(P.desk)}${T("Рабочий стол", "Desktop")}</button></div></div>${toast()}`;
    const row = box.querySelector(".row"), tiles = [...row.children], ambs = [...box.querySelectorAll(".amb")]; let front = 0;
    const pick = (i, focus) => {
      const was = at; at = Math.max(0, Math.min(list.length - 1, i)); tiles.forEach((t, k) => { t.classList.toggle("sel", k === at); t.tabIndex = k === at ? 0 : -1; });
      if (!tab) { front ^= 1; ambs[front].style.backgroundImage = `url(game/${GAMES[at].id}-bg.webp)`; ambs[front].style.opacity = 1; ambs[front ^ 1].style.opacity = 0; }
      box.querySelector(".foot h3").textContent = list[at].n; const st = on[at];
      box.querySelector(".foot p span").textContent = tab === 0 ? T(`Установлена · ${gb(GAMES[at].size)} · Сыграно: ${GAMES[at].h} ч`, `Installed · ${gb(GAMES[at].size)} · Played: ${GAMES[at].h} h`) : tab === 1 ? T("Программа", "App") : [0, 4].includes(at) ? T("Настройки", "Settings") : st ? T("Включено", "On") : T("Выключено", "Off");
      box.querySelector(".foot p i").textContent = `${at + 1} / ${list.length}`; const pl = box.querySelector(".play"); pl.textContent = tab === 0 ? T("Играть", "Play") : tab === 1 || [0, 4].includes(at) ? T("Открыть", "Open") : st ? T("Выключить", "Turn off") : T("Включить", "Turn on");
      requestAnimationFrame(() => { let x = 0; for (let k = 0; k < at; k++) x += tiles[k].dataset.w ? 0 : 0; const w = tiles[(at + 1) % tiles.length].offsetWidth || 100, step = Math.min(w, tiles[at].offsetWidth) + 10; x = Math.max(0, at - 1) * step; row.style.translate = `${-x}px 0`; });
      if (focus) tiles[at].focus({ preventScroll: true });
    };
    const act = () => { if (tab === 0) start(GAMES[at]); else if (tab === 2 && ![0, 4].includes(at)) { on[at] = !on[at]; pick(at); } else flash(tab === 2 && at === 0 ? T("Снимок этого экрана есть ниже", "See this screen in the pictures below") : T("В программе это откроет окно Windows", "In the program this opens a Windows window")); };
    let x0 = null, moved = false; tiles.forEach((t, i) => { t.onclick = () => { if (moved) return; i === at ? act() : pick(i, true); }; });
    box.querySelectorAll(".bar nav button").forEach((b, i) => { b.onclick = () => { tab = i; at = 0; draw(); }; });
    box.querySelector(".play").onclick = act; box.querySelector(".desk").onclick = () => flash(T("Здесь WinDeck сворачивается на рабочий стол", "Here WinDeck minimises to the desktop")); box.querySelector("[data-lang]").onclick = () => document.querySelector("#lang").click(); box.querySelector(".bell").onclick = ring;
    row.onpointerdown = e => { x0 = e.clientX; moved = false; }; row.onpointermove = e => { if (x0 !== null && Math.abs(e.clientX - x0) > 45) { moved = true; pick(at + (e.clientX < x0 ? 1 : -1)); x0 = e.clientX; } }; row.onpointerup = row.onpointerleave = () => { x0 = null; };
    box.onkeydown = e => { if (live) return; if (e.key === "ArrowRight" || e.key === "ArrowLeft") { e.preventDefault(); pick(at + (e.key === "ArrowRight" ? 1 : -1), true); } };
    pick(at);
  }
  let ft = 0; function flash(t) { let f = box.querySelector(".tell"); if (!f) box.append(f = el('<div class="tell"></div>')); f.textContent = t; f.classList.add("on"); clearTimeout(ft); ft = setTimeout(() => f.classList.remove("on"), 2200); }
  const toast = () => `<div class="toast"><span class="av">${T("АС", "AS")}</span><div><b>${T("Анна Смирнова", "Anna Smirnova")}</b><span>${T("Встречаемся сегодня в семь?", "Are we still meeting at seven?")}</span></div><button type="button">${T("Уже еду", "On my way")}</button></div>`;
  let tt = 0; function ring() { const m = box.querySelector(".toast"); m.classList.add("on"); clearTimeout(tt); tt = setTimeout(() => m.classList.remove("on"), 6000); m.querySelector("button").onclick = () => { m.classList.remove("on"); flash(T("Ответ отправлен, игра не свернулась", "Reply sent, the game stayed on screen")); }; }

  function start(G) {
    const B = [["jump", "JUMP", "SPACE"], ["fire", "FIRE", "MOUSE1"], ["aim", "AIM", "MOUSE2"], ["reload", "RELOAD", "R"], ["use", "USE", "E"], ["crouch", "CROUCH", "CTRL"], ["tabk", "TAB", "TAB"], ["esck", "ESC", "ESC"]];
    const g = el(`<div class="game"><div class="cam"><video src="game/${G.id}.mp4" muted loop playsinline preload="auto"></video></div><div class="dark"></div>
      <div class="load" style="background-image:url(game/${G.id}-bg.webp)"><img src="game/${G.id}.webp" alt=""><b>${esc(G.n)}</b><span>${T("Запуск через DXVK…", "Starting with DXVK…")}</span><u></u></div>
      <div class="mon"><b></b> FPS<i></i>CPU <b></b>°<i></i><b></b> ${T("Вт", "W")}</div>
      <div class="pad"><div class="keys" aria-live="off"></div><div class="stick"><u></u></div><div class="look"></div>${B.map(([c, t]) => `<button type="button" class="b ${c}">${t}</button>`).join("")}</div>
      <button type="button" class="edge" aria-label="${T("Панель WinPad", "WinPad panel")}"></button>
      <div class="sheet" inert><div class="two"><button type="button" aria-pressed="true">${T("Игра", "Game")}</button><button type="button" aria-pressed="false">${T("Кнопки", "Buttons")}</button></div>
        <div class="pg"><label>${T("Яркость", "Brightness")}<output>82 %</output><input type="range" min="20" max="100" value="82"></label><div class="hz">${[60, 90, 120, 144].map(h => `<button type="button" aria-pressed="${h === hz}">${h} ${T("Гц", "Hz")}</button>`).join("")}</div>
        <div class="duo"><button type="button" class="gm" aria-pressed="true">${S(P.bolt)}${T("Игровой", "Gaming")}</button><button type="button" class="mo" aria-pressed="true">${S(P.pulse)}${T("Монитор", "Monitor")}</button></div></div>
        <div class="pg" hidden><label>${T("Размер кнопок", "Button size")}<output>100 %</output><input type="range" min="70" max="130" value="100"></label><label>${T("Прозрачность", "Opacity")}<output>75 %</output><input type="range" min="15" max="100" value="75"></label></div>
        <div class="four"><button type="button" class="kb">${S(P.keys)}${T("Клавиатура", "Keyboard")}</button><button type="button" class="es">${S(P.x)}Esc</button><button type="button" class="fu">${S(P.full)}Alt+↵</button><button type="button" class="sh">${S(P.cam)}${T("Снимок", "Shot")}</button></div>
        <div class="duo"><button type="button" class="hm">${S(P.home)}WinDeck</button><button type="button" class="cl">${S(P.x)}${T("Закрыть игру", "Close game")}</button></div></div></div>`);
    box.append(g); const q = s => g.querySelector(s), v = q("video"), cam = q(".cam"), stick = q(".stick"), knob = stick.firstElementChild, look = q(".look"), keys = q(".keys"), mon = q(".mon").querySelectorAll("b"), sheet = q(".sheet"), down = new Set(), wasd = new Set();
    let alive = true, jx = 0, jy = 0, lx = 0, ly = 0, cx = 0, cy = 0, zoom = 0, kick = 0, hop = 0, last = performance.now(), shown = "", mt = 0, mode = true;
    v.play().catch(() => { }); const go = setTimeout(() => q(".load").classList.add("off"), 1300), bell = setTimeout(ring, 6500);
    const show = () => { const a = [...((jy < -.35 || wasd.has("W")) ? ["W"] : []), ...((jx < -.35 || wasd.has("A")) ? ["A"] : []), ...((jy > .35 || wasd.has("S")) ? ["S"] : []), ...((jx > .35 || wasd.has("D")) ? ["D"] : []), ...down], s = a.join(); if (s !== shown) { shown = s; keys.innerHTML = a.map(k => `<kbd>${k}</kbd>`).join(""); } };
    const drag = e => { const r = stick.getBoundingClientRect(), m = r.width / 2; let a = (e.clientX - r.left - m) / m, b = (e.clientY - r.top - m) / m; const l = Math.hypot(a, b); if (l > 1) { a /= l; b /= l; } jx = a; jy = b; knob.style.transform = `translate(${a * m * .62}px, ${b * m * .62}px)`; };
    stick.onpointerdown = e => { stick.setPointerCapture(e.pointerId); drag(e); stick.onpointermove = drag; }; stick.onpointerup = stick.onpointercancel = () => { stick.onpointermove = null; jx = jy = 0; knob.style.transform = ""; };
    look.onpointerdown = e => { look.setPointerCapture(e.pointerId); let x = e.clientX, y = e.clientY; look.onpointermove = m => { lx = Math.max(-1, Math.min(1, lx + (m.clientX - x) / 160)); ly = Math.max(-1, Math.min(1, ly + (m.clientY - y) / 160)); x = m.clientX; y = m.clientY; }; }; look.onpointerup = look.onpointercancel = () => { look.onpointermove = null; };
    const hit = (c, k, d) => { q(`.${c}`).classList.toggle("on", d); d ? down.add(k) : down.delete(k); if (c === "aim") zoom = d ? 1 : 0; if (d && c === "fire") kick = 1; if (d && c === "jump") hop = 1; if (d && c === "esck") open(true); };
    for (const [c, , k] of B) { const b = q(`.${c}`); b.onpointerdown = e => { b.setPointerCapture(e.pointerId); hit(c, k, true); }; b.onpointerup = b.onpointercancel = () => hit(c, k, false); }
    const K = { Space: "jump", KeyR: "reload", KeyE: "use", ControlLeft: "crouch" }, kd = e => { const d = e.type === "keydown", w = { ArrowLeft: "A", ArrowRight: "D", ArrowUp: "W", ArrowDown: "S", KeyA: "A", KeyD: "D", KeyW: "W", KeyS: "S" }[e.code]; if (e.target.matches?.("input")) return; if (w) { e.preventDefault(); d ? wasd.add(w) : wasd.delete(w); } else if (K[e.code]) { e.preventDefault(); if (!e.repeat) hit(K[e.code], B.find(b => b[0] === K[e.code])[2], d); } else if (e.code === "Escape" && d) draw(); };
    addEventListener("keydown", kd); addEventListener("keyup", kd);
    const open = o => { sheet.classList.toggle("on", o); sheet.inert = !o; }; q(".edge").onclick = () => open(!sheet.classList.contains("on")); cam.onclick = () => open(false);
    const [t1, t2] = sheet.querySelectorAll(".two button"), pg = sheet.querySelectorAll(".pg"), page = n => { t1.setAttribute("aria-pressed", n === 0); t2.setAttribute("aria-pressed", n === 1); pg[0].hidden = n === 1; pg[1].hidden = n === 0; }; t1.onclick = () => page(0); t2.onclick = () => page(1);
    const [br, sz, op] = sheet.querySelectorAll("input"), dark = q(".dark"), set = () => { [br, sz, op].forEach(i => { i.previousElementSibling.textContent = `${i.value} %`; i.style.setProperty("--v", `${(i.value - i.min) / (i.max - i.min) * 100}%`); }); dark.style.opacity = (100 - br.value) / 125; g.style.setProperty("--k", sz.value / 100); q(".pad").style.opacity = op.value / 75; }; [br, sz, op].forEach(i => { i.oninput = set; }); set();
    sheet.querySelectorAll(".hz button").forEach((b, i) => { b.onclick = () => { hz = [60, 90, 120, 144][i]; sheet.querySelectorAll(".hz button").forEach(x => x.setAttribute("aria-pressed", x === b)); mt = 0; }; });
    q(".gm").onclick = e => { mode = !mode; e.currentTarget.setAttribute("aria-pressed", mode); mt = 0; }; q(".mo").onclick = e => { const o = q(".mon").classList.toggle("hide"); e.currentTarget.setAttribute("aria-pressed", !o); };
    q(".kb").onclick = () => flash(T("В программе откроется экранная клавиатура", "In the program the on-screen keyboard opens")); q(".es").onclick = () => { keys.innerHTML = "<kbd>ESC</kbd>"; shown = "-"; }; q(".fu").onclick = () => { document.fullscreenElement ? document.exitFullscreen() : box.requestFullscreen?.(); };
    q(".sh").onclick = () => { const f = el('<div class="snap"></div>'); g.append(f); setTimeout(() => f.remove(), 450); flash(T("Снимок сохранён в «Изображения»", "Saved to Pictures")); }; q(".hm").onclick = q(".cl").onclick = () => draw();
    function frame(t) {
      if (!alive) return; const dt = Math.min(.05, (t - last) / 1000); last = t; const wx = (wasd.has("D") ? 1 : 0) - (wasd.has("A") ? 1 : 0), wy = (wasd.has("S") ? 1 : 0) - (wasd.has("W") ? 1 : 0), k = 1 - Math.exp(-dt * 6);
      cx += (Math.max(-1, Math.min(1, lx + (jx || wx) * .8)) - cx) * k; cy += (Math.max(-1, Math.min(1, ly + (jy || wy) * .5)) - cy) * k; kick *= Math.exp(-dt * 12); hop *= Math.exp(-dt * 5); if (down.has("MOUSE1")) kick = Math.max(kick, .35 + Math.random() * .4);
      cam.style.transform = `translate(${-cx * 4.5 + (Math.random() - .5) * kick}%, ${-cy * 4 + hop * 3 + kick * 1.2}%) scale(${1.12 + zoom * .35 + kick * .012})`; show();
      if (t - mt > 700) { mt = t; const lim = Math.min(hz, mode ? 118 : 60); mon[0].textContent = Math.round(lim - Math.random() * 3); mon[1].textContent = Math.round((mode ? 71 : 58) + Math.random() * 3); mon[2].textContent = ((mode ? 7.6 : 4.1) + Math.random() * .7).toFixed(1); }
      requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame); live = () => { alive = false; clearTimeout(go); clearTimeout(bell); removeEventListener("keydown", kd); removeEventListener("keyup", kd); v.pause(); };
  }
  draw(); onLanguage(draw);
})();
