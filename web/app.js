"use strict";
const $ = (id) => document.getElementById(id);
const paths = {
  dial: "M2 17a10 10 0 0 1 20 0 M12 17l5-7 M11 17h2",
  sun: "M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1 1m12 12 1 1M5 19l1-1M18 6l1-1M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0",
  moon: "M20 15a9 9 0 0 1-11-12 9.5 9.5 0 1 0 11 12Z",
  fish: "M7 12Q14 2 23 12 14 22 7 12L2 17V7ZM17 11h.5",
  pause: "M8 5v14m8-14v14",
  layers: "M2 7l10-5 10 5-10 5zM2 12l10 5 10-5M2 17l10 5 10-5",
  clock: "M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M12 6v6l4 2",
  pen: "M4 16L17 3l4 4L8 20l-5 1zM14 6l4 4",
  tune: "M2 6h4m4 0h12M6 4h4v4H6zM2 12h12m4 0h4m-8-2h4v4h-4zM2 18h6m4 0h10M8 16h4v4H8z",
  gear: "M10 2h4l1 3 2 1 3-.5 2 4-2 2v2l2 2-2 4-3-.5-2 1-1 3h-4l-1-3-2-1-3 .5-2-4 2-2v-2l-2-2 2-4 3 .5 2-1zM16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0",
};
function icon(k) {
  return (
    '<i data-icon="' +
    k +
    '"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.85" stroke-linecap="round" stroke-linejoin="round"><path d="' +
    paths[k] +
    '"/></svg></i>'
  );
}
document
  .querySelectorAll("i")
  .forEach((e) => (e.outerHTML = icon(e.dataset.icon)));
const label = (i) => icon(i ? "moon" : "sun") + (i ? "Nacht" : "Tag");
const fmt = (x) => (x > 0 ? "+" : "") + x + "°";
const hm = (n) =>
  [Math.floor(n / 60), n % 60].map((x) => String(x).padStart(2, "0")).join(":");
const row = (a, b) =>
  '<div class="row line"><span>' + a + "</span><b>" + b + "</b></div>";
let page = "home",
  state,
  draft,
  edit = 0,
  dirty = false,
  hand = false,
  busy = false,
  polling = false,
  stamp = 0,
  timer,
  drag = null,
  stale = false;
function note(msg, error = false) {
  clearTimeout(timer);
  $("message").textContent = msg;
  $("message").className = error ? "error" : "";
  $("message").hidden = false;
  timer = setTimeout(() => ($("message").hidden = true), error ? 5500 : 2600);
}
async function request(path, data, service = false) {
  let r = await fetch("/" + path, {
    method: data ? "POST" : "GET",
    headers: data
      ? {
          "X-Reef": "servo",
          ...(service ? { "X-Service": $("key").value } : {}),
        }
      : {},
    body: data,
    cache: "no-store",
    signal: AbortSignal.timeout(service ? 90000 : 6000),
  });
  if (!r.ok) throw Error((await r.text()) || "Keine Antwort");
  return r;
}
function online(ok) {
  $("online").classList.toggle("yes", ok);
  $("online").firstChild.textContent = ok ? "Online" : "Offline";
}
async function poll() {
  if (busy || polling || document.hidden) return;
  polling = true;
  const start = stamp;
  try {
    const item = await (await request("state")).json();
    if (start == stamp) accept(item);
  } catch {
    online(false);
    $("loading").textContent = "Gerät nicht erreichbar. Neuer Versuch …";
  } finally {
    polling = false;
  }
}
function accept(item, force = false) {
  let changed = !state || item.id != state.id || item.active != state.active;
  if (page == "home" && state && item.mode != state.mode && item.mode != 2)
    hand = item.mode == 3;
  state = item;
  online(true);
  if (page == "home" && draft && edit != item.active && dirty) {
    openPage(page, true);
    note("Profil gewechselt. Ungespeicherte Schnelländerung verworfen.", true);
  } else if (!draft || force || (!dirty && changed && !drag))
    openPage(page, true);
  else if (dirty && item.id != draft.id && !stale) {
    stale = true;
    note("Konfiguration geändert. Bitte neu laden.", true);
  }
  live();
}
async function send(path, values) {
  if (busy) {
    note("Bitte laufende Anfrage abwarten.", true);
    return;
  }
  busy = true;
  stamp++;
  try {
    let item = await (await request(path, new URLSearchParams(values))).json();
    let save = path == "config";
    accept(item, save);
    if (save) note("Auf dem Wemos gespeichert");
  } catch (e) {
    note(e.message, true);
  } finally {
    busy = false;
  }
}
const cmd = (cmd, value = 0) => send("action", { cmd, value });
function save() {
  if (stale) return note("Seite bitte neu laden", true);
  if (page == "profiles" || page == "home") {
    let p = profile();
    let angles = [];
    for (let j = 8; j < 14; j += 2)
      if (p[j + 1]) {
        if (p[j] <= p[0] || p[j] >= p[1] || angles.includes(p[j]))
          return note(
            "Haltepunkte müssen verschieden sein und innerhalb der Grenzen liegen.",
            true,
          );
        angles.push(p[j]);
      }
  }
  for (const field of $(page).querySelectorAll("input:not([type=file])"))
    if (!field.reportValidity()) return;
  return send("config", { id: draft.id, v: draft.v.join(",") });
}
function change() {
  dirty = true;
  $("quickSave").hidden = page != "home";
}
const base = () => 10 + 14 * edit,
  profile = () => draft.v.slice(base(), base() + 14);
