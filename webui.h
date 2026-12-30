// Встроенный веб-интерфейс «Котик Мур» для сервера Yingmao (без внешних зависимостей).
#pragma once

inline const char* YM_WEBUI_HTML = R"YMHTML(<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Котик Мур — Теневой кот</title>
<style>
  :root {
    --bg: #0c0d17; --side: #121423; --panel: #181b2e; --panel2: #202542; --panel3: #292f52;
    --line: #2d3456; --text: #eef0fb; --muted: #9097bc; --faint: #6a7196;
    --accent: #8b7bff; --accent2: #4fd1c5; --warm: #ffb86b; --danger: #ff8c8c;
    --user: #2c3260; --bot: #1a1f36;
  }
  * { box-sizing: border-box; }
  html, body { height: 100%; margin: 0; }
  body {
    background: var(--bg);
    color: var(--text); font: 15px/1.55 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    overflow: hidden;
  }
  .app { display: flex; height: 100vh; width: 100%; }

  /* ---------- боковая панель ---------- */
  aside {
    width: 320px; flex: none; display: flex; flex-direction: column;
    background: var(--side); border-right: 1px solid var(--line); overflow-y: auto;
    transition: margin-left .22s ease;
  }
  .brand { padding: 15px 16px 11px; display: flex; align-items: center; gap: 11px; }
  .logo { width: 38px; height: 38px; flex: none; border-radius: 12px; display: grid; place-items: center;
    font-size: 21px; background: linear-gradient(135deg, var(--accent), var(--accent2));
    box-shadow: 0 6px 20px rgba(123,104,255,.35); }
  .brand .name { font-weight: 700; font-size: 15.5px; }
  .brand .sub { color: var(--muted); font-size: 11.5px; }
  .panel { padding: 11px 14px; border-top: 1px solid rgba(45,52,86,.6); }
  .sec-title { display: flex; align-items: center; justify-content: space-between;
    font-size: 11px; text-transform: uppercase; letter-spacing: .08em; color: var(--faint);
    font-weight: 600; margin-bottom: 8px; }
  .mini-btn { font-size: 11.5px; padding: 4px 9px; border-radius: 8px; line-height: 1.2; }

  /* чаты */
  .chat-list { display: flex; flex-direction: column; gap: 4px; max-height: 28vh; overflow-y: auto; margin: 0 -4px; padding: 0 4px; }
  .chat-item { display: flex; align-items: center; gap: 6px; padding: 7px 9px; border-radius: 10px;
    border: 1px solid transparent; cursor: pointer; color: var(--muted); font-size: 13px; transition: all .12s ease; }
  .chat-item:hover { background: var(--panel); color: var(--text); }
  .chat-item.active { background: rgba(139,123,255,.14); border-color: rgba(139,123,255,.45); color: var(--text); }
  .chat-item .ttl { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .chat-item .del { flex: none; border: none; background: transparent; color: var(--faint); padding: 2px 5px;
    border-radius: 6px; font-size: 14px; line-height: 1; }
  .chat-item .del:hover { background: rgba(255,140,140,.16); color: var(--danger); }

  /* модель */
  .model-select { position: relative; }
  select {
    width: 100%; appearance: none; -webkit-appearance: none; font: inherit; font-size: 13px;
    color: var(--text); background: var(--panel2); border: 1px solid var(--line);
    border-radius: 10px; padding: 8px 30px 8px 11px; cursor: pointer; outline: none;
    transition: border-color .15s ease, box-shadow .15s ease;
  }
  select:hover { border-color: var(--accent); }
  select:focus { border-color: var(--accent); box-shadow: 0 0 0 3px rgba(139,123,255,.14); }
  select:disabled { opacity: .55; cursor: default; }
  .model-select::after { content: "▾"; position: absolute; right: 11px; top: 50%; transform: translateY(-50%);
    color: var(--muted); pointer-events: none; font-size: 12px; }
  #modelMeta { color: var(--muted); font-size: 11.5px; margin-top: 6px; line-height: 1.45; }

  /* контекст */
  .ctx-grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 5px; }
  .ctx-btn { font-size: 12px; padding: 6px 0; border-radius: 8px; text-align: center; background: var(--panel); color: var(--muted); }
  .ctx-btn:hover { color: var(--text); border-color: var(--accent); }
  .ctx-btn.active { background: rgba(139,123,255,.18); border-color: var(--accent); color: #d8d2ff; font-weight: 700; }
  .ctx-btn:disabled { opacity: .35; }
  .ctx-note { color: var(--faint); font-size: 11px; margin-top: 6px; line-height: 1.35; }

  /* параметры */
  .ctrl { margin-bottom: 12px; }
  .ctrl:last-child { margin-bottom: 0; }
  .row { display: flex; align-items: baseline; justify-content: space-between; gap: 8px; margin-bottom: 4px; }
  .row label { font-size: 12.5px; color: var(--text); }
  .row output { font-size: 12.5px; font-weight: 700; color: #cfc7ff; font-variant-numeric: tabular-nums; }
  .hint { color: var(--muted); font-size: 11.5px; line-height: 1.4; margin-top: 4px; min-height: 15px; }
  input[type=range] { -webkit-appearance: none; appearance: none; width: 100%; height: 5px; border-radius: 999px;
    outline: none; background: #262c4c; cursor: pointer; }
  input[type=range]::-webkit-slider-thumb { -webkit-appearance: none; width: 16px; height: 16px; margin-top: -5.5px;
    border-radius: 50%; background: #fff; border: 3px solid var(--accent); box-shadow: 0 2px 8px rgba(0,0,0,.45); }
  input[type=range]::-moz-range-thumb { width: 11px; height: 11px; border-radius: 50%; background: #fff;
    border: 3px solid var(--accent); box-shadow: 0 2px 8px rgba(0,0,0,.45); }
  details { margin-top: 4px; }
  details summary { cursor: pointer; font-size: 12.5px; color: var(--muted); padding: 3px 0; list-style: none; }
  details summary::-webkit-details-marker { display: none; }
  details summary::before { content: "▸ "; color: var(--accent); }
  details[open] summary::before { content: "▾ "; }
  details textarea { width: 100%; min-height: 76px; margin-top: 6px; font-size: 12.5px; }
  .reset { width: 100%; font-size: 12px; padding: 6px 10px; color: var(--muted); }
  /* панель настроек под полем ввода (как в llama.cpp) */
  .genbar { max-width: 860px; margin: 8px auto 0; display: flex; align-items: center; gap: 6px; flex-wrap: wrap; }
  .gen-chip { display: inline-flex; align-items: center; gap: 5px; font-size: 11.5px; color: var(--muted);
    border: 1px solid var(--line); background: rgba(255,255,255,.025); padding: 4px 9px; border-radius: 999px; cursor: pointer; transition: all .15s ease; }
  .gen-chip:hover { border-color: var(--accent); color: var(--text); }
  .gen-chip b { color: var(--text); font-weight: 600; font-variant-numeric: tabular-nums; }
  #genBtn { font-size: 12px; padding: 5px 11px; border-radius: 999px; color: var(--muted); }
  #genBtn.active { border-color: var(--accent); background: rgba(139,123,255,.16); color: #d6d0ff; }
  #genPanel { max-width: 860px; margin: 8px auto 0; display: none; animation: slideUp .18s ease; }
  #genPanel.open { display: block; }
  @keyframes slideUp { from { opacity: 0; transform: translateY(6px); } to { opacity: 1; transform: none; } }
  .gen-card { background: rgba(22,26,44,.92); border: 1px solid var(--line); border-radius: 15px; padding: 13px 14px;
    display: grid; grid-template-columns: 1fr 1fr; gap: 14px 18px; }
  .gen-card .ctrl { margin: 0; }
  .gen-card .full { grid-column: 1 / -1; }
  .gen-card .dark-ta { width: 100%; min-height: 66px; margin-top: 6px; font-size: 12.5px; }
  .gen-card .reset { margin-top: 0; }
  @media (max-width: 700px) { .gen-card { grid-template-columns: 1fr; } }
  .side-foot { margin-top: auto; padding: 11px 16px; color: var(--faint); font-size: 11.5px;
    border-top: 1px solid rgba(45,52,86,.6); }

  /* ---------- основная область ---------- */
  main { flex: 1; min-width: 0; display: flex; flex-direction: column;
    background:
      radial-gradient(1000px 600px at 85% -10%, rgba(92,62,200,.30) 0%, transparent 58%),
      radial-gradient(800px 500px at -5% 110%, rgba(24,120,116,.22) 0%, transparent 55%),
      var(--bg); }
  header { display: flex; align-items: center; gap: 10px; padding: 10px 16px;
    border-bottom: 1px solid var(--line); background: rgba(14,16,29,.72);
    backdrop-filter: blur(12px); -webkit-backdrop-filter: blur(12px); z-index: 5; }
  #menuBtn { display: none; padding: 6px 10px; }
  .h-title { font-weight: 700; font-size: 14.5px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 45vw; }
  .h-sub { color: var(--muted); font-size: 11.5px; }
  .spacer { flex: 1; }
  .pill { font-size: 11.5px; color: var(--muted); border: 1px solid var(--line);
    background: rgba(255,255,255,.025); padding: 4px 10px; border-radius: 999px; white-space: nowrap; }
  button { font: inherit; cursor: pointer; border-radius: 11px; border: 1px solid var(--line);
    background: var(--panel2); color: var(--text); padding: 8px 13px; transition: all .15s ease; }
  button:hover { border-color: var(--accent); background: var(--panel3); }
  button:active { transform: translateY(1px); }
  button:disabled { opacity: .45; cursor: default; transform: none; }

  #chat { flex: 1; overflow-y: auto; padding: 18px 16px 8px; scroll-behavior: smooth; }
  .wrap { max-width: 860px; margin: 0 auto; }
  .msg { display: flex; gap: 10px; margin: 0 0 14px; animation: pop .2s ease; }
  @keyframes pop { from { opacity: 0; transform: translateY(6px); } to { opacity: 1; transform: none; } }
  .msg.user { flex-direction: row-reverse; }
  .avatar { flex: none; width: 34px; height: 34px; border-radius: 11px; display: grid; place-items: center;
    font-size: 17px; background: linear-gradient(135deg, #232946, #1a2036); border: 1px solid var(--line); }
  .msg.user .avatar { background: linear-gradient(135deg, #3a4278, #2b3160); }
  .col { max-width: 80%; display: flex; flex-direction: column; gap: 4px; }
  .msg.user .col { align-items: flex-end; }
  .bubble { padding: 10px 14px; border-radius: 15px; background: var(--bot);
    border: 1px solid var(--line); white-space: pre-wrap; word-wrap: break-word; line-height: 1.6;
    box-shadow: 0 4px 18px rgba(0,0,0,.18); }
  .msg.assistant .bubble { border-top-left-radius: 5px; }
  .msg.user .bubble { background: linear-gradient(135deg, #2f3568, #272c58); border-color: #3e4785; border-top-right-radius: 5px; }
  .bubble .who { font-size: 11px; color: var(--muted); margin-bottom: 2px; letter-spacing: .3px; }
  .cursor::after { content: "▍"; color: var(--accent2); animation: blink 1s steps(1) infinite; margin-left: 1px; }
  @keyframes blink { 50% { opacity: 0; } }
  .meta-row { display: flex; align-items: center; gap: 6px; flex-wrap: wrap; min-height: 18px; }
  .stats { font-size: 11px; color: var(--faint); }
  .act { font-size: 11px; padding: 2px 8px; border-radius: 8px; color: var(--muted); background: transparent;
    border: 1px solid transparent; }
  .act:hover { border-color: var(--line); background: var(--panel2); color: var(--text); }
  .empty { text-align: center; color: var(--muted); margin-top: 10vh; }
  .empty h2 { color: var(--text); font-size: 24px; margin: 10px 0 4px; }
  .empty .cat { font-size: 54px; filter: drop-shadow(0 8px 24px rgba(139,123,255,.45)); }
  .sugg { display: flex; flex-wrap: wrap; gap: 9px; justify-content: center; margin-top: 20px; }
  .sugg button { background: rgba(31,36,59,.75); border-radius: 999px; padding: 8px 15px; font-size: 13px; }
  .sugg button:hover { background: rgba(139,123,255,.14); }

  footer { border-top: 1px solid var(--line); background: rgba(14,16,29,.78);
    backdrop-filter: blur(12px); -webkit-backdrop-filter: blur(12px); padding: 11px 16px 12px; }
  .composer { max-width: 860px; margin: 0 auto; display: flex; gap: 8px; align-items: flex-end; }
  textarea { flex: 1; resize: none; min-height: 46px; max-height: 180px; padding: 11px 14px; font: inherit;
    color: var(--text); background: var(--panel); border: 1px solid var(--line); border-radius: 13px; outline: none;
    transition: border-color .15s ease, box-shadow .15s ease; }
  textarea:focus { border-color: var(--accent); box-shadow: 0 0 0 3px rgba(139,123,255,.14); }
  #send { height: 46px; padding: 0 20px; background: linear-gradient(135deg, var(--accent), #6a5cff);
    border: none; font-weight: 600; box-shadow: 0 6px 20px rgba(107,92,255,.32); }
  #send:hover { filter: brightness(1.08); }
  #stop { height: 46px; display: none; border-color: rgba(255,140,140,.5); color: #ffc4c4; }
  .status-line { max-width: 860px; margin: 7px auto 0; display: flex; gap: 8px; align-items: center;
    font-size: 11.5px; color: var(--faint); min-height: 16px; }
  .status-line .err { color: var(--danger); }

  @media (max-width: 860px) {
    aside { position: fixed; left: 0; top: 0; bottom: 0; z-index: 30; margin-left: -330px;
      box-shadow: 12px 0 40px rgba(0,0,0,.45); }
    aside.open { margin-left: 0; }
    #menuBtn { display: inline-block; }
    .col { max-width: 88%; }
    .h-sub { display: none; }
    .pill.opt { display: none; }
  }
</style>
</head>
<body>
<div class="app">
  <aside id="sidebar">
    <div class="brand">
      <div class="logo">🐾</div>
      <div>
        <div class="name">Котик Мур</div>
        <div class="sub">Теневой кот · MurPack</div>
      </div>
    </div>

    <div class="panel">
      <div class="sec-title"><span>Чаты</span><button class="mini-btn" id="newChatBtn">＋ Новый</button></div>
      <div class="chat-list" id="chatList"></div>
    </div>

    <div class="panel">
      <div class="sec-title">Модель</div>
      <div class="model-select">
        <select id="modelSelect" title="Выбрать модель .mur"><option>загрузка…</option></select>
      </div>
      <div id="modelMeta"></div>
    </div>

    <div class="panel">
      <div class="sec-title">Контекст</div>
      <div class="ctx-grid" id="ctxGrid">
        <button class="ctx-btn" data-ctx="1024">1k</button>
        <button class="ctx-btn" data-ctx="4096">4k</button>
        <button class="ctx-btn" data-ctx="8192">8k</button>
        <button class="ctx-btn" data-ctx="16384">16k</button>
        <button class="ctx-btn" data-ctx="32768">32k</button>
        <button class="ctx-btn" data-ctx="65536">64k</button>
        <button class="ctx-btn" data-ctx="131072">128k</button>
      </div>
      <div class="ctx-note" id="ctxNote">Сколько токенов модель помнит в диалоге. Больше обучающего контекста — качество на длинном хвосте может падать.</div>
    </div>

    <div class="side-foot">Librenox · движок Yingmao (MIT)</div>
  </aside>

  <main>
    <header>
      <button id="menuBtn" title="Панель">☰</button>
      <div>
        <div class="h-title" id="chatTitle">Новый чат</div>
        <div class="h-sub">Локальная модель · без облака и CUDA</div>
      </div>
      <div class="spacer"></div>
      <span class="pill opt" id="ctxPill">ctx 1024</span>
      <span class="pill opt" id="modePill">CPU</span>
    </header>

    <div id="chat">
      <div class="empty" id="empty">
        <div class="cat">🐾</div>
        <h2>Привет, я Котик Мур</h2>
        <div>Ассистент Librenox. Спроси что-нибудь — отвечу по-русски.</div>
        <div class="sugg">
          <button onclick="ask(this.textContent)">Кто ты?</button>
          <button onclick="ask(this.textContent)">Расскажи о Librenox</button>
          <button onclick="ask(this.textContent)">Что такое формат .mur?</button>
          <button onclick="ask(this.textContent)">Придумай короткое поздравление с Новым годом</button>
        </div>
      </div>
      <div class="wrap" id="wrap"></div>
    </div>

    <footer>
      <div id="genPanel">
        <div class="gen-card">
          <div class="ctrl">
            <div class="row"><label for="temp">🌡 Температура</label><output id="tempVal">0.70</output></div>
            <input id="temp" type="range" min="0" max="1.5" step="0.05" value="0.7">
            <div class="hint" id="tempHint"></div>
          </div>
          <div class="ctrl">
            <div class="row"><label for="maxTok">📝 Макс. токенов</label><output id="maxTokVal">256</output></div>
            <input id="maxTok" type="range" min="32" max="2048" step="32" value="256">
            <div class="hint" id="maxTokHint"></div>
          </div>
          <div class="ctrl">
            <div class="row"><label for="topP">Top-P</label><output id="topPVal">0.95</output></div>
            <input id="topP" type="range" min="0.05" max="1" step="0.05" value="0.95">
            <div class="hint" id="topPHint"></div>
          </div>
          <div class="ctrl">
            <div class="row"><label for="topK">Top-K</label><output id="topKVal">40</output></div>
            <input id="topK" type="range" min="0" max="200" step="5" value="40">
            <div class="hint" id="topKHint"></div>
          </div>
          <div class="ctrl full" id="wikiOpts" style="display:none">
            <div class="row"><label><input type="checkbox" id="optInternet"> 🌐 Включить интернет</label></div>
            <div class="row" style="margin-top:6px"><label><input type="checkbox" id="optWiki"> 📚 Включить Википедию</label></div>
            <div class="hint">Доступно для моделей, совместимых с Википедией. По умолчанию обе опции выключены.</div>
          </div>
          <div class="ctrl full">
            <details>
              <summary>🪄 Системный промпт (необязательно)</summary>
              <div class="hint">Имя, характер и «Три правила робота» уже вшиты в модель. Поле — если хочешь добавить роль или стиль.</div>
              <textarea id="sysPrompt" class="dark-ta" placeholder="Например: Отвечай как строгий учитель математики."></textarea>
            </details>
          </div>
          <div class="full"><button class="reset" id="resetBtn">Сбросить настройки</button></div>
        </div>
      </div>
      <div class="composer">
        <textarea id="input" rows="1" placeholder="Напиши сообщение… (Enter — отправить, Shift+Enter — новая строка)"></textarea>
        <button id="stop" title="Остановить">Стоп</button>
        <button id="send">Отправить</button>
      </div>
      <div class="genbar">
        <button id="genBtn" title="Настройки генерации">⚙ Настройки</button>
        <span class="gen-chip" id="chipTemp" title="Температура"><span style="color:var(--warm)">🌡</span> <b>0.70</b></span>
        <span class="gen-chip" id="chipTok" title="Макс. токенов"><span style="color:var(--accent2)">📝</span> <b>256</b></span>
        <span class="gen-chip" id="chipTopP" title="Top-P">top_p <b>0.95</b></span>
        <span class="gen-chip" id="chipTopK" title="Top-K">top_k <b>40</b></span>
      </div>
      <div class="status-line"><span id="status"></span></div>
    </footer>
  </main>
</div>

<script>
const chatEl = document.getElementById('chat');
const wrap = document.getElementById('wrap');
const emptyEl = document.getElementById('empty');
const input = document.getElementById('input');
const sendBtn = document.getElementById('send');
const stopBtn = document.getElementById('stop');
const statusEl = document.getElementById('status');
const sidebar = document.getElementById('sidebar');
const chatListEl = document.getElementById('chatList');
const chatTitleEl = document.getElementById('chatTitle');
const ctxPill = document.getElementById('ctxPill');

const els = {
  temp: document.getElementById('temp'), tempVal: document.getElementById('tempVal'), tempHint: document.getElementById('tempHint'),
  topP: document.getElementById('topP'), topPVal: document.getElementById('topPVal'), topPHint: document.getElementById('topPHint'),
  topK: document.getElementById('topK'), topKVal: document.getElementById('topKVal'), topKHint: document.getElementById('topKHint'),
  maxTok: document.getElementById('maxTok'), maxTokVal: document.getElementById('maxTokVal'), maxTokHint: document.getElementById('maxTokHint'),
  sysPrompt: document.getElementById('sysPrompt'),
  optInternet: document.getElementById('optInternet'), optWiki: document.getElementById('optWiki'),
  wikiOpts: document.getElementById('wikiOpts')
};
const DEFAULTS = { temp: 0.7, topP: 0.95, topK: 40, maxTok: 256, sysPrompt: '' };
let busy = false;
let controller = null;

/* ---------- хранилище ---------- */
function lsGet(k, d) {
  try { const v = localStorage.getItem(k); return v === null ? d : v; } catch (e) { return d; }
}
function lsSet(k, v) { try { localStorage.setItem(k, v); } catch (e) {} }

/* ---------- чаты ---------- */
let chats = [];
let curId = null;

function loadChats() {
  try {
    const raw = localStorage.getItem('ym_chats_v1');
    if (raw) chats = JSON.parse(raw);
    if (!Array.isArray(chats)) chats = [];
  } catch (e) { chats = []; }
  chats = chats.filter(c => c && typeof c === 'object' && Array.isArray(c.messages));
  curId = lsGet('ym_cur_chat', null);
  if (!chats.length) {
    createChat(false);
  } else if (!chats.some(c => c.id === curId)) {
    curId = chats[0].id;
    lsSet('ym_cur_chat', curId);
  }
}
function saveChats() {
  try { localStorage.setItem('ym_chats_v1', JSON.stringify(chats)); } catch (e) {}
  lsSet('ym_cur_chat', curId || '');
}
function currentChat() {
  return chats.find(c => c.id === curId) || chats[0];
}
function createChat(render = true) {
  const id = 'c' + Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
  chats.unshift({ id, title: 'Новый чат', messages: [], created: Date.now() });
  curId = id;
  saveChats();
  if (render) { renderChatList(); renderMessages(); input.focus(); }
  return chats[0];
}
function chatTitleFor(c) {
  const first = c.messages.find(m => m.role === 'user');
  if (!first) return 'Новый чат';
  const t = first.content.replace(/\s+/g, ' ').trim();
  return t.length > 30 ? t.slice(0, 30) + '…' : (t || 'Новый чат');
}
function renderChatList() {
  chatListEl.innerHTML = '';
  for (const c of chats) {
    const item = document.createElement('div');
    item.className = 'chat-item' + (c.id === curId ? ' active' : '');
    item.title = chatTitleFor(c);
    const ttl = document.createElement('span');
    ttl.className = 'ttl';
    ttl.textContent = chatTitleFor(c);
    const del = document.createElement('button');
    del.className = 'del';
    del.title = 'Удалить чат';
    del.textContent = '×';
    del.onclick = (e) => { e.stopPropagation(); deleteChat(c.id); };
    item.onclick = () => selectChat(c.id);
    item.appendChild(ttl); item.appendChild(del);
    chatListEl.appendChild(item);
  }
  const c = currentChat();
  chatTitleEl.textContent = c ? chatTitleFor(c) : 'Новый чат';
}
function selectChat(id) {
  if (busy) return;
  curId = id;
  lsSet('ym_cur_chat', curId);
  sidebar.classList.remove('open');
  renderChatList();
  renderMessages();
  input.focus();
}
function deleteChat(id) {
  if (busy) return;
  const c = chats.find(x => x.id === id);
  if (!c) return;
  if (c.messages.length && !confirm('Удалить чат «' + chatTitleFor(c) + '»?')) return;
  chats = chats.filter(x => x.id !== id);
  if (!chats.length) { createChat(false); }
  if (curId === id) curId = chats[0].id;
  saveChats();
  renderChatList();
  renderMessages();
}

/* ---------- сообщения ---------- */
function addMsg(role, text) {
  emptyEl.style.display = 'none';
  const row = document.createElement('div');
  row.className = 'msg ' + role;
  const av = document.createElement('div');
  av.className = 'avatar';
  av.textContent = role === 'user' ? '🙂' : '🐾';
  const col = document.createElement('div');
  col.className = 'col';
  const bub = document.createElement('div');
  bub.className = 'bubble';
  const who = document.createElement('div');
  who.className = 'who';
  who.textContent = role === 'user' ? 'Вы' : 'Котик Мур';
  const body = document.createElement('div');
  body.textContent = text;
  bub.appendChild(who); bub.appendChild(body);
  col.appendChild(bub);
  row.appendChild(av); row.appendChild(col);
  wrap.appendChild(row);
  chatEl.scrollTop = chatEl.scrollHeight;
  return { row, col, body };
}
function addMeta(col, statsText, showCopy, showRegen) {
  const meta = document.createElement('div');
  meta.className = 'meta-row';
  const st = document.createElement('span');
  st.className = 'stats';
  st.textContent = statsText || '';
  meta.appendChild(st);
  if (showCopy) {
    const copyBtn = document.createElement('button');
    copyBtn.className = 'act';
    copyBtn.textContent = 'Копировать';
    copyBtn.onclick = () => {
      const txt = col.querySelector('.bubble > div:last-child').textContent;
      if (navigator.clipboard) navigator.clipboard.writeText(txt).then(() => {
        copyBtn.textContent = 'Скопировано'; setTimeout(() => copyBtn.textContent = 'Копировать', 1400);
      });
    };
    meta.appendChild(copyBtn);
  }
  if (showRegen) {
    const regenBtn = document.createElement('button');
    regenBtn.className = 'act';
    regenBtn.textContent = '↻ Заново';
    regenBtn.onclick = () => regenerate();
    meta.appendChild(regenBtn);
  }
  col.appendChild(meta);
  return st;
}
function renderMessages() {
  wrap.innerHTML = '';
  const c = currentChat();
  if (!c || !c.messages.length) {
    emptyEl.style.display = '';
    chatTitleEl.textContent = c ? chatTitleFor(c) : 'Новый чат';
    return;
  }
  emptyEl.style.display = 'none';
  chatTitleEl.textContent = chatTitleFor(c);
  c.messages.forEach((m, i) => {
    const el = addMsg(m.role, m.content);
    if (m.role === 'assistant') {
      const last = i === c.messages.length - 1;
      addMeta(el.col, '', true, last);
    }
  });
  chatEl.scrollTop = chatEl.scrollHeight;
}

/* ---------- параметры ---------- */
function tempInfo(v) {
  if (v <= 0.05) return 'Строго: всегда самый вероятный токен. Стабильно, но может повторяться.';
  if (v <= 0.4) return 'Почти без фантазии: держится фактов. Хорошо для справок.';
  if (v <= 0.8) return 'Баланс: живые ответы по делу — обычный режим.';
  if (v <= 1.1) return 'Тёплая: больше разнообразия, но выше риск ошибок.';
  return 'Креативно и непредсказуемо — может путать факты.';
}
function topPInfo(v) {
  if (v >= 0.999) return 'Без отсечения: учитываются все варианты.';
  if (v >= 0.9) return 'Широкий выбор: небольшая часть маловероятных токенов отсекается.';
  return 'Узкий выбор: только самые вероятные токены, ответы однообразнее.';
}
function topKInfo(v) {
  if (v <= 0) return 'Выключено: ограничение только по Top-P.';
  if (v <= 20) return 'Мало вариантов: аккуратно и предсказуемо.';
  if (v <= 80) return 'Обычный диапазон: баланс точности и разнообразия.';
  return 'Много вариантов: разнообразнее, но менее точно.';
}
function tokInfo(v) {
  if (v <= 64) return 'Коротко: пара фраз. 1 токен ≈ часть слова (2–4 буквы).';
  if (v <= 256) return 'Обычно: 2–4 предложения. Модель может закончить раньше.';
  if (v <= 512) return 'Подробно: абзац-два.';
  return 'Максимум: длинный ответ (на 150M-модели может «плыть»).';
}
function syncTemp() {
  const v = parseFloat(els.temp.value);
  els.tempVal.textContent = v.toFixed(2);
  els.tempHint.textContent = tempInfo(v);
  document.querySelector('#chipTemp b').textContent = v.toFixed(2);
  const p = (v / 1.5 * 100).toFixed(1);
  els.temp.style.background = 'linear-gradient(90deg, var(--accent2), var(--accent) ' + p + '%, #262c4c ' + p + '%)';
}
function syncTopP() {
  const v = parseFloat(els.topP.value);
  els.topPVal.textContent = v.toFixed(2);
  els.topPHint.textContent = topPInfo(v);
  document.querySelector('#chipTopP b').textContent = v.toFixed(2);
  const p = ((v - 0.05) / 0.95 * 100).toFixed(1);
  els.topP.style.background = 'linear-gradient(90deg, var(--accent), var(--accent2) ' + p + '%, #262c4c ' + p + '%)';
}
function syncTopK() {
  const v = parseInt(els.topK.value);
  els.topKVal.textContent = v === 0 ? 'выкл' : v;
  els.topKHint.textContent = topKInfo(v);
  document.querySelector('#chipTopK b').textContent = v === 0 ? 'выкл' : v;
  const p = (v / 200 * 100).toFixed(1);
  els.topK.style.background = 'linear-gradient(90deg, var(--accent), var(--warm) ' + p + '%, #262c4c ' + p + '%)';
}
function syncMaxTok() {
  const v = parseInt(els.maxTok.value);
  els.maxTokVal.textContent = v;
  els.maxTokHint.textContent = tokInfo(v);
  document.querySelector('#chipTok b').textContent = v;
  const p = ((v - 32) / (2048 - 32) * 100).toFixed(1);
  els.maxTok.style.background = 'linear-gradient(90deg, var(--accent2), var(--accent) ' + p + '%, #262c4c ' + p + '%)';
}
function loadSettings() {
  els.temp.value = lsGet('ym_temp', DEFAULTS.temp);
  els.topP.value = lsGet('ym_topP', DEFAULTS.topP);
  els.topK.value = lsGet('ym_topK', DEFAULTS.topK);
  els.maxTok.value = lsGet('ym_maxTok', DEFAULTS.maxTok);
  els.sysPrompt.value = lsGet('ym_sysPrompt', DEFAULTS.sysPrompt);
  els.optInternet.checked = lsGet('ym_internet', '0') === '1';
  els.optWiki.checked = lsGet('ym_wiki', '0') === '1';
  syncTemp(); syncTopP(); syncTopK(); syncMaxTok();
}
loadSettings();
const genPanel = document.getElementById('genPanel');
const genBtn = document.getElementById('genBtn');
function toggleGen(force) {
  const open = force !== undefined ? force : !genPanel.classList.contains('open');
  genPanel.classList.toggle('open', open);
  genBtn.classList.toggle('active', open);
  lsSet('ym_gen_open', open ? '1' : '0');
}
genBtn.onclick = () => toggleGen();
document.querySelectorAll('.gen-chip').forEach(c => c.onclick = () => toggleGen());
if (lsGet('ym_gen_open', '0') === '1') toggleGen(true);
els.temp.oninput = () => { syncTemp(); lsSet('ym_temp', els.temp.value); };
els.topP.oninput = () => { syncTopP(); lsSet('ym_topP', els.topP.value); };
els.topK.oninput = () => { syncTopK(); lsSet('ym_topK', els.topK.value); };
els.maxTok.oninput = () => { syncMaxTok(); lsSet('ym_maxTok', els.maxTok.value); };
els.sysPrompt.oninput = () => lsSet('ym_sysPrompt', els.sysPrompt.value);
els.optInternet.onchange = () => lsSet('ym_internet', els.optInternet.checked ? '1' : '0');
els.optWiki.onchange = () => lsSet('ym_wiki', els.optWiki.checked ? '1' : '0');
document.getElementById('resetBtn').onclick = () => {
  ['ym_temp','ym_topP','ym_topK','ym_maxTok','ym_sysPrompt','ym_internet','ym_wiki'].forEach(k => { try { localStorage.removeItem(k); } catch (e) {} });
  loadSettings();
};

/* ---------- контекст ---------- */
let curCtx = 1024, maxCtx = 131072;
function markCtxButtons() {
  document.querySelectorAll('.ctx-btn').forEach(b => {
    const v = parseInt(b.dataset.ctx);
    b.classList.toggle('active', v === curCtx);
    b.disabled = v > maxCtx;
  });
  ctxPill.textContent = 'ctx ' + (curCtx >= 1024 ? (curCtx / 1024) + 'k' : curCtx);
  lsSet('ym_ctx', String(curCtx));
}
function applyProps(d) {
  maxCtx = d.max_ctx || 131072;
  if (d.n_ctx) curCtx = d.n_ctx;
  document.getElementById('modelMeta').textContent =
    'контекст ' + d.n_ctx + ' · ' + d.num_layers + ' слоёв · ' + d.hidden_size + ' измерений · словарь ' + d.vocab_size;
  document.getElementById('modePill').textContent = d.backend || 'cpu';
  if (els.wikiOpts) els.wikiOpts.style.display = d.wiki_capable ? '' : 'none';
  markCtxButtons();
}
document.querySelectorAll('.ctx-btn').forEach(b => {
  b.onclick = async () => {
    if (busy) return;
    const want = parseInt(b.dataset.ctx);
    if (want === curCtx) return;
    try {
      const r = await fetch('/props', {method: 'POST', headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({n_ctx: want})});
      const j = await r.json();
      if (!r.ok) throw new Error((j.error && j.error.message) || ('HTTP ' + r.status));
      applyProps(j);
      statusEl.className = '';
      statusEl.textContent = 'контекст: ' + (j.n_ctx >= 1024 ? (j.n_ctx / 1024) + 'k' : j.n_ctx) + ' токенов';
    } catch (e) {
      statusEl.className = 'err';
      statusEl.textContent = 'ошибка: ' + e.message;
    }
  };
});

/* ---------- модель ---------- */
const modelSelect = document.getElementById('modelSelect');
function refreshProps() {
  return fetch('/props').then(r => r.json()).then(d => { applyProps(d); return d; });
}
function refreshModels() {
  return fetch('/v1/models').then(r => r.json()).then(d => {
    const list = (d.data || []);
    modelSelect.innerHTML = '';
    for (const m of list) {
      const o = document.createElement('option');
      o.value = m.id; o.textContent = m.id;
      modelSelect.appendChild(o);
    }
    const cur = list.find(m => m.loaded) || list[0];
    if (cur) modelSelect.value = cur.id;
  });
}
modelSelect.onchange = async () => {
  const name = modelSelect.value;
  modelSelect.disabled = true;
  statusEl.className = '';
  statusEl.textContent = 'загружаю модель ' + name + '…';
  try {
    const r = await fetch('/v1/models/load', {
      method: 'POST', headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({model: name})
    });
    const j = await r.json();
    if (!r.ok) throw new Error((j.error && j.error.message) || ('HTTP ' + r.status));
    await refreshProps();
    statusEl.textContent = 'модель переключена: ' + j.model + ' (' + Number(j.load_s).toFixed(2) + ' с)';
  } catch (e) {
    statusEl.className = 'err';
    statusEl.textContent = 'ошибка: ' + e.message;
    refreshModels();
  }
  modelSelect.disabled = false;
};

/* ---------- генерация ---------- */
function setBusy(b) {
  busy = b;
  sendBtn.disabled = b;
  stopBtn.style.display = b ? 'inline-block' : 'none';
  sendBtn.textContent = b ? '…' : 'Отправить';
}

async function runCompletion() {
  const c = currentChat();
  if (!c) return;
  const asst = addMsg('assistant', '');
  asst.body.parentElement.classList.add('cursor');
  const statsEl = addMeta(asst.col, 'думаю…', false, false);
  setBusy(true);
  statusEl.className = '';
  statusEl.textContent = '';
  controller = new AbortController();
  const t0 = performance.now();
  let full = '';
  let statsText = '';
  try {
    const messages = [];
    const sys = els.sysPrompt.value.trim();
    if (sys) messages.push({role: 'system', content: sys});
    for (const m of c.messages) messages.push({role: m.role, content: m.content});
    const res = await fetch('/v1/chat/completions', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      signal: controller.signal,
      body: JSON.stringify({
        messages,
        max_tokens: parseInt(els.maxTok.value) || 256,
        temperature: parseFloat(els.temp.value),
        top_p: parseFloat(els.topP.value),
        top_k: parseInt(els.topK.value),
        stream: true
      })
    });
    if (!res.ok) throw new Error('HTTP ' + res.status);
    const reader = res.body.getReader();
    const dec = new TextDecoder();
    let buf = '';
    while (true) {
      const {done, value} = await reader.read();
      if (done) break;
      buf += dec.decode(value, {stream: true});
      let idx;
      while ((idx = buf.indexOf('\n\n')) >= 0) {
        const ev = buf.slice(0, idx); buf = buf.slice(idx + 2);
        for (const line of ev.split('\n')) {
          const s = line.trim();
          if (!s.startsWith('data:')) continue;
          const payload = s.slice(5).trim();
          if (payload === '[DONE]') continue;
          try {
            const j = JSON.parse(payload);
            const ch = j.choices && j.choices[0];
            if (ch && ch.delta && ch.delta.content) {
              full += ch.delta.content;
              asst.body.textContent = full;
              chatEl.scrollTop = chatEl.scrollHeight;
            }
            if (j.timings) {
              const tm = j.timings;
              const u = j.usage || {};
              statsText = (u.completion_tokens || tm.predicted_n || '?') + ' ток · ' +
                          (tm.predicted_per_second || 0).toFixed(1) + ' ток/с · ' +
                          (tm.elapsed_s || ((performance.now() - t0) / 1000)).toFixed(2) + ' с' +
                          (u.prompt_tokens ? ' · промпт ' + u.prompt_tokens : '');
              statsEl.textContent = statsText;
            }
          } catch (e) {}
        }
      }
    }
    if (!statsText) statsEl.textContent = 'готово за ' + ((performance.now() - t0) / 1000).toFixed(1) + ' с';
    c.messages.push({role: 'assistant', content: full});
  } catch (e) {
    if (e.name === 'AbortError') {
      statsEl.textContent = 'остановлено';
      if (full) c.messages.push({role: 'assistant', content: full});
    } else {
      statsEl.className = 'stats err';
      statsEl.textContent = 'ошибка: ' + e.message;
      asst.body.textContent = full || 'Не получилось получить ответ. Проверь, что сервер запущен.';
      if (full) c.messages.push({role: 'assistant', content: full});
    }
  } finally {
    asst.body.parentElement.classList.remove('cursor');
    // перерисуем список действий у последнего ответа (копировать/заново)
    const meta = asst.col.querySelector('.meta-row');
    if (meta) meta.remove();
    addMeta(asst.col, statsText || statsEl.textContent || '', true, true);
    saveChats();
    renderChatList();
    setBusy(false);
    controller = null;
    input.focus();
  }
}

function send() {
  if (busy) return;
  const c = currentChat();
  if (!c) return;
  const text = input.value.trim();
  if (!text) return;
  input.value = '';
  input.style.height = '';
  c.messages.push({role: 'user', content: text});
  saveChats();
  renderChatList();
  addMsg('user', text);
  runCompletion();
}

function regenerate() {
  if (busy) return;
  const c = currentChat();
  if (!c || !c.messages.length) return;
  if (c.messages[c.messages.length - 1].role === 'assistant') {
    c.messages.pop();
    const elsAsst = wrap.querySelectorAll('.msg.assistant');
    if (elsAsst.length) elsAsst[elsAsst.length - 1].remove();
  }
  if (!c.messages.length || c.messages[c.messages.length - 1].role !== 'user') { saveChats(); return; }
  saveChats();
  runCompletion();
}

function ask(t) { input.value = t; send(); }
sendBtn.onclick = send;
stopBtn.onclick = () => { if (controller) controller.abort(); };
input.addEventListener('keydown', e => {
  if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); send(); }
});
input.addEventListener('input', () => {
  input.style.height = 'auto';
  input.style.height = Math.min(input.scrollHeight, 180) + 'px';
});
document.getElementById('newChatBtn').onclick = () => { if (!busy) createChat(true); };
document.getElementById('menuBtn').onclick = () => sidebar.classList.toggle('open');

/* ---------- старт ---------- */
loadChats();
renderChatList();
renderMessages();
refreshProps().then(() => {
  const savedCtx = parseInt(lsGet('ym_ctx', '0'));
  if (savedCtx && savedCtx !== curCtx && savedCtx <= maxCtx) {
    fetch('/props', {method: 'POST', headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({n_ctx: savedCtx})}).then(r => r.json()).then(applyProps).catch(() => {});
  }
}).catch(() => {});
refreshModels().catch(() => {});
markCtxButtons();
input.focus();
</script>
</body>
</html>)YMHTML";
