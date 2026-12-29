# LUNA KBM VI — Spec testável v4/v5 (revisor UX)

Cada item: comportamento + critério de aceite verificável. "Host" = teste na VM
sem PS5; "Console" = só vale após teste real no fw 14.23 (ainda não feito).
Nenhum item autoriza escrever no PS5 por si só.

## P0 — v4

### V4-1 Idioma PT-BR completo
- Ajustes e notificações em PT-BR quando sistema=PT ou escolha manual;
  ES/EN continuam disponíveis; `<html lang>` acompanha a escolha.
- Aceite (host): trocar idioma muda 100% das strings visíveis dos Ajustes
  (teste de cobertura: nenhuma chave sem tradução PT); recarregar mantém.
- Aceite (console): notificação de troca de camada sai em PT-BR.

### V4-2 DPI + cm/360
- Perfil guarda `dpi` e `cm360_alvo` além de `sens`. Tela mostra os três e
  recalcula `sens` ao mudar DPI mantendo a sensação (sens ∝ 1/DPI).
- Faixas: DPI 100–32000, cm/360 5–120; fora da faixa = erro nomeado, sem salvar.
- Aceite (host): lógica do protótipo (`sensForNewDpi`, `countsPer360`) com
  testes unitários; trocar DPI 800→1600 corta sens pela metade (± arredond.).
- Aceite (console): giro 360° medido no jogo dentro de ±15% do alvo, ou a
  escala absoluta é recalibrada e o desvio é documentado (não escondido).

### V4-3 Anti-stuck + pânico
- Regra pública: tecla/botão só é liberado por (a) dispositivo sumiu,
  (b) report parou > limiar configurável (padrão 1500ms), ou (c) pânico F9.
  Tempo segurado, sozinho, **nunca** libera.
- Estado visível: /test e Ajustes mostram o que está segurado agora.
- Aceite (host): os 4 casos de `stuckKeysToRelease` em `test_calibracao.js`.
- Aceite (console): desplugar o teclado com W segurado → personagem para
  em ≤2s e a tela registra o evento no diagnóstico (sem gravar keystrokes).

### V4-4 Backup de config inteira
- Export gera envelope `{kind, schema, created, fromVersion, checksum, payload}`
  com perfis+globais+idioma+DPI. Import valida schema+checksum, mostra diff
  (o que muda) e só aplica após confirmação, guardando o anterior.
- Aceite (host): backup adulterado/schema futuro recusado com motivo legível
  e config atual intacta (testes do protótipo); ida-e-volta idêntica.
- Rollback de config: 1 ação volta ao backup anterior guardado.

### V4-5 Versão e rollback do app na tela
- /test e Ajustes mostram versão (v4), variante (segura/experimental) e
  hash curto do ELF em execução quando disponível.
- Cartão "voltar de versão": passos manuais (fechar, trocar pasta, não usar
  Autoloader no 1º teste) — sem auto-update, sem baixar nada sozinho.
- Aceite (host): tela renderiza versão/variante a partir da API; variante
  experimental tem aviso ⚠ persistente, não só no checklist.

## P1 — v4 se sobrar, senão v5

### V5-1 Calibração guiada de deadzone
- Passo "não toque em nada" coleta ≥5 amostras/3s de repouso; sugere
  deadzone = p95+margem (limitado); usuário aceita ou ajusta; jitter alto
  avisa "verifique o hardware" em vez de só aumentar a zona.
- Aceite (host): `suggestDeadzone` (repouso limpo → mínimo; poucas amostras
  → pede mais). Console: sem drift parado e sem salto no 1º movimento.

### V5-2 Remapeamento visual para TV
- Teclado desenhado grande; clicar numa tecla (ou apertar a física =
  Record) captura; abas de camada foot/vehicle/bike/air/both; conflito
  aparece antes de salvar nomeando tecla+camada+as duas ações.
- Hints do /test e do tour refletem o remapeamento (XAG 107).
- Aceite (host): `findRemapConflicts` (foot×vehicle ok; both×foot conflita);
  navegação completa só com setas+Enter, foco sempre visível.

### V5-3 "Onde estou" (contexto)
- Cartão permanente: perfil ativo, camada ativa, motivo (automático/manual/
  B/F7) e como trocar. Troca automática gera notificação curta opcional.
- Aceite (console): entrar/sair de veículo muda o cartão em ≤1s.

### V5-4 Orçamento de latência nos sliders
- Ao mexer em Hz/smooth, mostrar pior caso configurável em ms com a nota
  do que fica fora (USB/jogo/TV). Nunca exibir "latência total" inventada.
- Aceite (host): `latencyBudgetMs` (250Hz+16ms smooth = 21ms c/ poll 1000Hz).

### V5-5 Acessibilidade TV
- Toggles persistentes: texto maior, contraste alto, reduzir movimento;
  alvos ≥56px nos Ajustes em modo TV; overscan 5%; estado nunca só por cor
  (✓/⚠/texto); contraste texto ≥4.5:1, UI ≥3:1 (WCAG 2.2 AA).
- Aceite (host): checklist WCAG manual + `prefers-reduced-motion` respeitado.

### V5-6 Onboarding pós-teste
- Após gates verdes, tour de 3 cartões dispensável: atalhos (F8/F6/F9/F11),
  camadas e troca, backup/rollback. Antes do teste: preparar DPI/title ID.
- Aceite: tour não reaparece após dispensado; pode ser reaberto nos Ajustes.

## P2 — v5

- **Contextos nomeados c/ herança**: presets A pé/Carro/Moto/Menu com sens
  próprio; ADS herda hip salvo o sens (padrão XIM). Aceite: mudar hip não
  apaga ajuste fino de ADS já feito.
- **Activators acessíveis**: tocar≠segurar, toggle p/ correr/mirar com
  estado visível e forma de cancelar; sem exigir combinações simultâneas
  (XAG 107). Aceite: toda ação de segurar tem alternativa toggle ou remap.
- **Calibração de giro no jogo (hip/ADS)**: assistente de volta completa
  estilo velocity calibration — **só depois** de V4-2 validado no console.
- **Perfil compartilhável**: export com nome/autor/versão do jogo; import
  mostra origem e diff (reusa V4-4).

## Não fazer (decisão registrada)

Macros/turbo/rapid-fire; auto-update silencioso; ajuste automático de sens
sem mostrar o cálculo; prometer suporte universal a dispositivo; qualquer
escrita no PS5 sem autorização e destino confirmados pelo Miguel.