function discard() {
  return !dirty || confirm("Ungespeicherte Änderungen verwerfen?");
}
function openPage(id, force = false) {
  if (!state || (!force && !discard())) return;
  page = id;
  dirty = stale = false;
  draft = { v: [...state.v], id: state.id };
  $("quickSave").hidden = true;
  document.querySelectorAll("main").forEach((e) => (e.hidden = e.id != id));
  document
    .querySelectorAll("[data-page]")
    .forEach((e) => e.classList.toggle("on", e.dataset.page == id));
  if (!force) {
    window.scrollTo(0, 0);
    hand = state.mode == 3;
  }
  if (id == "profiles") {
    if (!force) edit = state.active;
    editor();
  }
  if (id == "home") {
    edit = state.active;
    hand = state.mode == 3;
    $("aim").value = Math.round(hand ? state.target : state.pos);
    $("aim").oninput();
    home();
  }
  if (id == "schedule") schedule();
  if (id == "settings") settings();
  live();
}
document
  .querySelectorAll("[data-page]")
  .forEach((e) => (e.onclick = () => openPage(e.dataset.page)));
window.onbeforeunload = (e) => {
  if (dirty) {
    e.preventDefault();
    e.returnValue = "";
  }
};
function live() {
  if (page == "schedule") {
    $("clock").textContent =
      state.minute < 0
        ? "Warte auf Uhrzeit · Ersatzprofil aktiv"
        : "Gerätezeit " + hm(state.minute);
    ring();
    return;
  }
  if (page == "settings") {
    $("pwm").textContent = state.pwm
      ? "Servosignal " + state.pwm + " µs"
      : "Servosignal aus";
    return;
  }
  if (page === "profiles")
    $("profileLabel").textContent = edit === state.active ? "Aktiv" : "Inaktiv";
  if (page != "home") return;
  let m = state.mode,
    sec = Math.ceil(state.remaining / 1000);
  $("angle").textContent = fmt(Math.round(state.pos));
  $("active").innerHTML = label(state.active);
  $("status").textContent =
    [
      "Servo aus",
      state.park
        ? "Nacht · Parkposition"
        : sec
          ? "Haltezeit · " + sec + " s"
          : "Automatik",
      "Pausiert",
      "Manuell",
      "Fütterung · " +
        Math.floor(sec / 60) +
        ":" +
        String(sec % 60).padStart(2, "0"),
    ][m] +
    " · Sollposition" +
    (state.v[0] && state.minute < 0 ? " · Uhr fehlt" : "");
  $("play").textContent =
    m == 1 || m == 3 ? "Ⅱ  Pause" : m == 4 ? "Fütterung beenden" : "▶  Start";
  $("play").hidden = hand && m != 3;
  $("feed").hidden = hand || m == 4;
  $("feed").disabled = m != 1 && m != 4;
  $("feed").querySelector("span").textContent =
    m == 4 ? "Zurück zur Automatik" : "Fütterungspause · 5 Min.";
  $("manual").classList.toggle("on", hand);
  $("auto").classList.toggle("on", !hand);
  $("hand").hidden = !hand;
  draw("gauge", state.pos);
}
$("auto").onclick = () => {
  hand = false;
  if (state.mode == 3) cmd("pause");
  live();
};
$("manual").onclick = () => {
  hand = true;
  $("aim").value = Math.round(state.pos);
  $("aim").oninput();
  if (state.mode == 1 || state.mode == 4) cmd("pause");
  live();
};
$("aim").oninput = () => ($("dest").textContent = fmt(+$("aim").value));
$("go").onclick = () => cmd("manual", $("aim").value);
$("play").onclick = () => {
  if (state.mode == 3) hand = false;
  cmd(
    [1, 3].includes(state.mode) ? "pause" : state.mode == 4 ? "feed" : "start",
  );
};
$("feed").onclick = () => cmd("feed");
$("off").onclick = () => {
  hand = false;
  cmd("off");
};
function home() {
  let p = profile(),
    v = draft.v;
  $("quickSpeed").value = p[2];
  $("speedText").textContent = p[2] / 10 + " °/s";
  $("summary").innerHTML =
    '<div class="pair"><div class="cell">Links<b>' +
    fmt(p[0]) +
    '</b></div><div class="cell">Rechts<b>' +
    fmt(p[1]) +
    "</b></div></div>" +
    row("Endpausen links / rechts", p[4] + " s / " + p[5] + " s") +
    [8, 10, 12]
      .filter((j) => p[j + 1])
      .map((j) =>
        row(
          '<span class="yellow">Ⅱ</span> Halt bei ' + fmt(p[j]),
          p[j + 1] + " s",
        ),
      )
      .join("") +
    (p[6] ? row("Parkposition", fmt(p[7])) : "");
  $("scheduleText").innerHTML = v[0]
    ? row(label(0), hm(v[1]) + " – " + hm(v[2])) +
      row(label(1), hm(v[2]) + " – " + hm(v[1]))
    : row("Festes Profil", "<span>" + label(v[3]) + "</span>");
}
$("quickSpeed").oninput = (e) => {
  draft.v[base() + 2] = +e.target.value;
  change();
  $("speedText").textContent = e.target.value / 10 + " °/s";
};
$("quickSave").onclick = save;
const polar = (a, r, y = 184) => [
  200 + r * Math.sin((a * Math.PI) / 180),
  y - r * Math.cos((a * Math.PI) / 180),
];
function arc(a, b, r, color, w, y = 184) {
  return (
    '<path d="M' +
    polar(a, r, y) +
    " A" +
    r +
    " " +
    r +
    " 0 " +
    (b - a > 180 ? 1 : 0) +
    " 1 " +
    polar(b, r, y) +
    '" fill="none" stroke="' +
    color +
    '" stroke-width="' +
    w +
    '" />'
  );
}
const text = (a, r, s, y = 184) => {
  let [x, t] = polar(a, r, y);
  return (
    '<text text-anchor="middle" x="' +
    x +
    '" y="' +
    (t + 5) +
    '">' +
    s +
    "</text>"
  );
};
function marker(a, r, i, color, y = 184, num = "") {
  let [x, t] = polar(a, r, y);
  return (
    '<g data-move="' +
    i +
    '" transform="translate(' +
    x +
    " " +
    t +
    ')"><circle r="16" fill="transparent"/><circle r="' +
    (num ? 10 : 7) +
    '" fill="' +
    color +
    '" stroke="' +
    (num ? "#0c202b" : "white") +
    '" stroke-width="2.3"/><text text-anchor="middle" y="4" style="fill:#0a1c29;font-size:12px;font-weight:800">' +
    num +
    "</text></g>"
  );
}
function draw(where, pos) {
  const revision = profile().join();
  if ($(where).dataset.revision === revision) {
    const needle = $(where).querySelector(".needle");
    if (needle) needle.setAttribute("d", "M200 184 L" + polar(pos, 135));
    return;
  }
  $(where).dataset.revision = revision;
  let p = profile(),
    a = p[0],
    b = p[1],
    s = arc(-90, 90, 145, "#516979", 9);
  if (a < b) s += arc(a, b, 145, "#38dfc6", 9);
  for (let t = -90; t <= 90; t += 5)
    s +=
      '<path stroke="#819fae" d="M' +
      polar(t, 135) +
      " L" +
      polar(t, t % 15 ? 130 : 123) +
      '"/>';
  s += text(0, 168, "0°") + text(-90, 178, "−90°") + text(90, 178, "+90°");
  for (let t of [a, b])
    if (Math.abs(t) > 13 && Math.abs(t) < 73 && b - a > 14)
      s += text(t, 169, fmt(t));
  if (pos !== undefined)
    s +=
      '<path class="needle" d="M200 184 L' +
      polar(pos, 135) +
      '" stroke="#38dfc6" stroke-width="4" stroke-linecap="round"/><circle cx="200" cy="184" r="8" fill="#38dfc6" stroke="white" stroke-width="2"/>';
  s += marker(a, 145, 0, "#1db39f") + marker(b, 145, 1, "#1db39f");
  for (let j = 8; j < 14; j += 2)
    if (p[j + 1]) s += marker(p[j], 145, j, "#ffcd55", 184, 1 + (j - 8) / 2);
  $(where).innerHTML =
    '<svg viewBox="0 0 400 202" aria-label="Schwenkbereich">' + s + "</svg>";
}
function ring() {
  let v = draft.v,
    a = v[1] / 4,
    b = v[2] / 4;
  if (b < a) b += 360;
  let s =
    arc(a, b, 144, "#ffce57", 17, 200) +
    arc(b, a + 360, 144, "#98aaff", 17, 200);
  for (let j = 1; j <= 2; j++)
    s +=
      marker(v[j] / 4, 144, j, "#143347", 200) +
      text(v[j] / 4, 180, hm(v[j]), 200);
  let name = !v[0]
    ? "Aus"
    : state.minute < 0
      ? "Ohne Uhr"
      : (
            v[1] < v[2]
              ? state.minute >= v[1] && state.minute < v[2]
              : state.minute >= v[1] || state.minute < v[2]
          )
        ? "Tag"
        : "Nacht";
  const revision = [v[1], v[2], name].join();
  if ($("ring").dataset.revision === revision) return;
  $("ring").dataset.revision = revision;
  $("ring").innerHTML =
    '<svg viewBox="-8 0 416 400">' +
    s +
    '<text x="200" y="175" text-anchor="middle">Zeitplan</text><text x="200" y="222" style="font-size:36px" text-anchor="middle">' +
    name +
    "</text></svg>";
}
for (let where of ["gauge", "preview", "ring"]) {
  const box = $(where);
  box.onpointerdown = (e) => {
    let node = e.target.closest("[data-move]");
    if (!node || drag) return;
    drag = { id: e.pointerId, k: +node.dataset.move, where };
    box.setPointerCapture(e.pointerId);
    e.preventDefault();
  };
  box.onpointermove = (e) => {
    if (!drag || drag.id != e.pointerId || drag.where != where) return;
    const svg = box.firstChild,
      pt = new DOMPoint(e.clientX, e.clientY).matrixTransform(
        svg.getScreenCTM().inverse(),
      );
    let k = drag.k,
      clock = where == "ring",
      a = (Math.atan2(pt.x - 200, (clock ? 200 : 184) - pt.y) * 180) / Math.PI;
    if (clock) {
      let m = (Math.round((a * 4) / 15) * 15 + 1440) % 1440;
      if (m == draft.v[3 - k]) return;
      draft.v[k] = m;
      $(k == 1 ? "day" : "night").value = hm(m);
      ring();
    } else {
      let p = profile(),
        inside = [8, 10, 12].filter((j) => p[j + 1] && k != j).map((j) => p[j]);
      a = Math.round(Math.max(-90, Math.min(90, a)));
      if (k == 0) a = Math.min(a, Math.min(p[1], ...inside) - 1);
      if (k == 1) a = Math.max(a, Math.max(p[0], ...inside) + 1);
      if (k >= 8 && (a <= p[0] || a >= p[1] || inside.includes(a))) return;
      draft.v[base() + k] = a;
      if (page == "profiles") {
        $("f" + (base() + k)).value = a;
        draw(where);
      } else {
        home();
        live();
      }
    }
    change();
  };
  box.onlostpointercapture =
    box.onpointercancel =
    box.onpointerup =
      () => (drag = null);
}
function num(i, title, min, max, scale = 1) {
  return (
    "<label>" +
    title +
    '<input required type="number" id="f' +
    i +
    '" data-field="' +
    i +
    '" data-scale="' +
    scale +
    '" min="' +
    min +
    '" max="' +
    max +
    '" step="' +
    1 / scale +
    '" value="' +
    draft.v[i] / scale +
    '"></label>'
  );
}
document.addEventListener("input", (e) => {
  let f = e.target;
  if (!f.matches("[data-field]")) return;
  change();
  if (!f.validity.valid) return;
  draft.v[+f.dataset.field] = Math.round(+f.value * f.dataset.scale);
  if (page == "profiles") draw("preview");
});
function editor() {
  $("sun").classList.toggle("on", edit == 0);
  $("moon").classList.toggle("on", edit == 1);
  $("profileLabel").textContent = edit == state.active ? "Aktiv" : "Inaktiv";
  let p = profile(),
    i = base();
  $("motionFields").innerHTML =
    '<div class="pair">' +
    num(i, "Links (°)", -90, 89) +
    num(i + 1, "Rechts (°)", -89, 90) +
    num(i + 2, "Tempo (°/s)", 0.2, 30, 10) +
    num(i + 3, "Rampe (°/s²)", 1, 100) +
    "</div>" +
    (edit
      ? '<label class="row">Nacht parken<input id="park" type="checkbox" ' +
        (p[6] ? "checked" : "") +
        "></label>" +
        num(i + 7, "Parkposition (°)", -90, 90)
      : "");
  if (edit)
    $("park").onchange = (e) => {
      draft.v[i + 6] = +e.target.checked;
      change();
    };
  $("endFields").innerHTML =
    num(i + 4, "Links (s)", 0, 120) + num(i + 5, "Rechts (s)", 0, 120);
  $("points").innerHTML = [8, 10, 12]
    .filter((j) => p[j + 1])
    .map(
      (j) =>
        '<div class="point"><span>' +
        ((j - 8) / 2 + 1) +
        "</span>" +
        num(i + j, "Winkel (°)", -89, 89) +
        num(i + j + 1, "Dauer (s)", 1, 120) +
        '<button aria-label="Haltepunkt entfernen" data-remove="' +
        j +
        '">×</button></div>',
    )
    .join("");
  $("points")
    .querySelectorAll("button")
    .forEach(
      (el) =>
        (el.onclick = () => {
          draft.v[i + Number(el.dataset.remove) + 1] = 0;
          change();
          editor();
        }),
    );
  $("add").disabled = !!(p[9] && p[11] && p[13]);
  $("selectProfile").textContent =
    (edit ? "Nacht" : "Tag") + " dauerhaft wählen";
  draw("preview");
}
$("add").onclick = () => {
  let p = profile(),
    j = [8, 10, 12].find((k) => !p[k + 1]);
  if (!j) return;
  let stops = [
    p[0],
    p[1],
    ...[8, 10, 12].filter((k) => p[k + 1]).map((k) => p[k]),
  ].sort((a, b) => a - b);
  let size = 1,
    angle;
  stops.slice(1).forEach((a, i) => {
    if (a - stops[i] > size) {
      size = a - stops[i];
      angle = stops[i] + Math.floor(size / 2);
    }
  });
  if (angle === undefined) return note("Kein freier Winkel im Bereich", true);
  draft.v[base() + j] = angle;
  draft.v[base() + j + 1] = 5;
  change();
  editor();
};
["sun", "moon"].forEach(
  (id, i) =>
    ($(id).onclick = () => {
      if (i != edit && discard()) {
        edit = i;
        openPage("profiles", true);
      }
    }),
);
$("saveProfile").onclick = save;
$("selectProfile").onclick = () => {
  if (draft.v[0] && !confirm("Zeitplan deaktivieren und dieses Profil wählen?"))
    return;
  draft.v[0] = 0;
  draft.v[3] = edit;
  change();
  save();
};
function check(id, i) {
  $(id).checked = !!draft.v[i];
  $(id).onchange = (e) => {
    draft.v[i] = +e.target.checked;
    change();
    if (page == "schedule") ring();
  };
}
function schedule() {
  check("enabled", 0);
  for (let i = 1; i <= 2; i++) {
    const input = $(i == 1 ? "day" : "night");
    input.value = hm(draft.v[i]);
    input.required = true;
    input.oninput = () => {
      change();
      if (input.value) {
        draft.v[i] = input.valueAsNumber / 60000;
        ring();
      }
    };
  }
  $("fallback").value = draft.v[3];
  $("fallback").onchange = () => {
    draft.v[3] = +$("fallback").value;
    change();
  };
  ring();
}
$("saveSchedule").onclick = () =>
  draft.v[1] == draft.v[2]
    ? note("Startzeiten müssen verschieden sein.", true)
    : save();
