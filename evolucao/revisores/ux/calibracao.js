/* LUNA KBM VI — protótipo isolado de calibração (revisor UX, 2026-12-28).
   Lógica pura, sem rede, sem PS5. Não é código de produção: a escala `sens`
   da LUNA precisa ser confirmada no console antes de ligar isto ao perfil real.
   Funciona no browser (window.LunaCalib) e no Node (module.exports) p/ teste. */
(function (root) {
  "use strict";
  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
  const isNum = (v) => typeof v === "number" && Number.isFinite(v);

  /* --- Sensibilidade em unidade real (inspirado no cm/360 do XIM MATRIX) ---
     counts/360 = DPI * (cm/360 / 2,54). Dobrar o DPI sem mexer no sens
     dobra a velocidade: por isso DPI precisa ser campo explícito, não chute. */
  function countsPer360(dpi, cm360) {
    if (!isNum(dpi) || !isNum(cm360) || dpi <= 0 || cm360 <= 0) return null;
    return dpi * (cm360 / 2.54);
  }
  /* Sens sugerido a partir de uma referência conhecida do próprio usuário:
     se ele quer giro mais lento (cm/360 maior), o sens cai proporcionalmente.
     baseSens/refCm360 = ponto que ele já conhece; targetCm360 = onde quer chegar. */
  function suggestedSens(baseSens, refCm360, targetCm360, min, max) {
    if (![baseSens, refCm360, targetCm360].every(isNum)) return null;
    if (baseSens <= 0 || refCm360 <= 0 || targetCm360 <= 0) return null;
    const raw = baseSens * (refCm360 / targetCm360);
    return Math.round(clamp(raw, isNum(min) ? min : 1, isNum(max) ? max : 100));
  }
  /* Correção ao trocar de mouse/DPI mantendo a mesma sensação:
     sens_novo = sens_atual * DPI_atual / DPI_novo. */
  function sensForNewDpi(sens, oldDpi, newDpi) {
    if (![sens, oldDpi, newDpi].every(isNum) || sens <= 0 || oldDpi <= 0 || newDpi <= 0) return null;
    return Math.round(sens * (oldDpi / newDpi) * 10) / 10;
  }
  function adsSens(sens, adsPct) {
    if (!isNum(sens) || !isNum(adsPct)) return null;
    return Math.round(sens * clamp(adsPct, 10, 200) / 100 * 10) / 10;
  }

  /* --- Deadzone a partir de jitter em repouso (não de chute) ---
     Amostras = magnitudes do stick/mouse parado. Sugestão = p95 + margem,
     limitada. Se o repouso já é limpo, sugere o mínimo (não inventa deadzone). */
  function percentile(sorted, p) {
    if (!sorted.length) return null;
    const i = clamp(Math.ceil(p / 100 * sorted.length) - 1, 0, sorted.length - 1);
    return sorted[i];
  }
  function suggestDeadzone(samples, opts) {
    const o = Object.assign({ margin: 2, min: 0, max: 30 }, opts || {});
    if (!Array.isArray(samples) || samples.length < 5) return { ok: false, reason: "amostras-insuficientes", need: 5 };
    const clean = samples.filter(isNum).map(Math.abs).sort((a, b) => a - b);
    if (clean.length < 5) return { ok: false, reason: "amostras-insuficientes", need: 5 };
    const p95 = percentile(clean, 95);
    const value = Math.round(clamp(p95 + o.margin, o.min, o.max));
    return { ok: true, value, p95, max: clean[clean.length - 1], n: clean.length,
             warn: p95 > o.max ? "jitter-alto-verificar-hardware" : null };
  }

  /* --- Anti-stuck: tecla presa só é liberada com evidência, não por tempo ---
     Segurar W por 60s andando é legítimo. Liberar só quando: dispositivo
     sumiu, report parou de chegar (idade > limiar) OU pânico do usuário.
     Retorna lista de teclas a liberar; nunca libera com report fresco. */
  function stuckKeysToRelease(state, nowMs, staleMs) {
    const out = [];
    if (!state || !Array.isArray(state.down)) return out;
    const stale = isNum(staleMs) ? staleMs : 1500;
    const reportAge = isNum(state.lastReportMs) ? nowMs - state.lastReportMs : Infinity;
    const deviceGone = state.devicePresent === false;
    for (const k of state.down) {
      if (state.panic === true || deviceGone || reportAge > stale) out.push(k);
    }
    return out;
  }

  /* --- Conflitos de remapeamento por camada (foot/vehicle/bike/air/both) ---
     Regra já documentada na LUNA: 1 tecla = 1 ação por modo; `both` conta
     em todos. Aqui ela vira checagem visual antes de salvar, com o par
     conflitante nomeado (não só "erro"). */
  const LAYERS = ["foot", "vehicle", "bike", "air"];
  function layersOf(action) {
    if (!action || action.layer === "both" || !action.layer) return LAYERS.slice();
    return LAYERS.includes(action.layer) ? [action.layer] : [];
  }
  function findRemapConflicts(actions) {
    const conflicts = [];
    if (!Array.isArray(actions)) return conflicts;
    const seen = new Map(); // "layer|KEY" -> actionId
    for (const a of actions) {
      for (const key of (a.pc || []).filter(Boolean)) {
        for (const layer of layersOf(a)) {
          const id = layer + "|" + String(key).toUpperCase();
          if (seen.has(id) && seen.get(id) !== a.id) {
            conflicts.push({ key: String(key).toUpperCase(), layer, a: seen.get(id), b: a.id });
          } else seen.set(id, a.id);
        }
      }
    }
    return conflicts;
  }

  /* --- Orçamento de latência (estimativa honesta, não medição) ---
     Soma pior caso dos intervalos conhecidos. Serve p/ mostrar ao usuário
     o custo de smooth_ms e de Hz baixo; NÃO promete latência total do PS5/TV. */
  function latencyBudgetMs(o) {
    const x = o || {};
    const parts = {};
    if (isNum(x.pollHz) && x.pollHz > 0) parts.poll = 1000 / x.pollHz;
    if (isNum(x.injectHz) && x.injectHz > 0) parts.inject = 1000 / x.injectHz;
    if (isNum(x.smoothMs) && x.smoothMs >= 0) parts.smooth = x.smoothMs;
    const total = Object.values(parts).reduce((s, v) => s + v, 0);
    return { parts, worstCaseMs: Math.round(total * 10) / 10,
             note: "estimativa dos intervalos configuráveis; exclui USB do PS5, jogo e TV" };
  }

  /* --- Backup de config: envelope versionado + checksum simples ---
     Importar sem validar é como se perde perfil bom. Checksum aqui é
     detecção de corrupção/truncamento (FNV-1a), não segurança criptográfica. */
  function fnv1a(str) {
    let h = 0x811c9dc5;
    for (let i = 0; i < str.length; i++) { h ^= str.charCodeAt(i); h = Math.imul(h, 0x01000193) >>> 0; }
    return ("0000000" + h.toString(16)).slice(-8);
  }
  function makeBackup(payload, meta) {
    const body = JSON.stringify(payload);
    return { app: "LUNA KBM VI", kind: "luna-backup", schema: 1,
             created: (meta && meta.created) || null,
             fromVersion: (meta && meta.fromVersion) || null,
             checksum: fnv1a(body), payload };
  }
  function validateBackup(obj) {
    const errors = [];
    if (!obj || typeof obj !== "object") return { ok: false, errors: ["não é um objeto JSON"] };
    if (obj.kind !== "luna-backup") errors.push("kind diferente de luna-backup");
    if (obj.schema !== 1) errors.push("schema não suportado: " + obj.schema);
    if (!("payload" in obj)) errors.push("sem payload");
    if (!errors.length && fnv1a(JSON.stringify(obj.payload)) !== obj.checksum)
      errors.push("checksum não confere (arquivo corrompido ou editado)");
    return { ok: errors.length === 0, errors };
  }

  const api = { clamp, countsPer360, suggestedSens, sensForNewDpi, adsSens,
    suggestDeadzone, stuckKeysToRelease, findRemapConflicts, latencyBudgetMs,
    makeBackup, validateBackup, fnv1a, LAYERS };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  root.LunaCalib = api;
})(typeof window !== "undefined" ? window : globalThis);
