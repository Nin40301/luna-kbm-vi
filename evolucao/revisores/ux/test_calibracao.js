/* Teste local do protótipo isolado. Rodar: node test_calibracao.js */
"use strict";
const assert = require("assert");
const C = require("./calibracao.js");
let n = 0; const t = (name, fn) => { fn(); n++; console.log("ok -", name); };

t("counts/360: 800 DPI e 25,4 cm/360 = 8000 counts", () =>
  assert.strictEqual(Math.round(C.countsPer360(800, 25.4)), 8000));
t("counts/360 inválido retorna null (não NaN na tela)", () => {
  assert.strictEqual(C.countsPer360(0, 30), null);
  assert.strictEqual(C.countsPer360(800, -1), null);
});
t("sens: querer giro 2x mais lento corta o sens pela metade", () =>
  assert.strictEqual(C.suggestedSens(20, 20, 40), 10));
t("sens é limitado à faixa do slider", () =>
  assert.strictEqual(C.suggestedSens(90, 10, 5, 1, 100), 100));
t("trocar p/ mouse com dobro do DPI mantém sensação cortando sens", () =>
  assert.strictEqual(C.sensForNewDpi(20, 800, 1600), 10));
t("ADS 50% = metade do sens", () => assert.strictEqual(C.adsSens(20, 50), 10));

t("deadzone: repouso limpo sugere mínimo, não inventa zona morta", () => {
  const r = C.suggestDeadzone([0,0,0,0,0,0,0,0,0,0]);
  assert.strictEqual(r.ok, true); assert.strictEqual(r.value, 2); // só a margem
});
t("deadzone: jitter até ~6 sugere acima do p95", () => {
  const r = C.suggestDeadzone([1,2,2,3,3,4,4,5,5,6]);
  assert.strictEqual(r.ok, true); assert.ok(r.value >= 7 && r.value <= 9, r.value);
});
t("deadzone: poucas amostras pede mais, não chuta", () =>
  assert.strictEqual(C.suggestDeadzone([1,2]).ok, false));

t("anti-stuck: segurar W com report fresco NUNCA libera", () =>
  assert.deepStrictEqual(
    C.stuckKeysToRelease({ down:["W"], lastReportMs: 60900, devicePresent:true }, 61000), []));
/* nota: segurar a tecla renova o report a cada poll; o que libera é o
   report PARAR de chegar, nunca o tempo de tecla segurada. */
t("anti-stuck: report parado > limiar libera", () =>
  assert.deepStrictEqual(
    C.stuckKeysToRelease({ down:["W","SHIFT"], lastReportMs: 0, devicePresent:true }, 5000, 1500),
    ["W","SHIFT"]));
t("anti-stuck: dispositivo sumiu libera na hora", () =>
  assert.deepStrictEqual(
    C.stuckKeysToRelease({ down:["W"], lastReportMs: 9999, devicePresent:false }, 10000), ["W"]));
t("anti-stuck: pânico do usuário libera tudo", () =>
  assert.deepStrictEqual(
    C.stuckKeysToRelease({ down:["W"], lastReportMs: 9999, devicePresent:true, panic:true }, 10000), ["W"]));

t("conflito: mesma tecla em foot e vehicle NÃO é conflito", () =>
  assert.deepStrictEqual(C.findRemapConflicts([
    { id:"jump", layer:"foot", pc:["SPACE"] },
    { id:"handbrake", layer:"vehicle", pc:["SPACE"] }]), []));
t("conflito: tecla em both colide com foot e nomeia o par", () => {
  const c = C.findRemapConflicts([
    { id:"enter", layer:"both", pc:["F"] },
    { id:"melee", layer:"foot", pc:["F"] }]);
  assert.strictEqual(c.length, 1);
  assert.deepStrictEqual([c[0].key, c[0].layer, c[0].a, c[0].b], ["F","foot","enter","melee"]);
});

t("latência: 250Hz inject + 16ms smooth aparece no orçamento", () => {
  const b = C.latencyBudgetMs({ pollHz: 1000, injectHz: 250, smoothMs: 16 });
  assert.strictEqual(b.worstCaseMs, 21); // 1 + 4 + 16
  assert.ok(b.note.includes("exclui"));
});

t("backup: ida e volta valida; adulterado é recusado", () => {
  const b = C.makeBackup({ profile: "gta6", sens: 12 }, { fromVersion: "v3" });
  assert.strictEqual(C.validateBackup(b).ok, true);
  b.payload.sens = 99;
  const r = C.validateBackup(b);
  assert.strictEqual(r.ok, false); assert.ok(r.errors[0].includes("checksum"));
});
t("backup: schema futuro é recusado com motivo legível", () => {
  const b = C.makeBackup({}, {}); b.schema = 99;
  assert.strictEqual(C.validateBackup(b).ok, false);
});

console.log("\n" + n + " testes passaram");
