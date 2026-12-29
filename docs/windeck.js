/* A small copy of WinDeck: the menu of games, and one tiny game under the on-screen gamepad. The games are invented. */
(() => {
  const box = document.querySelector("#demo"); if (!box) return;
  const cover = (a, b, art) => `<svg viewBox="0 0 90 120" preserveAspectRatio="xMidYMid slice"><defs><linearGradient id="g${a.slice(1)}" x1="0" y1="0" x2=".4" y2="1"><stop stop-color="${a}"/><stop offset="1" stop-color="${b}"/></linearGradient></defs><rect width="90" height="120" fill="url(#g${a.slice(1)})"/>${art}</svg>`;
  const GAMES = [
    { n: ["Звездопад", "Starfall"], h: 14, c: "#3949ab", o: true, a: cover("#3949ab", "#0d1238", '<circle cx="62" cy="30" r="13" fill="#ffe9a8"/><path d="M12 62l3 7 7 1-5 5 1 7-6-4-6 4 1-7-5-5 7-1zM40 82l2 5 5 1-4 3 1 5-4-3-4 3 1-5-4-3 5-1zM64 60l2 5 5 1-4 3 1 5-4-3-4 3 1-5-4-3 5-1z" fill="#ffd54f"/>') },
    { n: ["Горный перевал", "Mountain Pass"], h: 6, c: "#00796b", a: cover("#80cbc4", "#00443c", '<path d="M0 86l24-38 16 22 18-30 32 46v34H0z" fill="#00352f"/><path d="M58 40l8 12-8 4-7-4z" fill="#fff"/>') },
    { n: ["Ночная гонка", "Night Race"], h: 21, c: "#c2185b", a: cover("#c2185b", "#1a0720", '<path d="M36 50h18l26 70H10z" fill="#12040f"/><path d="M44 58h2l1 10h-4zM43 76h4l2 14h-8zM41 98h8l3 22H38z" fill="#ffe082"/><circle cx="45" cy="36" r="15" fill="#ff8a65"/>') },
    { n: ["Глубина", "The Deep"], h: 3, c: "#0277bd", a: cover("#4fc3f7", "#01263f", '<path d="M18 66q20-22 44 0l12-9v18l-12-9q-24 22-44 0z" fill="#ff7043"/><circle cx="29" cy="64" r="2.500" fill="#111"/><g fill="none" stroke="#b3e5fc"><circle cx="16" cy="44" r="3"/><circle cx="22" cy="32" r="2"/><circle cx="14" cy="20" r="4"/></g>') },
    { n: ["Башня", "The Tower"], h: 9, c: "#6d4c41", a: cover("#ffb74d", "#4e2a14", '<path d="M32 34h6v6h5v-6h5v6h5v-6h6v14h-3l3 62H31l3-62h-2z" fill="#2b1509"/><path d="M42 84h7v26h-7z" fill="#ffcc80"/>') },
    { n: ["Садовник", "Gardener"], h: 17, c: "#558b2f", a: cover("#dce775", "#33691e", '<path d="M45 110V56M45 78q-22-2-24-22 22 0 24 22zM45 68q0-24 24-28 0 26-24 28z" fill="#1b5e20" stroke="#1b5e20" stroke-width="3"/>') }];
  let at = 0, tab = 0, stopGame = null;
  const time = () => new Date().toLocaleTimeString(ru() ? "ru" : "en", { hour: "2-digit", minute: "2-digit" });
  function draw() {
    if (stopGame) { stopGame(); stopGame = null; }
    const tabs = [T("Игры", "Games"), T("Программы", "Apps"), T("Система", "System")];
    const list = tab === 0 ? GAMES : tab === 1 ? [{ n: ["Браузер", "Browser"], c: "#1565c0", a: cover("#90caf9", "#0d47a1", '<circle cx="45" cy="52" r="22" fill="none" stroke="#fff" stroke-width="4"/><path d="M23 52h44M45 30q16 22 0 44M45 30q-16 22 0 44" fill="none" stroke="#fff" stroke-width="3"/>') }, { n: ["Проводник", "Files"], c: "#f9a825", a: cover("#ffe082", "#a66a00", '<path d="M18 38h20l6 7h28v32H18z" fill="#fff8e1"/>') }]
      : [{ n: ["Производительность", "Performance"], c: "#d84315", a: cover("#ff8a65", "#5d1700", '<path d="M50 24L28 62h14l-6 32 28-42H48z" fill="#fff"/>') }, { n: ["Геймпад", "Touch gamepad"], c: "#5e35b1", a: cover("#b39ddb", "#311b92", '<rect x="16" y="42" width="58" height="34" rx="17" fill="#fff"/><path d="M31 52v14M24 59h14" stroke="#311b92" stroke-width="4"/><circle cx="58" cy="55" r="3.500" fill="#311b92"/><circle cx="64" cy="63" r="3.500" fill="#311b92"/>') }, { n: ["Рабочий стол", "Desktop"], c: "#00838f", a: cover("#80deea", "#004b52", '<rect x="16" y="36" width="58" height="38" rx="4" fill="#fff"/><path d="M36 84h18" stroke="#fff" stroke-width="5"/>') }];
    at = Math.min(at, list.length - 1);
    box.innerHTML = `<div class="amb"></div><div class="bar"><i>LB</i>${tabs.map((t, i) => `<button type="button" aria-pressed="${i === tab}">${t}</button>`).join("")}<i>RB</i><time>${time()}</time></div>
      <div class="row">${list.map(g => `<button type="button" class="tile2">${g.a}<b>${esc(T(...g.n))}</b></button>`).join("")}</div>
      <div class="foot"><div><h3></h3><p></p></div><button type="button" class="play"></button></div>
      <div class="toast"><span class="av">АС</span><div><b>${T("Анна Смирнова", "Anna Smirnova")}</b><span>${T("Встречаемся сегодня в семь?", "Are we still meeting at seven?")}</span></div><button type="button">${T("Уже еду", "On my way")}</button></div>`;
    const row = box.querySelector(".row"), tiles = [...row.children];
    const pick = (i, focus) => {
      at = Math.max(0, Math.min(list.length - 1, i)); const g = list[at];
      tiles.forEach((t, k) => { t.classList.toggle("sel", k === at); t.tabIndex = k === at ? 0 : -1; }); box.querySelector(".amb").style.background = `radial-gradient(circle at 50% 40%, ${g.c}, transparent 70%)`;
      box.querySelector(".foot h3").textContent = T(...g.n); box.querySelector(".foot p").textContent = tab === 0 ? T(`Сыграно: ${g.h} ч`, `Played: ${g.h} h`) + (g.o ? T(" · эту можно запустить", " · this one can be started") : "") : tab === 1 ? T("Программа", "App") : T("Выключено", "Off");
      box.querySelector(".play").textContent = tab === 0 ? T("Играть", "Play") : tab === 1 ? T("Открыть", "Open") : T("Включить", "Turn on");
      setTimeout(() => { const t = tiles[at], c = t.offsetLeft + t.offsetWidth / 2 - box.clientWidth / 2, max = row.scrollWidth - box.clientWidth; row.style.translate = `${-Math.max(0, Math.min(Math.max(0, max), c))}px 0`; }, 30);
      if (focus) tiles[at].focus({ preventScroll: true });
    };
    tiles.forEach((t, i) => { t.onclick = () => i === at && tab === 0 ? start() : pick(i, true); });
    [...box.querySelectorAll(".bar button")].forEach((b, i) => { b.onclick = () => { tab = i; at = 0; draw(); }; });
    box.querySelector(".play").onclick = e => { if (tab === 0) start(); else if (tab === 2) { const p = box.querySelector(".foot p"), on = p.dataset.on !== "1"; p.dataset.on = on ? "1" : ""; p.textContent = on ? T("Включено", "On") : T("Выключено", "Off"); e.target.textContent = on ? T("Выключить", "Turn off") : T("Включить", "Turn on"); } };
    let x0 = null; row.onpointerdown = e => { x0 = e.clientX; }; row.onpointerup = e => { if (x0 !== null && Math.abs(e.clientX - x0) > 40) pick(at + (e.clientX < x0 ? 1 : -1)); x0 = null; };
    box.onkeydown = e => { if (stopGame) return; const k = e.key; if (k === "ArrowRight" || k === "ArrowLeft") { e.preventDefault(); pick(at + (k === "ArrowRight" ? 1 : -1), true); } };
    pick(at);
  }
  function start() {   // collect the stars: the stick moves, the button makes a leap; the keys on top are what the game receives
    const g = el(`<div class="game"><canvas></canvas><div class="pad"><span class="score"></span><div class="keys"></div><button type="button" class="quit">${T("Выйти в меню", "Back to the menu")}</button><div class="stick"><u></u></div><button type="button" class="b a" aria-label="A">A</button><button type="button" class="b x" aria-label="X">X</button></div></div>`);
    box.append(g); const cv = g.querySelector("canvas"), c = cv.getContext("2d"), stick = g.querySelector(".stick"), knob = stick.firstElementChild, keys = g.querySelector(".keys"), score = g.querySelector(".score"), down = new Set();
    let W = 0, H = 0, x = .5, y = .45, vx = 0, vy = 0, jx = 0, jy = 0, n = 0, boost = 0, magnet = 0, alive = true, last = performance.now(), shown = "", told = false; const stars = [], sky = Array.from({ length: 70 }, () => [Math.random(), Math.random(), Math.random() * 1.6 + .3]);
    const add = () => stars.push({ x: .06 + Math.random() * .88, y: .14 + Math.random() * .56, t: Math.random() * 6 }); for (let i = 0; i < 5; i++) add();
    const size = () => { const d = Math.min(2, devicePixelRatio || 1); W = g.clientWidth; H = g.clientHeight; cv.width = W * d; cv.height = H * d; c.setTransform(d, 0, 0, d, 0, 0); }; size(); addEventListener("resize", size);
    const move = e => { const r = stick.getBoundingClientRect(), m = r.width / 2; let a = (e.clientX - r.left - m) / m, b = (e.clientY - r.top - m) / m; const l = Math.hypot(a, b); if (l > 1) { a /= l; b /= l; } jx = a; jy = b; knob.style.transform = `translate(${a * m * .55}px, ${b * m * .55}px)`; };
    stick.onpointerdown = e => { stick.setPointerCapture(e.pointerId); move(e); stick.onpointermove = move; }; stick.onpointerup = stick.onpointercancel = () => { stick.onpointermove = null; jx = jy = 0; knob.style.transform = ""; };
    const press = (b, on) => { const k = b === "a" ? "SPACE" : "E"; on ? down.add(k) : down.delete(k); g.querySelector(`.${b}`).classList.toggle("on", on); if (on && b === "a") boost = .22; if (on && b === "x") magnet = 1.2; };
    for (const b of ["a", "x"]) { const q = g.querySelector(`.${b}`); q.onpointerdown = e => { q.setPointerCapture(e.pointerId); press(b, true); }; q.onpointerup = q.onpointercancel = () => press(b, false); }
    const wasd = new Set(), kd = e => { const k = { ArrowLeft: "A", ArrowRight: "D", ArrowUp: "W", ArrowDown: "S", KeyA: "A", KeyD: "D", KeyW: "W", KeyS: "S" }[e.code]; if (!alive) return; if (k) { e.preventDefault(); e.type === "keydown" ? wasd.add(k) : wasd.delete(k); } else if (e.code === "Space" || e.code === "KeyE") { e.preventDefault(); if (!e.repeat) press(e.code === "Space" ? "a" : "x", e.type === "keydown"); } else if (e.code === "Escape" && e.type === "keydown") draw(); };
    addEventListener("keydown", kd); addEventListener("keyup", kd);
    g.querySelector(".quit").onclick = () => draw();
    function frame(t) {
      if (!alive) return; const dt = Math.min(.05, (t - last) / 1000); last = t;
      const kx = (wasd.has("D") ? 1 : 0) - (wasd.has("A") ? 1 : 0), ky = (wasd.has("S") ? 1 : 0) - (wasd.has("W") ? 1 : 0), ax = jx || kx, ay = jy || ky, sp = boost > 0 ? 1.7 : .62; boost -= dt; magnet -= dt;
      vx += (ax * sp - vx) * Math.min(1, dt * 9); vy += (ay * sp - vy) * Math.min(1, dt * 9); x = Math.max(.02, Math.min(.98, x + vx * dt * .8)); y = Math.max(.08, Math.min(.96, y + vy * dt * .8 * W / H * .8));
      const d = [...(ay < -.35 ? ["W"] : []), ...(ax < -.35 ? ["A"] : []), ...(ay > .35 ? ["S"] : []), ...(ax > .35 ? ["D"] : []), ...down], s = d.join(); if (s !== shown) { shown = s; keys.innerHTML = d.map(k => `<kbd>${k}</kbd>`).join(""); }
      c.fillStyle = "#0b1020"; c.fillRect(0, 0, W, H); for (const [a, b, r] of sky) { c.fillStyle = `rgba(255,255,255,${.25 + r * .3})`; c.fillRect(((a - x * .04 * r) % 1 + 1) % 1 * W, ((b - y * .04 * r) % 1 + 1) % 1 * H, r, r); }
      for (let i = stars.length - 1; i >= 0; i--) { const q = stars[i]; q.t += dt * 3; const dx = (x - q.x) * W, dy = (y - q.y) * H, l = Math.hypot(dx, dy); if (magnet > 0 && l < 240) { q.x += dx / W * dt * 5; q.y += dy / H * dt * 5; } if (l < 30) { stars.splice(i, 1); add(); n++; if (n === 4 && !told) { told = true; const m = box.querySelector(".toast"); m.classList.add("on"); m.querySelector("button").onclick = () => m.classList.remove("on"); setTimeout(() => m.classList.remove("on"), 5200); } continue; } const r = 9 + Math.sin(q.t) * 1.6; c.save(); c.translate(q.x * W, q.y * H); c.rotate(q.t * .2); c.fillStyle = "#ffd54f"; c.beginPath(); for (let k = 0; k < 10; k++) { const a = Math.PI * k / 5 - Math.PI / 2, z = k % 2 ? r * .46 : r; c.lineTo(Math.cos(a) * z, Math.sin(a) * z); } c.fill(); c.restore(); }
      if (magnet > 0) { c.strokeStyle = `rgba(144,202,249,${magnet * .6})`; c.lineWidth = 2; c.beginPath(); c.arc(x * W, y * H, 240 * (1 - magnet / 1.2) + 20, 0, 7); c.stroke(); }
      const an = Math.atan2(vy, vx); c.save(); c.translate(x * W, y * H); c.rotate(Math.hypot(vx, vy) > .05 ? an : -Math.PI / 2); if (Math.hypot(vx, vy) > .1) { c.fillStyle = "#ff8a65"; c.beginPath(); c.moveTo(-12, -5); c.lineTo(-20 - Math.random() * (boost > 0 ? 26 : 9), 0); c.lineTo(-12, 5); c.fill(); } c.fillStyle = "#eceff1"; c.beginPath(); c.moveTo(18, 0); c.lineTo(-12, -11); c.lineTo(-7, 0); c.lineTo(-12, 11); c.fill(); c.restore();
      score.textContent = "★ " + n; requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
    stopGame = () => { alive = false; removeEventListener("keydown", kd); removeEventListener("keyup", kd); removeEventListener("resize", size); };
  }
  draw(); onLanguage(draw);
})();
