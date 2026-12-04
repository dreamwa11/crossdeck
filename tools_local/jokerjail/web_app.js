/* ---------------- drawing: the 480x800 panel, 1-bit ---------------- */
const W = 480, H = 800;
const cv = document.getElementById('screen');
const ctx = cv.getContext('2d');
ctx.imageSmoothingEnabled = false;
const img = {};
// The firmware's Rubik cuts; fontconvert sizes are points at 150 dpi.
const FACES = { tile: 8, button: 12, ui: 17, display: 25, large: 37, huge: 53 };
const fontOf = (f, k = 1) => `${(FACES[f] * 150 / 72 * k).toFixed(2)}px Rubik`;
const capCache = {};
function capH(f) {
  if (capCache[f] == null) { ctx.font = fontOf(f); capCache[f] = ctx.measureText('H').actualBoundingBoxAscent; }
  return capCache[f];
}
function widthOf(text, f) { ctx.font = fontOf(f); return ctx.measureText(text).width; }
function fitFace(text, w, faces) { for (const f of faces) if (widthOf(text, f) <= w) return f; return faces[faces.length - 1]; }
function say(x, y, w, h, text, f, align = 'center', white = false, greyInk = false) {
  let k = 1;
  ctx.font = fontOf(f);
  const tw = ctx.measureText(text).width;
  if (tw > w && w > 0) { k = w / tw; ctx.font = fontOf(f, k); }
  ctx.fillStyle = white ? '#fff' : greyInk ? grey() : '#000';
  ctx.textAlign = align;
  ctx.textBaseline = 'alphabetic';
  const tx = align === 'center' ? x + w / 2 : align === 'right' ? x + w : x;
  ctx.fillText(text, Math.round(tx), Math.round(y + (h + capH(f) * k) / 2));
}
// Up to two centred lines, broken at spaces.
function prose(x, y, w, h, text, f) {
  const words = text.split(' ');
  let lines = [text];
  if (widthOf(text, f) > w) {
    let best = null;
    for (let i = 1; i < words.length; ++i) {
      const a = words.slice(0, i).join(' '), b = words.slice(i).join(' ');
      const m = Math.max(widthOf(a, f), widthOf(b, f));
      if (!best || m < best[0]) best = [m, a, b];
    }
    if (best) lines = [best[1], best[2]];
  }
  const lh = capH(f) * 1.45;
  const top = y + (h - lh * lines.length) / 2;
  lines.forEach((l, i) => say(x, top + i * lh, w, lh, l, f));
}
function rr(x, y, w, h, r) { ctx.beginPath(); ctx.roundRect(x, y, w, h, r); }
function fill(x, y, w, h, color, r = 0) { ctx.fillStyle = color; if (r) { rr(x, y, w, h, r); ctx.fill(); } else ctx.fillRect(x, y, w, h); }
function stroke(x, y, w, h, color, t, r = 0) {
  ctx.strokeStyle = color; ctx.lineWidth = t;
  rr(x + t / 2, y + t / 2, w - t, h - t, Math.max(0, r - t / 2)); ctx.stroke();
}
let greyPat = null;
function grey() {
  if (!greyPat) {
    const p = document.createElement('canvas'); p.width = p.height = 2;
    const pc = p.getContext('2d'); pc.fillStyle = '#000'; pc.fillRect(0, 0, 2, 2); pc.fillStyle = '#fff'; pc.fillRect(0, 0, 1, 1);
    greyPat = ctx.createPattern(p, 'repeat');
  }
  return greyPat;
}
function icon(name, x, y) { const im = img[name]; if (im) ctx.drawImage(im, Math.round(x), Math.round(y)); }
function iconAt(name, cx, y) { const im = img[name]; if (im) ctx.drawImage(im, Math.round(cx - im.width / 2), Math.round(y)); }
let hits = [];
const hit = (x, y, w, h, fn) => hits.push({ x, y, w, h, fn });

/* ---------------- Joker Jailbreak: the rules ----------------
   Ramon Huiskamp's (roofkat) solitaire. The same rules as the PaperMono's
   JokerJailCore: walls 0..3 (top, right, bottom, left), corners 4..7, the
   joker's pile is place 8. Card ids 0..51 = suit * 13 + rank - 1
   (spades, hearts, diamonds, clubs). */