function settings() {
  $("cal").innerHTML =
    num(4, "Untergrenze (µs)", 500, 1450) +
    num(5, "Mitte (µs)", 1100, 1900) +
    num(6, "Obergrenze (µs)", 1550, 2500);
  const preset = $("pulsePreset");
  const values = { standard: [1000, 1500, 2000], full: [500, 1500, 2500] };
  const syncPreset = () => {
    preset.value = Object.keys(values).find(key =>
      values[key].every((us, i) => $("f" + (4 + i)).valueAsNumber === us)
    ) || "custom";
  };
  syncPreset();
  $("cal").oninput = syncPreset;
  preset.onchange = () => {
    if (preset.value === "custom") return $("f4").focus();
    values[preset.value].forEach((us, i) => {
      $("f" + (4 + i)).value = draft.v[4 + i] = us;
    });
    change();
  };
  check("reverse", 7);
  check("restart", 8);
  check("detach", 9);
  request("info")
    .then((r) => r.text())
    .then((s) => ($("info").textContent = s))
    .catch((e) => note(e.message, true));
}
$("saveSettings").onclick = save;
async function service(update) {
  if (busy) return;
  let data;
  if (update) {
    if (state.mode != 0 || !$("bin").files.length)
      return note("Servo ausschalten und BIN auswählen.", true);
    if (!confirm("Firmware installieren und neu starten?")) return;
    data = new FormData();
    data.append("firmware", $("bin").files[0]);
  } else
    data = new URLSearchParams({
      ssid: $("ssid").value,
      password: $("password").value,
      key: $("key").value,
    });
  busy = true;
  stamp++;
  try {
    let r = await request(update ? "update" : "wifi", data, true);
    note(await r.text());
    $("password").value = "";
    if (update) setTimeout(() => location.reload(), 12000);
  } catch (e) {
    note(e.message, true);
  } finally {
    busy = false;
  }
}
$("connect").onclick = () => service(false);
$("upgrade").onclick = () => service(true);
poll();
setInterval(poll, 700);
