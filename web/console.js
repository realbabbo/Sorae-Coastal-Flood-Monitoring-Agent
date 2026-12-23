"use strict";
const $ = (id) => document.getElementById(id),
  $$ = (sel) => [...document.querySelectorAll(sel)];
const { files, shots, runs, fields, wasm } = JSON.parse($("payload").textContent);
const esc = (s) =>
  String(s)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
const labels = {
  A: "연안 복합침수 감시 목표",
  B: "지능형 에이전트",
  C: "관측·상황 인식",
  D: "위험도 추론",
  E: "추가 정보 수집 계획",
  F: "도구 선택 및 실행",
  G: "대응 의사결정",
  H: "이력 저장·조회(Memory)",
  I: "기상청 API",
  J: "국립해양조사원 API",
  K: "CCTV·침수센서",
  L: "지형·배수시설 DB",
  M: "담당자에게 대응 권고",
  N: "결과 확인 및 피드백",
};
const actions = ["관찰 유지", "재확인", "우선점검", "집중 감시 제외"],
  gauge = ["시흥", "송도", "신현동", "인천연수"];
const rec = [
  "정기 관측을 이어가고 새 자료가 들어오면 다시 평가합니다.",
  "누락·충돌과 경계값을 검토하고 현장 상태를 담당자에게 확인하도록 권고합니다.",
  "담당자에게 통로 수위와 배수 상태를 우선 확인하고 접근 관리 필요성을 검토하도록 권고합니다.",
  "가장 가까운 당일 고조와 60분 넘게 떨어져 있습니다. 이 규칙은 침수 위험을 판정하지 않습니다.",
];
const names = ["관측 재생", "시뮬레이션", "모의 시험", "실시간 API"];
const funcs = {
  A: ["check_goal", "photo_record"],
  B: ["run_agent", "load_data"],
  C: ["evaluate", "merge_rain", "load_data"],
  D: ["evaluate", "trigger", "enforce", "needs_more"],
  E: ["plan", "needs_more", "choose", "model"],
  F: ["acquire", "fetch_rain", "https"],
  G: ["enforce", "interval", "model", "parse_choice"],
  H: ["recall", "last_feedback", "age_minutes"],
  I: ["acquire", "fetch_rain", "read_rain", "https"],
  J: ["load_data", "fetch_tide", "read_tide"],
  K: ["photo_record"],
  L: ["drainage_ready"],
  M: ["action", "serialize", "interval"],
  N: ["accept_outcome", "feedback", "last_feedback"],
};
const table = {};
for (const [file, text] of Object.entries(files)) {
  if (!file.endsWith(".c")) continue;
  const lines = text.trimEnd().split("\n");
  for (let i = 0; i < lines.length; i++) {
    const match = lines[i].match(/^(?:static )?[\w ]+\s+\*?(\w+)\(/);
    if (!match) continue;
    let end = i;
    while (end < lines.length && lines[end] !== "}") end++;
    table[match[1]] = { file, lines, at: i, end };
  }
}
let engine;
try {
  engine = new WebAssembly.Instance(
    new WebAssembly.Module(Uint8Array.from(atob(wasm), (c) => c.charCodeAt(0))),
  ).exports;
} catch {}
const allRain = fields.slice();
for (const row of JSON.parse($("payload").textContent).minute) {
  if (!allRain.some((v) => v[0] === row[0]))
    allRain.push([row[0], 23, row[1], row[1] - 426, 0, 0, 952, ...row.slice(2, 6)]);
}
allRain.sort((a, b) => a[0] - b[0]);
const stamp = (t) =>
  String(t).slice(4, 6) +
  "." +
  String(t).slice(6, 8) +
  " " +
  String(t).slice(8, 10) +
  ":" +
  String(t).slice(-2);
const rain = (x) =>
  x === -3 ? "미조회" : x === -2 ? "충돌" : x === -1 ? "결측" : (x / 10).toFixed(1) + " mm";
const showRange = (v) => (v.low === v.high ? v.low + "곳" : v.low + "~" + v.high + "곳");
const getRun = (t) => runs.find((x) => x.time === t && x.mode === "replay");
let run = getRun(202408230645),
  mode = "auto",
  playing = false,
  timer = null,
  idx = 0,
  events = [],
  pane = "view",
  loop = false,
  liveTimer = null,
  busy = false,
  cache = {},
  session = [],
  liveError = "",
  currentCode = "";
function diagram() {
  const nodes = [
    ["A", 264, 32, 292, 47],
    ["B", 146, 97, 216, 34],
    ["C", 151, 154, 208, 51],
    ["D", 151, 229, 208, 51],
    ["E", 151, 304, 208, 51],
    ["F", 151, 379, 208, 51],
    ["H", 380, 154, 183, 58],
    ["G", 380, 304, 183, 51],
    ["I", 66, 487, 116, 67],
    ["J", 188, 487, 118, 67],
    ["K", 310, 487, 116, 67],
    ["L", 432, 487, 118, 67],
    ["M", 307, 567, 260, 48],
    ["N", 307, 639, 260, 48],
  ];
  const edges = {
    AB: "M264 56 V75",
    CD: "M151 180 V201",
    DE: "M151 255 V276",
    EF: "M151 330 V351",
    FC: "M47 379 H25 V154 H44",
    DG: "M255 229 H272 V304 H286",
    DH: "M255 229 H380 V186",
    FI: "M151 405 V433 H66 V451",
    FJ: "M151 405 V433 H188 V451",
    FK: "M151 405 V433 H310 V451",
    FL: "M151 405 V433 H432 V451",
    GM: "M472 304 H501 V567 H440",
    MN: "M307 591 V613",
    NH: "M437 639 H522 V154 H474",
  };
  const base =
    "<defs>" +
    ["arrow", "aon"]
      .map(
        (n, i) =>
          '<marker id="' +
          n +
          '" markerWidth="6" markerHeight="6" refX="5.6" refY="3" orient="auto-start-reverse"><path d="M0 0L6 3L0 6Z" fill="' +
          (i ? "#009e8b" : "#7894a6") +
          '"/></marker>',
      )
      .join("") +
    "</defs>";
  $("diagram").innerHTML =
    '<svg viewBox="0 0 536 682" xmlns="http://www.w3.org/2000/svg" aria-label="소래포구 단일 에이전트 아키텍처">' +
    base +
    '<rect x="9" y="77" width="480" height="340" rx="15" fill="#edf6f7" stroke="#95bdc1" stroke-width="1.4"/><text x="464" y="103" text-anchor="end" fill="#41777c" font-family="monospace" font-size="12">AGENT / 01</text>' +
    Object.entries(edges)
      .map(
        ([e, d]) =>
          '<path class="edge" data-edge="' +
          e +
          '" d="' +
          d +
          '" ' +
          (e === "DH" ? 'marker-start="url(#arrow)"' : "") +
          "/>",
      )
      .join("") +
    nodes
      .map(([id, x, y, w, h]) => {
        const ext = "IJKL".includes(id),
          future = "KL".includes(id),
          left = x - w / 2,
          top = y - h / 2;
        const label = ext
          ? { I: "기상청 API", J: "국립해양조사원", K: "CCTV·침수센서", L: "지형·배수시설" }[id]
          : labels[id];
        const sub = { I: "AWS · 매분", J: "API · 조석예보", K: "향후 연계", L: "DB · 향후 연계" }[id];
        const shape =
          id === "H"
            ? '<path class="box" d="M0 9C0 -4 183 -4 183 9V49C183 62 0 62 0 49Z"/><path d="M0 9 C0 22 183 22 183 9" fill="none" stroke="#a8bdca"/>'
            : '<rect class="box" width="' + w + '" height="' + h + '" rx="' + (id === "A" ? 23 : 9) + '"/>';
        return (
          '<g class="node ' +
          (future ? "future" : "") +
          '" tabindex="0" role="button" aria-label="' +
          labels[id] +
          '" data-node="' +
          id +
          '" transform="translate(' +
          left +
          " " +
          top +
          ')"><title>' +
          labels[id] +
          "</title>" +
          shape +
          '<text class="label" x="' +
          (w / 2) +
          '" y="' +
          (h / 2 + (ext ? -2 : id === "H" ? 10 : 5)) +
          '" text-anchor="middle" ' +
          (ext ? 'style="font-size:13.5px"' : "") +
          ">" +
          label +
          "</text>" +
          (ext
            ? '<text class="minitext" x="' + w / 2 + '" y="51" text-anchor="middle">' + sub + "</text>"
            : "") +
          "</g>"
        );
      })
      .join("") +
    "</svg>";
  for (const n of $$(".node")) {
    n.onclick = () => selectNode(n.dataset.node);
    n.onkeydown = (e) => {
      if (["Enter", " "].includes(e.key)) {
        e.preventDefault();
        n.onclick();
      }
    };
  }
}
function color(line) {
  const re =
    /(\/\*.*?\*\/|\/\/.*|"(?:\\.|[^"\\])*"|'[^']*'|\b(?:int|long|return|const|if|else|for|while|void|char|static|switch|case|break|continue|default|double|Risk|Run|Step|Frame|Memory|Stamp|History|Tools|Dataset|cJSON|FILE|NULL|[A-Z_]{2,})\b|\b\d+(?:\.\d+)?L*\b|\b\w+(?=\())/g;
  return line
    .split(re)
    .map((s, i) =>
      i % 2
        ? '<span class="' +
          (s[0] === "/"
            ? "cmt"
            : /^["']/.test(s)
              ? "str"
              : /^\d/.test(s)
                ? "num"
                : /^[a-z]\w*$/.test(s) &&
                    ![
                      "int",
                      "long",
                      "return",
                      "const",
                      "if",
                      "else",
                      "for",
                      "while",
                      "void",
                      "char",
                      "static",
                      "switch",
                      "case",
                      "break",
                      "continue",
                      "default",
                      "double",
                    ].includes(s)
                  ? "fun"
                  : "kw") +
          '">' +
          esc(s) +
          "</span>"
        : esc(s),
    )
    .join("");
}
function source(name) {
  const { file, lines, at, end } = table[name];
  $("filename").textContent = "src/" + file;
  let marks = {
    check_goal: "return day",
    run_agent: "while (",
    evaluate: events[idx].id === "C" ? "frame->rain" : "v.decision =",
    plan: run.mode === "replay" ? "int k = choose" : "int picked",
    acquire: "int x =",
    enforce:
      run.decision === 2
        ? "return PRIORITY"
        : run.decision === 3
          ? "return OUTSIDE"
          : run.decision === 0
            ? "return advice"
            : run.conflict || run.cm < 0
              ? "return VERIFY"
              : "if (missing",
    action: ["return 0", "return 1", "return 2", "return 3"][run.action],
    recall: "int distance",
    photo_record: "if (t ==",
    drainage_ready: "return 0",
    accept_outcome: "return n",
    load_data: "v->high =",
    fetch_rain: "return read_rain",
    fetch_tide: "read_tide(",
    model: "int ok =",
    feedback: "return log_line",
    needs_more: "return attempts",
  };
  if (name === "acquire" && run.mode === "replay") marks.acquire = "input->rain";
  let active = lines.findIndex((l, i) => i >= at && i <= end && l.includes(marks[name] || "return "));
  if (active < 0) active = at;
  currentCode = lines.slice(at, end + 1).join("\n");
  $("source").innerHTML = lines
    .slice(at, end + 1)
    .map(
      (line, i) =>
        '<div class="line ' +
        (at + i === active ? "hit" : "") +
        '" data-line="' +
        (at + i + 1) +
        '"><i>' +
        (at + i + 1) +
        "</i><code>" +
        color(line) +
        "</code></div>",
    )
    .join("");
  const row = $("source").querySelector(".hit");
  $("source").scrollTop = Math.max(
    0,
    ((active - at) * Math.round(row.getBoundingClientRect().height * 100)) / 100 -
      $("source").clientHeight * 0.39,
  );
  $("source").scrollLeft = 0;
}
function trace() {
  events = [
    { id: "A", n: 0 },
    { id: "B", n: 0, edge: "AB" },
    { id: "J", n: 0, edge: "FJ" },
    { id: "C", n: 0 },
    { id: "D", n: 0, edge: "CD" },
  ];
  for (let i = 0; i < run.steps.length; i++) {
    events.push(
      { id: "E", n: i, edge: "DE" },
      { id: "F", n: i, edge: "EF" },
      { id: "I", n: i + 1, edge: "FI" },
      { id: "C", n: i + 1, edge: "FC" },
      { id: "D", n: i + 1, edge: "CD" },
    );
  }
  const n = run.steps.length;
  events.push(
    { id: "H", n, edge: "DH" },
    { id: "G", n, edge: "DG" },
    { id: "M", n, edge: "GM" },
    { id: "N", n, edge: "MN" },
  );
  $("progress").max = events.length - 1;
}
function selectNode(id) {
  route = false;
  stop();
  pane = "view";
  trace();
  let pos = events.map((e) => e.id).lastIndexOf(id);
  if (pos === -1) {
    if ("KL".includes(id)) {
      const last = events.findLastIndex((e) => e.id === "F");
      events.splice(last + 1, 0, { id, n: run.steps.length, edge: "F" + id, inspect: true });
      pos = last + 1;
    }
  }
  idx = Math.max(0, pos);
  $("progress").max = events.length - 1;
  render();
}
const cite =
  "사진" +
  "　국립재난안전연구원 박형성, 2025. 8. 8. 공동세미나 발표자료 123쪽 · 강수　기상청 시흥 AWS 565 매분 관측자료 (KST)";
const fieldSource = '<a href="https://www.ii.re.kr/storage/data/2026/01/22/DATA_ATTACH_1769069829900.pdf#page=123" target="_blank" rel="noopener noreferrer">국립재난안전연구원 현장조사 사진 원문 123쪽</a>';
function photo22() {
  if (!shots.slice(0,3).every(Boolean)) return `<div class="eyebrow">2024. 08. 22　소래출장소 앞 통로</div>
  <h2>시흥 강수량이 같아도 통로의 상태는 달랐다</h2>
  <table class="fielddata"><tr><th>시각</th><th>시흥 60분</th><th>현장 기록</th></tr>
  <tr><td>05:58</td><td>0 mm</td><td>주의 단계 · 통로에 물이 고임</td></tr>
  <tr><td>06:48</td><td>0 mm</td><td>경계 단계 · 통로 침수와 안전 펜스</td></tr>
  <tr><td>15:54</td><td>0 mm</td><td>평시 · 물이 빠져 바닥이 드러남</td></tr></table>
  <p>시흥 관측소는 통로에서 약 3.5 km 떨어져 있다. 현장 기록은 판단 결과를 해석하는 데 사용했다.</p>
  <div class="cite">${fieldSource}</div>`;

  const t = ["05:58", "06:48", "15:54"],
    msg = ["주의 단계 · 통로에 물 고임", "경계 단계 · 통로 침수와 안전 펜스", "평시 · 물이 빠진 통로"];
  return (
    '<div class="eyebrow">2024. 08. 22　 /　소래출장소 인근　 ·　사후 현장 기록</div><h2>소래포구 통로 침수 때 시흥의 60분 강수량은 0 mm였다.</h2><div class="grid3 shots">' +
    t
      .map(
        (time, i) =>
          '<figure><img alt="' +
          time +
          " " +
          msg[i] +
          '" src="' +
          shots[i] +
          '"><figcaption><b>' +
          time +
          "</b>" +
          msg[i] +
          "</figcaption></figure>",
      )
      .join("") +
    '</div><p class="caution">약 3.5km 떨어진 시흥 관측소의 직전 1시간 강수량은 세 시점 모두 0 mm였다.<br>이 기록으로 소래포구 현장의 강우 여부나 침수 원인을 단정할 수 없다.</p><div class="cite">' +
    cite +
    "</div>"
  );
}
function photo23() {
  if (!shots[3]) return `<div class="eyebrow">2024. 08. 23　07:13</div>
    <h2>시흥과 송도 두 곳의 강수 기록</h2><table class="fielddata">
    <tr><th>인천 예측 고조위</th><th>시흥 60분</th><th>송도 60분</th></tr>
    <tr><td>952 cm</td><td>10.5 mm</td><td>4.5 mm</td></tr></table>
    <div class="cite">${fieldSource}</div>`;

  return (
    '<div class="eyebrow">2024. 08. 23　 /　소래출장소 인근　 ·　사후 현장 기록</div><h2>다음 날 07:13에는 시흥과 송도에서 강수가 관측됐다.</h2><div class="split"><figure><img alt="8월 23일 07:13 같은 통로의 물과 안전 펜스" src="' +
    shots[3] +
    '"><figcaption>07:13　같은 통로에 물과 안전 펜스가 보인다.</figcaption></figure><div><table><tr><th>항목</th><th>22일 06:48</th><th>23일 07:13</th></tr><tr><td>예측 고조위</td><td>967 cm</td><td>952 cm</td></tr><tr><td>고조 시각</td><td>06:29</td><td>07:06</td></tr><tr><td>시흥 60분</td><td>0.0 mm</td><td>10.5 mm</td></tr><tr><td>송도 60분</td><td>0.0 mm</td><td>4.5 mm</td></tr></table><p>23일의 인천 예측 고조위는 15cm 낮았다. 강수 조건이 달라 두 신호를 함께 검토해야 한다. 사진만으로 수심과 원인별 기여도를 비교할 수 없다.</p></div></div><div class="cite">' +
    cite +
    " · 송도 631 · 인천 조석표 전사값</div>"
  );
}
function graph() {
  const day = String(run.time).slice(0, 8);
  const data =
    run.mode === "replay"
      ? allRain.filter((a) => String(a[0]).startsWith(day) && Math.abs(a[3]) <= 60 && a[0] <= run.time)
      : [];
  if (data.length < 2) return "";
  const x = (a) => 48 + (a[3] + 60) * 4.6,
    y = (r) => 91 - r * 0.38;
  const lines = [7, 8]
    .map(
      (k, i) =>
        '<polyline fill="none" stroke="' +
        ["#007e75", "#426bb5"][i] +
        '" stroke-width="2.6" points="' +
        data.map((a) => x(a) + "," + y(a[k])).join(" ") +
        '"/>' +
        data
          .map(
            (a) =>
              '<circle cx="' +
              x(a) +
              '" cy="' +
              y(a[k]) +
              '" r="3" fill="' +
              ["#007e75", "#426bb5"][i] +
              '"><title>' +
              stamp(a[0]) +
              " " +
              rain(a[k]) +
              "</title></circle>",
          )
          .join(""),
    )
    .join("");
  return (
    '<div class="cite">시각별 직전 60분 강수량 (mm)　 <b style="color:#007e75">● 시흥</b>　<b style="color:#426bb5">● 송도</b>　 ·　원자료 대조용, 조회 로그와 구분</div><svg class="plot" viewBox="0 0 634 125" font-size="13" fill="#4e697b">' +
    [0, 10, 20]
      .map(
        (r) =>
          '<path stroke="#d3e1e7" d="M45 ' +
          y(10 * r) +
          'H609"/><text text-anchor="end" x="36" y="' +
          (y(10 * r) + 4) +
          '">' +
          r +
          "</text>",
      )
      .join("") +
    lines +
    '<text x="46" y="115">고조 60분 전</text><text x="324" text-anchor="middle" y="115">고조</text><text x="609" text-anchor="end" y="115">60분 후</text></svg>'
  );
}
function reason(v) {
  if (run.cm < 0) return "1순위. 조위 자료를 받지 못해 예측값과 시각을 다시 확인합니다.";
  if (v.conflict) return "1순위. 같은 지점·시각의 값이 충돌합니다. 원자료를 재확인합니다.";
  if (Math.abs(run.lag) > 60) return "당일 고조 전후 60분 범위 밖입니다.";
  if (run.cm >= 953) return "3순위. 경계 단계 이상(953 cm 이상)이므로 강수량과 관계없이 우선점검합니다.";
  if (run.cm >= 906 && v.low >= 2)
    return "3순위. 주의 단계에서 두 곳 이상이 직전 60분 강수량 0.5 mm 이상입니다.";
  if (v.missing) return "결측을 0 mm로 대체하지 않았습니다. 자료를 다시 확인합니다.";
  if (v.sensitive) return "4순위. 예측 고조위가 1 cm만 높아져도 우선점검 조건에 도달합니다.";
  if (v.low >= 2) return "두 곳 이상에서 강수가 관측됐습니다. 배수 상태를 확인합니다.";
  return "관측 범위에서 우선점검 조건을 충족하지 않았습니다.";
}
function labelMode() {
  return names[["replay", "simulation", "mock", "live"].indexOf(run.mode)];
}
function output() {
  const e = events[idx],
    n = e.n,
    id = e.id,
    s = run.steps[Math.min(n, run.steps.length - 1)],
    v = n === run.steps.length ? run : n ? run.steps[n - 1] : { low: 0, high: 4, conflict: 0, missing: 0 };
  const seen = run.steps.slice(0, n);
  const more = engine ? engine.needs_more(v.low, v.high, n) : n < run.steps.length;
  const moment = stamp(run.time);
  const meta =
    '<div class="eyebrow">' +
    labelMode() +
    "　 /　" +
    moment +
    " KST　 ·　" +
    (run.mode === "replay" ? "2024년 인천" : run.mode === "live" ? "현재 수집 요청" : "시험 전용 입력") +
    "</div>";
  const cm = run.cm < 0 ? "결측" : run.cm + " <small>cm</small>";
  const lag =
    run.cm < 0
      ? "시각 미확인"
      : run.lag === 0
        ? "고조 시각"
        : "고조 " + Math.abs(run.lag) + "분 " + (run.lag < 0 ? "전" : "후");
  const stats =
    '<div class="grid3 metrics"><div>인천 예측 고조위<div class="metric">' +
    cm +
    "</div>" +
    lag +
    '</div><div>강수 기준 충족 범위<div class="metric">' +
    showRange(v) +
    "</div>" +
    n +
    ' / 4곳 조회</div><div>점검 권고<div class="metric ' +
    (n === run.steps.length && run.decision === 2 ? "red" : "") +
    '">' +
    (n === run.steps.length ? actions[run.decision] : "수집 중") +
    "</div>" +
    (n === run.steps.length ? run.cycle + "초 후 재조회 권장" : "미확정") +
    "</div></div>";
  const detail =
    "<table><tr><th>관측소</th><th>직전 60분</th><th>선택 주체</th><th>강수 지점 범위</th></tr>" +
    seen
      .map(
        (z) =>
          "<tr><td>" +
          gauge[z.k] +
          " " +
          z.station +
          "</td><td>" +
          rain(z.rain) +
          "</td><td>" +
          planner(z) +
          "</td><td>" +
          showRange(z) +
          "</td></tr>",
      )
      .join("") +
    "</table>";
  const stepRows =
    '<div class="note">' +
    (n === 0
      ? "아직 강수량을 읽지 않았습니다."
      : seen.map((z) => gauge[z.k] + " " + rain(z.rain)).join("　 ·　 ")) +
    "</div>";
  const sourceType =
    run.mode === "live" ? "기상청 API허브" : run.mode === "replay" ? "기상청 AWS 보존 자료" : "시험용 입력";
  const foot =
    '<p class="cite">이 수치는 침수 확률이나 수심이 아닙니다. 연구용 점검 기준이며 외부 경보를 발령하지 않습니다.</p>';
  const past = run.past
    ? "<p>과거 유사 사례　<b>" +
      stamp(run.past) +
      " KST</b>　예측 고조위 " +
      run.pastCm +
      "cm · 강수 확인 " +
      run.pastWet +
      "곳 · " +
      actions[run.pastDecision] +
      "</p>"
    : "<p>비교할 이전 관측 기록이 없습니다.</p>";
  if (pane === "photos")
    return photo22() + '<hr style="margin:24px 0;border:1px solid #e4ebef">' + photo23();
  if (pane === "logs")
    return (
      meta +
      '<h2>단계별 실행 기록</h2><div class="cite">기록을 선택하면 해당 단계의 소스코드와 입출력을 확인합니다. 흐린 행은 이후 재생할 기록입니다.</div>' +
      events
        .map(
          (z, i) =>
            '<button data-log="' +
            i +
            '" class="entry ' +
            (idx === i ? "current" : idx < i ? "future" : "") +
            '"><b>' +
            String(i + 1).padStart(2, "0") +
            "</b>" +
            esc(summary(z)) +
            "</button>",
        )
        .join("")
    );
  let title = labels[id],
    body = "",
    intro = meta;
  switch (id) {
    case "A":
      if (run.mode === "replay")
        return (
          photo22() +
          '<p class="note">감시 목표　인근 강수와 인천 예측 고조위를 함께 읽어 담당자의 현장 확인 순서를 정합니다. · 관측 시각 ' +
          moment +
          "</p>"
        );
      body =
        "<p>입력　" +
        moment +
        ' KST</p><p class="note">관측 시각을 검증한 뒤 인천 조석예보와 인근 강수 자료로 점검의 우선순위를 판단합니다.</p>';
      break;
    case "B":
      if (run.mode === "replay")
        return (
          photo23() +
          '<p class="note">단일 에이전트가 관측소를 순차적으로 조회합니다. 현재 선택한 실행 기록은 ' +
          moment +
          "입니다.</p>"
        );
      body =
        "<p>" +
        labelMode() +
        ' · 한 에이전트가 예측 조위와 네 곳의 관측 후보를 확인합니다.</p><p class="note">' +
        run.steps.length +
        "회 조회 후 " +
        actions[run.decision] +
        " 권고를 기록했습니다.</p>";
      break;
    case "C":
      title = n ? gauge[seen.at(-1).k] + " 관측값을 반영했습니다." : "조위와 기준 시각을 확인합니다.";
      body =
        stats +
        (n ? detail : "<p>시흥 565, 송도 631, 신현동 367, 인천연수 512가 조회 후보입니다.</p>") +
        '<p class="note">결측 ' +
        v.missing +
        "곳 · 충돌 " +
        v.conflict +
        "곳 · 미조회 " +
        (4 - n) +
        "곳. 유효한 값만 강수 여부에 반영합니다.</p>";
      break;
    case "D":
      title = "강수 기준을 충족한 관측소는 " + showRange(v) + "입니다.";
      body =
        stats +
        stepRows +
        "<p>하한은 0.5mm 이상을 확인한 지점 수입니다. 상한은 네 곳에서 0.5mm 미만으로 확인된 지점을 뺀 값입니다.</p><p><b>" +
        (more ? "추가 조회가 필요합니다." : "관측소 조회를 마칩니다.") +
        "</b> " +
        (more ? "두 곳 이상이라는 조건이 바뀔 수 있습니다." : reason(v)) +
        "</p>" +
        foot;
      break;
    case "E":
    case "F":
      title = (id === "E" ? "다음 조회 계획　" : "선택한 도구　") + gauge[s.k] + " AWS " + s.station;
      body =
        stats +
        "<p>입력　" +
        sourceType +
        " · " +
        moment +
        ' · 직전 60분 누적 강수량</p><div class="note"><b>' +
        planner(s) +
        "</b>　" +
        esc(s.why) +
        "</div><p>" +
        (id === "F"
          ? "도구 반환값　<b>" + rain(s.rain) + "</b>"
          : "계획 결과　" + (n + 1) + "번째로 " + gauge[s.k] + " 지점을 조회합니다.") +
        '</p><p class="cite">연동 시 LLM은 미조회 지점 중 하나만 고를 수 있습니다. 미조회 지점의 충돌은 조기 종료 시 드러나지 않을 수 있습니다.</p>';
      break;
    case "I":
      title = sourceType + "　 /　" + moment;
      body =
        detail +
        "<p>결과　" +
        seen.map((z) => gauge[z.k] + " " + rain(z.rain)).join("　 ·　 ") +
        "</p>" +
        graph() +
        '<p class="cite">' +
        (run.mode === "replay"
          ? "저장된 관측자료를 읽었습니다. 이 단계에서 외부 API 호출은 없습니다."
          : "응답 시각과 지점 번호를 대조합니다. 오류는 결측으로 남깁니다.") +
        "</p>";
      break;
    case "J":
      title = "인천 예측 고조위　" + (run.cm < 0 ? "조회 불가" : run.cm + "cm · " + lag);
      body =
        "<p>입력　인천 DT_0001　 /　" +
        moment +
        ' KST</p><div class="note">' +
        (run.mode === "replay"
          ? "조석표 전사값 · 22일 06:29 967cm / 23일 07:06 952cm. 인천 기준면(D.L.) 기준이며 소래포구 현장 실측 수위와 다릅니다."
          : "응답 상태　" + (run.mode === "mock" ? (run.cm < 0 ? "조위 자료 미수신" : "모의 조석 응답") : esc(run.source))) +
        "</div><p>고조 전후 60분을 점검합니다. 예측 고조위 953cm 이상은 강수와 무관하게 우선점검하며 906cm 이상 953cm 미만은 두 지점의 강수 조건을 함께 봅니다.</p>" +
        foot;
      break;
    case "K":
      return (
        '<div class="note"><b>향후 연계</b>　실시간 CCTV·침수센서는 연결하지 않았습니다. 현장 기록은 사후 비교 자료로 사용합니다.</div>' +
        photo22()
      );
    case "L":
      body =
        '<p class="note"><b>향후 연계 · 데이터베이스 미연결</b></p><p>지형고, 관저고, 배수구 상태 및 펌프 운전 기록이 필요합니다. 현재 입력값은 없으며 위험도 계산에 반영하지 않습니다.</p><p>반환값　drainage_ready() = ' +
        run.db +
        "</p>";
      break;
    case "H":
      title = "현재 시각보다 앞선 유사 기록을 찾습니다.";
      body =
        stats +
        past +
        '<p class="cite">고조위 차이(cm) + 고조 대비 시각 차이(분) + 5 × 확인 강수 지점 수 차이가 가장 작은 기록을 고릅니다. 동점이면 최근 기록을 씁니다.</p><div class="note">이전 피드백　' +
        esc(run.feedback || historyText() || "확인된 기록 없음") +
        "</div>";
      break;
    case "G":
    case "M":
      title = (id === "G" ? "판단 우선순위에 따른 권고　" : "담당자 권고　") + actions[run.decision];
      body =
        stats +
        "<p><b>판단 근거</b>　" +
        reason(run) +
        '</p><div class="note">' +
        (id === "M"
          ? rec[run.action]
          : "<b>" +
            (run.mode === "mock"
              ? (run.failures ? "통신 장애" : "LLM 모의 제안")
              : run.mode === "live" && !run.failures
                ? "OpenAI 제안"
                : "실행 상태") +
            "</b>　" +
            ((run.mode === "mock" && !run.failures) || (run.mode === "live" && !run.failures)
              ? actions[run.proposal] + " · "
              : "") +
            esc(run.mode === "mock" && run.failures ? "조위와 강수량 4곳 모두 결측. 0 mm로 대체하지 않고 재확인합니다." : run.note)) +
        "</div>" +
        past +
        foot;
      break;
    case "N":
      title = "담당자의 확인 결과를 기록합니다.";
      body =
        "<p>입력　" +
        moment +
        " · " +
        actions[run.decision] +
        "　 /　재조회 권장 간격 " +
        run.cycle +
        "초</p><p>" +
        rec[run.action] +
        '</p><div class="note" id="feedbackState">' +
        esc(stored() ? "기록됨　" + stored() : "미확인 · 현장 결과를 임의로 채우지 않습니다.") +
        "</div>" +
        ["물 확인", "물 없음", "확인 불가"]
          .map((s, i) => '<button data-fb="' + (i + 1) + '">' + s + "</button>")
          .join("") +
        '<p class="cite">' +
        (run.mode === "live"
          ? "결과는 실행 폴더의 results/feedback.csv에 저장됩니다."
          : "시연 입력은 이 브라우저에만 기록합니다. 저장 권한이 없으면 현재 화면에서만 유지합니다.") +
        " 다음 관측의 참고 기록이며 자동으로 임계값을 바꾸지 않습니다.</p>";
      break;
  }
  return intro + "<h2>" + title + "</h2>" + body;
}
function planner(z) {
  return z.planner === 1
    ? run.mode === "mock"
      ? "모의 LLM"
      : "OpenAI"
    : z.planner === -1
      ? "대체 조회 순서"
      : "조회 순서 규칙";
}
function summary(e) {
  const s = run.steps[Math.min(e.n, run.steps.length - 1)],
    p = run.steps[e.n - 1];
  return (
    labels[e.id] +
    "　 ·　" +
    {
      A: "소래포구 통로 점검",
      B: labelMode(),
      C: p ? gauge[p.k] + " " + rain(p.rain) : stamp(run.time),
      D: showRange(p || { low: 0, high: 4 }),
      E: planner(s) + " / " + gauge[s.k],
      F: "AWS " + s.station,
      G: actions[run.decision],
      H: run.past ? stamp(run.past) : "기록 없음",
      I: p ? rain(p.rain) : "",
      J: run.cm < 0 ? "결측" : run.cm + " cm",
      K: "미연결",
      L: "미연결",
      M: actions[run.decision] + " · " + run.cycle + "초",
      N: stored() || "확인 대기",
    }[e.id]
  );
}
function fkey() {
  return "sorae5." + run.mode + "." + run.time + "." + run.cm;
}
function stored() {
  try {
    return cache[fkey()] || localStorage.getItem(fkey()) || "";
  } catch {
    return cache[fkey()] || "";
  }
}
function historyText() {
  if (!run.past || run.mode !== "replay") return "";
  const k = "sorae5.replay." + run.past + "." + run.pastCm;
  try {
    return cache[k] || localStorage.getItem(k) || "";
  } catch {
    return cache[k] || "";
  }
}
async function submit(n) {
  if (engine && !engine.accept_outcome(n)) return;
  const value = ["", "물 확인", "물 없음", "확인 불가"][n],
    key = fkey();
  if (run.mode === "live") {
    try {
      const a = await post("/feedback/" + run.time + "/" + n);
      if (!a.ok) throw Error();
    } catch {
      return pop("피드백 저장 실패", "실행 서버와 최신 관측 시각을 확인하세요.");
    }
  } else {
    try {
      localStorage.setItem(key, value);
    } catch {}
  }
  cache[key] = value;
  if (key === fkey()) {
    render();
    $("diagram").querySelector('[data-edge="NH"]').classList.add("on");
  }
}
function render() {
  const e = events[idx],
    id = e.id;
  document.body.classList.toggle("running", playing);
  for (const b of $$(".modes button")) b.classList.toggle("sel", b.dataset.mode === mode);
  for (const node of $$(".node")) {
    node.classList.toggle("active", node.dataset.node === id);
    node.setAttribute("aria-pressed", String(node.dataset.node === id));
  }
  for (const edge of $$(".edge")) {
    const on = edge.dataset.edge === e.edge;
    edge.classList.toggle("on", on);
    if (edge.dataset.edge === "DH")
      edge.setAttribute("marker-start", "url(#" + (on ? "aon" : "arrow") + ")");
  }
  $("active").textContent = labels[id];
  $("idx").textContent = String(idx + 1).padStart(2, "0") + " / " + events.length;
  $("progress").value = idx;
  $("play").textContent = playing ? "Ⅱ" : "▶";
  $("start").textContent = busy
    ? "수집 중…"
    : mode === "live"
      ? "▶　실시간 연동"
      : playing
        ? "Ⅱ　일시정지"
        : "▶　START";
  $("start").disabled = busy;
  $("case").disabled = mode === "live";
  $("watch").hidden = mode !== "live";
  $("watch").textContent = loop ? "반복 켜짐" : "반복 꺼짐";
  $("modeStatus").textContent =
    (mode === "live" && run.mode !== "live" ? "LIVE 대기 · " : "") + labelMode() + " · " + stamp(run.time);
  $("modeStatus").className = "status " + (run.mode === "replay" ? "" : "sim");
  let fn = [...funcs[id]];
  if (["live", "mock"].includes(run.mode) && "IJ".includes(id)) fn.unshift(fn.splice(1, 1)[0]);
  $("func").innerHTML = fn.map((x) => '<option value="' + x + '">' + x + "()</option>").join("");
  source(fn[0]);
  const decision = engine?.enforce(
    run.cm,
    run.lag,
    run.low,
    run.high,
    run.missing,
    run.conflict,
    run.proposal,
  );
  $("runtime").textContent = engine
    ? decision === run.decision && engine.interval(decision) === run.cycle
      ? "C11 · WASM ✓"
      : "재계산 불일치"
    : "C11 기록";
  for (const b of $$(".tabs button")) b.classList.toggle("sel", b.id === pane);
  $("output").innerHTML =
    (mode === "live" && run.mode !== "live"
      ? '<div class="note">' +
        esc(liveError || "아직 실시간 결과가 없습니다. 아래는 선택해 둔 기록입니다.") +
        "</div>"
      : "") + output();
  $("output").scrollTop = 0;
  for (const b of $$("[data-log]")) b.onclick = () => jump(+b.dataset.log);
  for (const b of $$("[data-fb]")) b.onclick = () => submit(+b.dataset.fb);
}
function stop() {
  playing = false;
  clearTimeout(timer);
}
function jump(pos) {
  route = false;
  stop();
  idx = Math.min(Math.max(0, pos), events.length - 1);
  pane = "view";
  render();
}
// The entry point replays the two consecutive stored observations only.
// No slides, video, external calls or real-time mode are opened on load.
let route = false;
function beginCase(t) {
  run = getRun(t);
  $("case").value = String(runs.indexOf(run));
  trace();
  idx = 2; // Start at the tide input, skip the contextual photo review.
  pane = "view";
  playing = true;
  render();
  tick();
}
function tick() {
  if (route && idx === events.length - 1 && run.time === 202408230644) {
    timer = setTimeout(() => {
      if (playing && route) beginCase(202408230645);
    }, 3200 / +$("speed").value);
    return;
  }
  if (idx >= events.length - 1) {
    route = false;
    stop();
    render();
    return;
  }
  timer = setTimeout(
    () => {
      if (!playing) return;
      idx++;
      render();
      tick();
    },
    (route ? (["G", "M"].includes(events[idx].id) ? 4100 : 1300) : (["A", "B", "G", "M"].includes(events[idx].id) ? 4800 : 2250)) / +$("speed").value,
  );
}
function toggle() {
  if (!playing && events.some((e) => e.inspect)) {
    trace();
    idx = 0;
  }
  if (playing) {
    stop();
    render();
    return;
  }
  if (idx === events.length - 1 && !route) idx = 0;
  playing = true;
  pane = "view";
  render();
  tick();
}
function pop(title, html) {
  $("info").innerHTML = "<h2>" + title + "</h2>" + html;
  if (!$("dialog").open) $("dialog").showModal();
}
const liveGuide =
  "<p>신규 수집은 패키지의 <b>LIVE_RUN.cmd</b> 또는 <code>bin/sorae --serve</code>를 실행한 뒤 <b>http://127.0.0.1:8765/</b>에서 시작합니다.</p><p>서버에 KMA_AUTH_KEY, KHOA_SERVICE_KEY, OPENAI_API_KEY 환경 변수와 인터넷 연결이 필요합니다. 키를 브라우저에 붙여 넣지 마세요.</p><p>한 회에 조석예보 1건, 강수 조회 최대 4건, 유료 모델 호출 최대 5건이 발생합니다. 반복은 기본으로 꺼져 있습니다.</p>";
function post(path) {
  return fetch(path, {
    method: "POST",
    headers: { "X-Sorae-Run": "1" },
    signal: AbortSignal.timeout(230000),
  });
}
function cancelLive() {
  loop = false;
  clearTimeout(liveTimer);
}
async function live() {
  if (busy) return;
  stop();
  if (location.origin !== "http://127.0.0.1:8765") {
    cancelLive();
    render();
    return pop("실시간 연동 환경", liveGuide);
  }
  busy = true;
  liveError = "";
  render();
  try {
    const res = await post("/run");
    if (!res.ok) throw Error("환경 변수와 실행 폴더를 확인하세요.");
    const data = await res.json();
    if (data.mode !== "live" || !data.steps?.length) throw Error("유효한 결과가 없습니다.");
    if (mode !== "live") return;
    session.push(data);
    run = data;
    trace();
    idx = events.length - 3;
    pane = "view";
    if (loop) liveTimer = setTimeout(live, run.cycle * 1000);
  } catch {
    cancelLive();
    liveError = "수집 실패 · 마지막 화면을 유지합니다.";
    if (mode === "live")
      pop(
        "새로운 실행 결과가 없습니다.",
        liveGuide + "<p>인증 정보, 실행 폴더 및 서버 상태를 확인하세요.</p>",
      );
  } finally {
    busy = false;
    render();
  }
}
function changeMode(m) {
  route = false;
  stop();
  cancelLive();
  mode = m;
  liveError = "";
  pane = "view";
  if (m !== "live") {
    run = runs[+$("case").value];
    trace();
    idx = 0;
  } else if (session.length) {
    run = session.at(-1);
    trace();
    idx = events.length - 3;
  }
  render();
  if (m === "live" && location.protocol === "file:") pop("실시간 연동 환경", liveGuide);
}
function setup() {
  diagram();
  const sample = [202408230645, 202408220648, 202408230644, 202408230713];
  const group = (name, arr) =>
    '<optgroup label="' +
    name +
    '">' +
    arr
      .map(
        (r) =>
          '<option value="' +
          runs.indexOf(r) +
          '">' +
          (r.mode === "replay"
            ? "관측 재생  ·  " + stamp(r.time) + "  /  " + actions[r.decision]
            : r.mode === "mock"
              ? (r.failures ? "모의 시험 2  ·  조위·강수 미수신" : "모의 시험 1  ·  LLM 관찰 유지 제안")
              : "시뮬레이션  ·  " +
                ["강수 결측", "동일 지점 충돌", "낮은 신호", "API 자료 없음"][runs.indexOf(r) - 76]) +
          "</option>",
      )
      .join("") +
    "</optgroup>";
  $("case").innerHTML =
    group("주요 시각", sample.map(getRun)) +
    group("예외 상황", runs.slice(76)) +
    group("전체 관측 재생 · 76개 시각", runs.slice(0, 76));
  $("case").onchange = () => {
  route = false;
    stop();
    run = runs[+$("case").value];
    trace();
    jump(run.mode === "replay" ? 2 : events.length - 3);
  };
  for (const b of $$(".modes button")) b.onclick = () => changeMode(b.dataset.mode);
  $("func").onchange = () => source($("func").value);
  $("copy").onclick = async () => {
    try {
      await navigator.clipboard.writeText(currentCode);
    } catch {
      const t = document.createElement("textarea");
      t.value = currentCode;
      document.body.append(t);
      t.select();
      const ok = document.execCommand("copy");
      t.remove();
      if (!ok) return pop("코드 선택 후 복사", '<pre style="overflow:auto">' + esc(currentCode) + "</pre>");
    }
    $("copy").textContent = "복사됨";
    setTimeout(() => ($("copy").textContent = "복사"), 1100);
  };
  $("start").onclick = () => {
    if (mode === "live") return live();
    if (playing || route) return toggle();
    trace();
    idx = 0;
    toggle();
  };
  $("play").onclick = toggle;
  $("back").onclick = () => jump(idx - 1);
  $("next").onclick = () => jump(idx + 1);
  $("reset").onclick = () => {
    trace();
    jump(0);
  };
  $("progress").oninput = () => jump(+$("progress").value);
  $("speed").onchange = () => {
    if (playing) {
      clearTimeout(timer);
      tick();
    }
  };
  $("screen").onclick = async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else await document.documentElement.requestFullscreen();
    } catch {
      pop("전체화면", "브라우저의 전체화면 기능(F11)을 사용하세요.");
    }
  };
  $("help").onclick = () =>
    pop(
      "소래포구 연안 침수 감시 에이전트 v5.0",
      "<p><b>00_START.html</b>은 8월 23일 06:44와 06:45의 에이전트 실행 기록을 차례로 보여 줍니다. 두 시각은 저장된 관측 시각입니다. <b>단계별 확인</b>에서는 입력을 고르고 왼쪽의 단계를 선택합니다. 상단 함수명 목록에서 관련 코드를 바꿀 수 있습니다.</p><p>파란색 계열 선은 정보 경로이며 녹색은 현재 선택한 단계입니다. 강조 코드는 해당 단계의 대표 구문입니다. 점선 노드는 향후 연계 대상입니다.</p><p>두 모의 시험은 고정 응답과 통신 장애로 구현 동작을 시험한 기록입니다. 실제 OpenAI 답변과 구분합니다. 현장 사진은 위험 판단에서 제외했습니다.</p>" +
        liveGuide,
    );
  $("watch").onclick = () => {
    if (loop) cancelLive();
    else {
      loop = true;
      live();
    }
    render();
  };
  $("close").onclick = () => $("dialog").close();
  for (const b of $$(".tabs button"))
    b.onclick = () => {
      stop();
      pane = b.id;
      render();
    };
  document.addEventListener("keydown", (e) => {
    if ($("dialog").open || ["SELECT", "BUTTON", "INPUT"].includes(e.target.tagName)) return;
    if (e.key === "ArrowRight") jump(idx + 1);
    if (e.key === "ArrowLeft") jump(idx - 1);
    if (e.code === "Space") {
      e.preventDefault();
      toggle();
    }
  });
  trace();
  render();
}
setup();
if (location.pathname.endsWith("/00_START.html") || location.hash === "#agent") {
  route = true;
  beginCase(202408230644);
}