const SAVE = 'crossdeck-jokerjail-v1';
const WALLS = 4, STACKS = 8, JOKER = 8, JOKER_MAX = 3, WALL_DEPTH = 6;
const LEVELS = ['EASY', 'NORMAL', 'HARD'];
const CORNER = [3, 2, 1];
const RANKS = ['A', '2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K'];
const SUITS = ['spades', 'hearts', 'diamonds', 'clubs'];
const rankOf = id => id % 13 + 1;
const suitOf = id => Math.floor(id / 13);
const isRed = id => suitOf(id) === 1 || suitOf(id) === 2;
const rnd = n => { const a = new Uint32Array(1); crypto.getRandomValues(a); return a[0] % n; };

let st = { level: 1, played: 0, won: 0, game: null };
let g = null;
function newGame() {
  const deck = [...Array(52).keys()];
  for (let i = 51; i > 0; --i) { const j = rnd(i + 1); [deck[i], deck[j]] = [deck[j], deck[i]]; }
  let k = 0;
  const stacks = [];
  for (let s = 0; s < STACKS; ++s) { const d = s < WALLS ? WALL_DEPTH : CORNER[st.level]; stacks.push(deck.slice(k, k + d)); k += d; }
  g = { level: st.level, stacks, joker: [], remainder: deck.slice(k), matches: 0, over: 0 };
  settle();
  st.game = g;
}
const openCard = p => p === JOKER ? (g.joker.length ? g.joker[g.joker.length - 1] : -1)
                                  : (g.stacks[p].length ? g.stacks[p][g.stacks[p].length - 1] : -1);
const canPutOnJoker = () => !g.over && g.remainder.length > 0 && g.joker.length < JOKER_MAX;
function check(places) {
  const c = { ok: false, sumRed: 0, sumBlack: 0, nRed: 0, nBlack: 0 };
  if (new Set(places).size !== places.length) return c;
  for (const p of places) {
    const id = openCard(p);
    if (id < 0) return c;
    if (isRed(id)) { c.sumRed += rankOf(id); c.nRed++; } else { c.sumBlack += rankOf(id); c.nBlack++; }
  }
  c.ok = c.nRed > 0 && c.nBlack > 0 && c.sumRed === c.sumBlack && (c.nRed === 1 || c.nBlack === 1);
  return c;
}
function findMatch() {
  const open = [];
  for (let p = 0; p <= JOKER; ++p) if (openCard(p) >= 0) open.push(p);
  for (const a of open) {
    const one = openCard(a);
    const others = open.filter(b => b !== a && isRed(openCard(b)) !== isRed(one));
    for (let mask = 1; mask < (1 << others.length); ++mask) {
      let sum = 0;
      others.forEach((b, i) => { if (mask & (1 << i)) sum += rankOf(openCard(b)); });
      if (sum === rankOf(one)) return [a, ...others.filter((b, i) => mask & (1 << i))];
    }
  }
  return [];
}
const anyMove = () => (g.remainder.length > 0 && g.joker.length < JOKER_MAX) || findMatch().length > 0;
function settle() {
  for (let w = 0; w < WALLS; ++w) if (!g.stacks[w].length && !g.joker.length) { g.over = 1; return; }
  if (!anyMove()) g.over = 2;
}
function match(places) {
  if (g.over || !check(places).ok) return false;
  for (const p of places) { if (p === JOKER) g.joker.pop(); else g.stacks[p].pop(); }
  g.matches++;
  settle();
  return true;
}
function putOnJoker() {
  if (!canPutOnJoker()) return false;
  g.joker.push(g.remainder.pop());
  settle();
  return true;
}

function load() {
  try { const s = JSON.parse(localStorage.getItem(SAVE)); if (s && typeof s.level === 'number') { st = s; g = st.game; } } catch (e) {}
}
function persist() { try { st.game = g; localStorage.setItem(SAVE, JSON.stringify(st)); } catch (e) {} }

