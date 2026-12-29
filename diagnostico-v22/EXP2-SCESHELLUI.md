# Exp2 — Overlay no SceShellUI (HUD de contexto na TV) — desenho executável

**Objetivo:** provar ou matar, numa sessão reversível, se um renderer no
SceShellUI desenha sobre jogo em foreground no **FW 14.23** com a stack do
Miguel (elfldr + kstuff + Prospero Manager), sem crash/restart da UI.
Se passar, o próximo passo é payload diagnóstico **próprio** mínimo
(1 card "[F] Entrar" com nosso SVG/PNG, contexto vindo da LUNA, kill
imediato). Se falhar, a trilha HUD volta para `/hud` + toast.

**O que este experimento NÃO prova:** substituição do prompt do jogo
(E vs F no mesmo botão — trilha Exp3), estabilidade de 1 h, troca <200 ms,
nem que código nosso já pode entrar na v22.

## O que falta provar / licença / SDK (sem maquiagem)

- Superfície ShellUI/PUI é provada em homebrew até FW ~13.60; no 14.23 o
  suporte é **experimental, sem teste em hardware publicado** nas fontes
  das auditorias 06/07/08, e há relato de outro HEN derrubando o ShellUI
  no 14.23 (restart ~6–7 s). Logo: **stock primeiro, código depois**.
- **Nenhum binário é inventado nem baixado aqui.** O candidato stock citado
  nas auditorias é o PrefBar (projeto open source; conferir licença,
  versão e fonte oficial no repositório do projeto antes de qualquer
  download). Alternativas do mesmo padrão só se Miguel preferir — um só
  overlay por boot.
- **Download/instalação só com aprovação explícita de Miguel** e fonte
  oficial conferida pelo agente principal (nome, versão, hash registrados,
  mostrar antes de enviar). Sem mirror, sem pacote de terceiros, sem
  autoload. Aguardando essa aprovação: **não baixar**.
- SDK/headers para payload próprio: confirmar o que o SDK prospero local
  expõe para notificação/PUI antes de desenhar código; sem SDK provado,
  não chutar offset de ShellUI no 14.23.
- Licença: só reusar código GPL-compatível com atribuição; projeto sem
  licença ou CC BY-NC-SA é referência de arquitetura, nunca cópia.
  Arte: SVG próprios (`assets/icons-v22/`).

## Roteiro executável (depois da aprovação de download)

Pré-condições: `README.md` inteiro (backup verificado, foto settings,
offline, fora do autoload, nenhum outro overlay, stack registrada, jogo
descartável escolhido, saber esconder/desligar na fonte oficial da versão
aprovada — ex.: toggle por triple-click no touchpad, a confirmar).

1. **Boot limpo:** desligar de verdade (não rest mode), ligar, home stock
   sem overlay. Foto. Rodar o desbloqueio normal, sem payload extra.
   Home estranha antes do overlay → **parar**, Exp2 não começa.
2. **Enviar o artefato aprovado uma única vez**, pelo método normal do
   Miguel. Não reenviar se não aparecer; aguardar e registrar.
3. Foto da home com overlay; anotar tempo até aparecer e legibilidade.
4. **Jogo descartável primeiro** (não GTA): alguns minutos com overlay,
   foto, esconder/mostrar pelo toggle oficial, foto escondido e visível.
5. Fechar o jogo descartável; **home estável por 10 min** cronometrados
   (navegar menus/biblioteca, zero restart/freeze/duplicação). Foto ao fim.
6. Só se 2–5 passarem: abrir GTA até o **menu principal** (não carregar
   save para jogar, não salvar), 1 elemento do overlay visível, foto da TV
   inteira; esconder/mostrar uma vez; sair **sem salvar**; home responsiva.
7. **Reversão:** reboot completo; confirmar home stock sem resíduo. Foto.
   Não deixar em autoload "para depois".

## Passa / falha / stop

- **Passa (todos):** overlay sobre home, jogo descartável e menu do GTA,
  legível em foto; esconder/mostrar sem freeze; 10 min de home estáveis;
  zero restart/crash/tela preta; reboot remove tudo.
- **Falha (qualquer um):** ShellUI reinicia/congela, erro CE, tela preta,
  overlay ausente/duplicado/não esconde, jogo fecha sozinho, dúvida sobre
  save. Registrar passo exato + foto + hora; **não repetir no mesmo boot**,
  não empilhar outro payload.
- **Kill:** toggle oficial para esconder; reboot completo para descarregar
  (renderer pode ficar residente até lá). Nada de apagar arquivo de sistema
  na mão.
- **Se passar:** fase seguinte aprovada separada = payload diagnóstico
  próprio mínimo (1 card, kill F9/toggle, contexto LUNA via canal local),
  com os mesmos portões. **Se falhar:** HUD nativo sai da v22; `/hud`
  (Exp0) + toast (Exp1) são o teto honesto até prova nova.
