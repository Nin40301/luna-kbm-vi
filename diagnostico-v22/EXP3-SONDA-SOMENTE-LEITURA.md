# Exp3 — Sonda somente-leitura (prompt/contexto) — desenho + proteções

**Objetivo:** descobrir se existe sinal legível de **ação/contexto do
prompt** (o dado que distingue E de F no mesmo botão) sem escrever nada no
jogo. Sem esse sinal, substituir o glifo dentro do HUD do GTA é chute;
com ele, vira fase de hook aprovada separada. Este documento é **desenho**:
nenhuma sonda foi implementada ou executada nesta parte. A ferramenta host
segura de análise de logs já existe (`tools/analyze_log.py`) e não toca no
console.

## Desenho em camadas (cada uma com portão)

1. **Matriz de prompts só com foto (zero código):** mesmo botão em ≥2
   contextos com teclas diferentes (△ E/F, □ R/V, L2 RMB/T), menu vs
   gameplay, toque vs segurar, a pé/carro/moto/bicicleta/barco/heli/avião/
   passageiro. Entrega a verdade visual que qualquer caminho precisa
   reproduzir. Risco zero; fazer junto do Exp0.
2. **Censo somente-leitura (fase aprovada):** mapa de memória/proteções do
   título, base/tamanho de módulos, contagens de strings candidatas
   genéricas (`INPUT_`, `instructional`, `SET_DATA_SLOT`), magic
   `GFX`/`CFX`, fonte/cmap PUA. Registrar **contagens, hashes e offsets
   relativos** — sem exportar dump do jogo.
3. **Snapshots diferenciais (fase aprovada):** ler regiões de **dados**
   repetidamente enquanto a matriz aparece/some; correlacionar o que muda
   com o contexto, não com o botão. Buffer que muda E↔F com o mesmo △ é o
   fóssil da rotina de prompts.

## Proteções obrigatórias (fail-closed)

- **Nunca varrer região execute-only (XO) "para ver":** `.text` retail no
  14.xx pode ser XO e varredura sem guarda pode reiniciar o console
  (alerta das auditorias). Confirmar proteção por região **antes** de ler;
  região desconhecida = não lê.
- Somente leitura de verdade: sem escrita, sem hook, sem cave, sem
  breakpoint nesta fase. Qualquer escrita é outro experimento, com
  aprovação nova, assinatura única e restauração conferida por hash.
- Casar título+versão exatos (PPSA38500 v01.002.001): assinatura/versão
  diferente → **recusa e só loga**. Sem suporte a outra versão.
- Backup do save + perfil de teste; nunca durante autosave; offline;
  um experimento por boot; foto/hora de cada passo (regras do `README.md`).
- **Kill:** encerrar o leitor; como nada foi escrito, não há o que
  restaurar no jogo. Se o console reiniciar/crashar: parar, registrar,
  não repetir no mesmo boot.
- Privacidade/licença: log só com contagens/hashes/offsets relativos e
  contexto; sem dump, sem asset/texto do jogo redistribuído, sem material
  vazado. Análise posterior no PC com `tools/analyze_log.py`.

## Passa / falha

- **Sinal de vida:** dado lido muda de forma repetível com o contexto
  (E vs F) e volta ao sair do prompt, em ≥2 contextos, sem crash.
  → Portão de Miguel para fase de logging/hook mínimo (1 prompt).
- **Sem sinal:** censo/snapshots não distinguem contexto → substituição de
  prompt sai do escopo; HUD de contexto (Exp2) + `/hud` + toast são o teto.