/* ---------------- screens: the PaperMono's, pixel for pixel ---------------- */
let screen = 'menu', sel = [], note = null, showEnd = false, rulesPage = 0;
const M = 16, BUTTONS_Y = 740, BUTTON_H = 52;
const CARD_W = 120, CARD_H = 168, GAP_X = 20, GAP_Y = 10, GRID_Y = 54;
const GRID_X = (480 - 3 * CARD_W - 2 * GAP_X) / 2;
const GRID_BOTTOM = GRID_Y + 3 * CARD_H + 2 * GAP_Y;
const CELL = [[1, 0], [2, 1], [1, 2], [0, 1], [2, 0], [2, 2], [0, 2], [0, 0], [1, 1]];
const placeRect = p => [GRID_X + CELL[p][0] * (CARD_W + GAP_X), GRID_Y + CELL[p][1] * (CARD_H + GAP_Y), CARD_W, CARD_H];
function go(s) { screen = s; render(); }
function act(fn) { return () => { fn(); persist(); render(); }; }
const hasGame = () => g && !g.over;

function fitFaceW(text, w, faces) { return fitFace(text, w, faces); }
// Left-aligned lines broken at spaces; returns how many.
function lines(x, y, w, lh, text, f, max, align = 'left') {
  const out = [];
  for (const para of text.split('\n')) {
    let cur = '';
    for (const wd of para.split(' ')) {
      const t = cur ? cur + ' ' + wd : wd;
      if (widthOf(t, f) <= w || !cur) cur = t; else { out.push(cur); cur = wd; }
    }
    out.push(cur);
  }
  out.slice(0, max).forEach((l, i) => say(x, y + i * lh, w, lh, l, f, align));
  return Math.min(out.length, max);
}
function button(x, y, w, h, label, solid, fn) {
  fill(x, y, w, h, solid ? '#000' : '#fff', 6); if (!solid) stroke(x, y, w, h, '#000', 2, 6);
  say(x, y, w, h, label, fitFace(label, w - 16, ['ui', 'button']), 'center', solid); hit(x, y, w, h, fn);
}
function buttonOff(x, y, w, h, label) {
  stroke(x, y, w, h, grey(), 2, 6); say(x, y, w, h, label, fitFace(label, w - 16, ['ui', 'button']), 'center', false, true);
}
function dashed(x, y, w, h, t = 2) {
  for (let xx = x; xx < x + w; xx += 10) { const ww = Math.min(6, x + w - xx); fill(xx, y, ww, t, '#000'); fill(xx, y + h - t, ww, t, '#000'); }
  for (let yy = y; yy < y + h; yy += 10) { const hh = Math.min(6, y + h - yy); fill(x, yy, t, hh, '#000'); fill(x + w - t, yy, t, hh, '#000'); }
}
function pill(cx, y, text, solid) {
  const w = widthOf(text, 'button') + 20, x = cx - w / 2;
  fill(x, y, w, 26, solid ? '#000' : '#fff', 13); stroke(x, y, w, 26, '#000', 2, 13);
  say(x, y, w, 26, text, 'button', 'center', solid);
}
const suitIcon = (id, big, white) => `${SUITS[suitOf(id)]}_${big ? 56 : 28}${white ? '_w' : ''}`;
function cardFace(x, y, w, h, id, selected) {
  fill(x, y, w, h, selected ? '#000' : '#fff', 8); stroke(x, y, w, h, '#000', selected ? 3 : 2, 8);
  say(x + 8, y + 6, w / 2, 40, RANKS[rankOf(id) - 1], 'display', 'left', selected);
  icon(suitIcon(id, false, selected), x + 8, y + 48);
  const top = y + 76;
  iconAt(suitIcon(id, true, selected), x + w / 2, top + (y + h - top - 4 - 56) / 2);
}
function cardBack(x, y, w, h) {
  fill(x, y, w, h, '#fff', 8); stroke(x, y, w, h, '#000', 2, 8);
  fill(x + 6, y + 6, w - 12, h - 12, grey(), 4); stroke(x + 6, y + 6, w - 12, h - 12, '#000', 1, 4);
}
function tapPlace(p) {
  if (g.over || openCard(p) < 0) return;
  note = null;
  const i = sel.indexOf(p);
  if (i >= 0) sel.splice(i, 1); else sel.push(p);
  render();
}
function stackAt(p) {
  const [x, y, w, h] = placeRect(p), s = g.stacks[p], wall = p < WALLS;
  hit(x, y, w, h, () => tapPlace(p));
  if (!s.length) {
    dashed(x + 4, y + 4, w - 8, h - 8);
    if (wall) { say(x, y + h / 2 - 34, w, 30, 'WAY', 'ui'); say(x, y + h / 2 + 2, w, 30, 'OUT', 'ui'); }
    return;
  }
  cardFace(x, y, w, h, s[s.length - 1], sel.includes(p));
  if (s.length - 1 > 0 || wall) pill(x + w / 2, y + h - 14, String(s.length - 1), wall);
}
function jokerAt() {
  const [x, y, w, h] = placeRect(JOKER);
  hit(x, y, w, h, () => tapPlace(JOKER));
  fill(x, y, w, h, '#fff', 8); stroke(x, y, w, h, '#000', 3, 8); stroke(x + 5, y + 5, w - 10, h - 10, '#000', 1, 5);
  iconAt('joker_100', x + w / 2, y + 8 + (h - 40 - 100) / 2);
  say(x, y + h - 36, w, 24, 'JOKER', 'button');
  if (!g.joker.length) return;
  // The top card put on the joker lies across it, turned twelve degrees.
  const id = g.joker[g.joker.length - 1], selected = sel.includes(JOKER);
  const cw = w - 40, ch = h - 44;
  ctx.save();
  ctx.translate(x + w / 2 + 22, y + h / 2 + 6);
  ctx.rotate(12 * Math.PI / 180);
  fill(-cw / 2, -ch / 2, cw, ch, selected ? '#000' : '#fff', 6); stroke(-cw / 2, -ch / 2, cw, ch, '#000', 3, 6);
  say(-cw / 2 + 8, -ch / 2 + 6, cw / 2, 40, RANKS[rankOf(id) - 1], 'display', 'left', selected);
  icon(suitIcon(id, false, selected), -cw / 2 + 8, -ch / 2 + 50);
  iconAt(suitIcon(id, true, selected), 0, ch * 0.32 - 28);
  ctx.restore();
  pill(x + w / 2, y + h - 14, `${g.joker.length}/3`, true);
}
function message() {
  if (note) return note;
  if (!sel.length) {
    if (findMatch().length) return 'Match a card against cards of the other colour that add up to its value.';
    if (canPutOnJoker()) return "No match on the table. Put the remainder's top card on the joker" + (g.joker.length === JOKER_MAX - 1 ? ': its last place.' : '.');
    return 'No match left.';
  }
  const c = check(sel), red = [], black = [];
  for (const p of sel) { const id = openCard(p); if (id >= 0) (isRed(id) ? red : black).push(RANKS[rankOf(id) - 1]); }
  const R = red.join(' + '), B = black.join(' + ');
  if (c.ok) return c.nBlack === 1 ? `Black ${B} = red ${R}. Tap MATCH.` : `Red ${R} = black ${B}. Tap MATCH.`;
  if (!c.nRed || !c.nBlack) return `${c.nRed ? 'Red' : 'Black'} ${c.nRed ? R : B}. Add cards of the other colour that add up to it.`;
  if (c.nRed > 1 && c.nBlack > 1) return `Black ${B}, red ${R}: one card must stand alone against the others.`;
  return `Black ${B} (${c.sumBlack}) and red ${R} (${c.sumRed}) do not add up.`;
}
function afterMove() {
  sel = []; note = null;
  if (g.over) { st.played++; if (g.over === 1) st.won++; showEnd = true; }
  persist(); render();
}
function topBar() {
  const tw = widthOf('Joker Jailbreak', 'ui');
  say(M, 4, tw + 4, 34, 'Joker Jailbreak', 'ui', 'left');
  say(M + tw + 10, 13, widthOf('by roofkat', 'tile') + 6, 22, 'by roofkat', 'tile', 'left', false, true);
  const bx = 480 - M - 38;
  stroke(bx, 2, 38, 37, '#000', 2, 8);
  for (let k = 0; k < 3; ++k) fill(bx + 10, 13 + k * 7, 18, 2, '#000');
  hit(480 - 72, 0, 72, 42, () => { persist(); go('menu'); });
  fill(0, 42, 480, 2, '#000');
}
function ending() {
  const won = g.over === 1;
  say(0, 60, 480, 24, 'JOKER JAILBREAK', 'button', 'center', false, true);
  const title = won ? 'The joker escapes!' : 'Still behind bars';
  say(M, 96, 480 - 2 * M, 64, title, fitFace(title, 480 - 2 * M, ['display', 'ui']));
  fill(60, 176, 360, 2, '#000');
  iconAt('joker_100', 240, 215);
  say(0, 340, 480, 26, `${g.matches} MATCHES  ${LEVELS[g.level]}`, 'button');
  lines(M + 20, 390, 480 - 2 * M - 40, 30, won ? 'A wall is down and nothing is left on the joker. It slips out into the night.'
                                             : 'No card can be matched and nothing more can go on the joker.', 'button', 4, 'center');
  const half = (480 - 2 * M - 10) / 2;
  button(M, BUTTONS_Y, half, BUTTON_H, 'VIEW TABLE', false, () => { showEnd = false; render(); });
  button(480 - M - half, BUTTONS_Y, half, BUTTON_H, 'NEW GAME', true, act(() => { newGame(); sel = []; showEnd = false; }));
}
function drawBoard() {
  if (showEnd) { ending(); return; }
  topBar();
  for (let s = 0; s < STACKS; ++s) stackAt(s);
  jokerAt();
  const dx = M, dy = GRID_BOTTOM + 12, dw = 76, dh = 106;
  if (canPutOnJoker()) hit(dx, dy, dw, dh, () => { if (putOnJoker()) afterMove(); });
  if (g.remainder.length) cardBack(dx, dy, dw, dh); else dashed(dx, dy, dw, dh);
  pill(dx + dw / 2, dy + dh - 14, String(g.remainder.length), false);
  lines(dx + dw + 14, GRID_BOTTOM + 14, 480 - M - dx - dw - 14, 27, message(), 'button', 4);
  const half = (480 - 2 * M - 10) / 2;
  button(M, BUTTONS_Y, half, BUTTON_H, 'HINT', false, () => {
    sel = findMatch();
    note = sel.length ? null : !canPutOnJoker() ? 'No match left.'
         : g.joker.length === JOKER_MAX - 1 ? "No match on the table. Put the remainder's top card on the joker: its last place."
         : "No match on the table. Put the remainder's top card on the joker.";
    render();
  });
  if (sel.length && check(sel).ok) button(480 - M - half, BUTTONS_Y, half, BUTTON_H, 'MATCH', true, () => { if (match(sel)) afterMove(); });
  else buttonOff(480 - M - half, BUTTONS_Y, half, BUTTON_H, 'MATCH');
}
function drawMenu() {
  say(0, 56, 480, 24, 'A SOLITAIRE BY ROOFKAT', 'button', 'center', false, true);
  say(0, 86, 480, 60, 'JOKER', 'large');
  say(0, 146, 480, 60, 'JAILBREAK', 'large');
  fill(60, 226, 360, 2, '#000');
  iconAt('joker_100', 240, 251);
  if (st.played) say(0, 368, 480, 24, `${st.played} GAME${st.played === 1 ? '' : 'S'}  ${st.won} ESCAPE${st.won === 1 ? '' : 'S'}`, 'button');
  const rows = [['CONTINUE', () => { if (hasGame()) go('board'); }],
                ['NEW GAME', act(() => { newGame(); sel = []; note = null; showEnd = false; screen = 'board'; })],
                ['RULES', () => { rulesPage = 0; go('rules'); }],
                [`DIFFICULTY: ${LEVELS[st.level]}`, act(() => { st.level = (st.level + 1) % 3; })]];
  let y = 800 - M - rows.length * 68 + 10;
  rows.forEach(([label, fn], i) => {
    if (i === 0 && !hasGame()) buttonOff(M, y, 480 - 2 * M, 58, label);
    else button(M, y, 480 - 2 * M, 58, label, i === 0 || (i === 1 && !hasGame()), fn);
    y += 68;
  });
}
const RULES = [
  ['Objective', 'The joker is locked in the middle of the table, behind four walls. Clear any one wall and it escapes.\n\nA standard deck, jokers out.'],
  ['The table', 'Four walls of six cards stand on the joker\'s sides, four corners on its diagonals. The top card of each is face up. The rest of the deck is the remainder.\n\nCorners hold three cards on Easy, two on Normal and one on Hard.'],
  ['Matching', 'Tap one card and cards of the other colour that add up to its value, then MATCH. A black 6 takes a red 6, or a red 4 and a red 2.\n\nAce is 1, Jack 11, Queen 12, King 13. The cards under the matched ones turn up.'],
  ['The joker', 'Tap the remainder to put its top card on the joker, up to three. Only the top one is open, and all of them must be matched away before the joker can leave.\n\nUse it when you are stuck.'],
  ['Winning and losing', 'Empty a wall with nothing on the joker and you win. Emptying a corner does not free it.\n\nYou lose when no match is left and nothing more can go on the joker.\n\nClear walls rather than corners: corners keep your options open.'],
  ['Credits', 'Joker Jailbreak is a solitaire card game by Ramon Huiskamp (roofkat), roofkat.itch.io. This is an unofficial fan version.\n\nSuits and joker: game-icons.net (Lorc, Skoll, Delapouite), CC BY 3.0.'],
];
function drawRules() {
  const [title, body] = RULES[rulesPage];
  say(M, 14, 300, 20, 'HOW TO PLAY', 'button', 'left', false, true);
  say(480 - M - 100, 14, 100, 20, `${rulesPage + 1} / ${RULES.length}`, 'button', 'right');
  say(M, 46, 480 - 2 * M, 44, title, 'display', 'left');
  fill(M, 96, 480 - 2 * M, 2, '#000');
  let y = 112;
  for (const para of body.split('\n\n')) { y += lines(M, y, 480 - 2 * M, 30, para, 'button', 12) * 30 + 18; }
  const half = (480 - 2 * M - 10) / 2;
  button(M, BUTTONS_Y, half, BUTTON_H, 'BACK', false, () => { if (rulesPage > 0) { rulesPage--; render(); } else go('menu'); });
  button(480 - M - half, BUTTONS_Y, half, BUTTON_H, rulesPage + 1 < RULES.length ? 'NEXT' : 'DONE', true,
         () => { if (rulesPage + 1 < RULES.length) { rulesPage++; render(); } else go('menu'); });
}

