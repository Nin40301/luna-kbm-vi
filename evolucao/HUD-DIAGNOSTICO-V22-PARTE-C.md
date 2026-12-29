# v22 Parte C — HUD dinâmico, diagnóstico HID e Exp0–Exp3

Entregue nesta parte (só arquivos web/tools/docs/diagnóstico/testes UI;
nada de `src/`, nada escrito no PS5, nada publicado):

- `web/hud.html` novo: legenda dinâmica TV/PiP por contexto
  (foot/car/moto/bike/air/passenger/ps_menu/menu/F7), poll sequencial sem
  overlap em `/api/hud_state`, remaps da API quando presentes, aviso manual
  fixo, checklist de settings do jogo, W = Acelerar / S = Frear sem rótulo
  de gatilho, PT-BR, contraste/acessibilidade, zero CDN, ícones SVG
  próprios clean-room (`assets/icons-v22/`, GPL-3.0-or-later; sem Kenney,
  sem asset Rockstar).
- `web/test.html`: diagnóstico HID completo (vid:pid, protocolo, bits,
  bInterval, max_packet/req_len, max_dx/dy, clip127, polling, gap
  p50/p95/max, max_batch, frame_hits/camtime), checklist do jogo, link
  `/hud`, sensibilidade forçada 25 cm/800/ADS100 explicada sem pedir DPI
  manual, aviso manual existente preservado, moto separada de bicicleta
  (i18n `layer_moto`/`layer_passenger` nos 9 idiomas).
- `web/index.html`: ajustes mínimos — link `/hud`, legenda
  moto/passageiro/RIGHT (D-pad direita) nas 3 línguas da tela, modo pelo
  `layer_name` quando a API expõe, cards de gatilho em veículo rotulados
  pela função (Acelerar/Frear/Pedalar).
- `tools/embed_web.py`: inclui `hud.html` como `KBM_HUD_HTML`
  (contrato em `docs/hud-v22.md` para o agente http/api).
- `diagnostico-v22/`: Exp0 PiP, Exp1 toast `iconUri`, Exp2 SceShellUI
  (desenho executável + falta de prova/licença/SDK + roteiro stock
  aguardando aprovação de download — nada baixado), Exp3 sonda
  somente-leitura + `tools/analyze_log.py` host seguro. Fail-closed,
  kill, backup, foto e stop conditions em todos.

Não prometido: ícone nativo dentro do GTA, overlay SceShellUI persistente
ou toast com ícone — tudo depende de prova no console (Exp1/Exp2/Exp3).