function render() {
  hits = [];
  fill(0, 0, W, H, '#fff');
  ({ menu: drawMenu, board: drawBoard, rules: drawRules })[screen]();
  const im = ctx.getImageData(0, 0, W, H), px = im.data;
  for (let i = 0; i < px.length; i += 4) {
    const v = (px[i] * 299 + px[i + 1] * 587 + px[i + 2] * 114) / 1000 < 128 ? 0 : 255;
    px[i] = px[i + 1] = px[i + 2] = v; px[i + 3] = 255;
  }
  ctx.putImageData(im, 0, 0);
}
function fit() {
  const bare = matchMedia('(max-width: 600px), (display-mode: standalone)').matches;
  const scale = bare ? Math.min(window.innerWidth / W, (window.innerHeight - 8) / H)
                     : Math.min((window.innerWidth - 40) / W, (window.innerHeight - 60) / H, 1.25);
  cv.style.width = Math.floor(W * scale) + 'px'; cv.style.height = Math.floor(H * scale) + 'px';
  cv.style.imageRendering = scale >= 1 ? 'pixelated' : 'auto';
}
cv.addEventListener('click', e => {
  const r = cv.getBoundingClientRect();
  const x = (e.clientX - r.left) * W / r.width, y = (e.clientY - r.top) * H / r.height;
  for (let i = hits.length - 1; i >= 0; --i) {
    const h = hits[i];
    if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) { h.fn(); return; }
  }
});
window.addEventListener('resize', fit);

load();
Promise.all([
  ...Object.entries(ICONS).map(([k, src]) => new Promise(res => { const i = new Image(); i.onload = () => { img[k] = i; res(); }; i.onerror = res; i.src = src; })),
  document.fonts.load('20px Rubik', 'JOKER 0123456789'),
]).then(() => {
  fit();
  if ('serviceWorker' in navigator && /^https?:$/.test(location.protocol)) {
    const hadCopy = !!navigator.serviceWorker.controller;
    let reloaded = false;
    navigator.serviceWorker.addEventListener('controllerchange', () => {
      if (!hadCopy || reloaded) return;
      reloaded = true; persist(); location.reload();
    });
    navigator.serviceWorker.register('sw.js').then(r => r.update()).catch(() => {});
  }
  try { if (navigator.storage && navigator.storage.persist) navigator.storage.persist().catch(() => {}); } catch (e) {}
  screen = hasGame() ? 'board' : 'menu';
  render();
});
